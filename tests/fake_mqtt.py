"""測試用的迷你 MQTT 中繼站：同一個 port 收一般 TCP 和 WebSocket（不加密），把 PUBLISH 轉給訂閱同一個頻道的人"""
import base64
import hashlib
import socket
import struct
import sys
import threading
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "pc"))
import lb_internet as N  # noqa: E402


class Client:
    def __init__(self, s, ws):
        self.s, self.ws, self.lock, self.topics = s, ws, threading.Lock(), set()

    def send(self, data):
        if self.ws:
            n = len(data)
            data = b"\x82" + (bytes([n]) if n < 126 else bytes([126]) + struct.pack(">H", n)) + data
        with self.lock:
            self.s.sendall(data)


class FakeBroker:
    def __init__(self):
        self.srv = socket.socket()
        self.srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.srv.bind(("127.0.0.1", 0))
        self.srv.listen()
        self.port = self.srv.getsockname()[1]
        self.clients, self.published = [], []
        threading.Thread(target=self._accept, daemon=True).start()

    def _accept(self):
        while True:
            try:
                s, _ = self.srv.accept()
            except OSError:
                return
            threading.Thread(target=self._serve, args=(s,), daemon=True).start()

    def _serve(self, s):
        first = s.recv(4096)
        ws = first.startswith(b"GET ")
        buf = b""
        if ws:
            while b"\r\n\r\n" not in first:
                first += s.recv(4096)
            head, buf = first.split(b"\r\n\r\n", 1)
            key = [ln.split(b":", 1)[1].strip() for ln in head.split(b"\r\n") if ln.lower().startswith(b"sec-websocket-key")][0]
            acc = base64.b64encode(hashlib.sha1(key + b"258EAFA5-E914-47DA-95CA-C5AB0DC85B11").digest())
            s.sendall(b"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                      b"Sec-WebSocket-Accept: " + acc + b"\r\nSec-WebSocket-Protocol: mqtt\r\n\r\n")
        else:
            buf = first
        c = Client(s, ws)
        self.clients.append(c)
        mq = b""
        try:
            while True:
                if ws:                                     # 拆框架（用戶端一定有遮罩）
                    while len(buf) >= 2:
                        n, i = buf[1] & 0x7F, 2
                        if n == 126:
                            if len(buf) < 4:
                                break
                            n, i = struct.unpack(">H", buf[2:4])[0], 4
                        if len(buf) < i + 4 + n:
                            break
                        mask, payload = buf[i:i + 4], buf[i + 4:i + 4 + n]
                        mq += bytes(b ^ mask[k % 4] for k, b in enumerate(payload))
                        buf = buf[i + 4 + n:]
                else:
                    mq += buf
                    buf = b""
                pk, mq = N.parse_packets(mq)
                for t, _, body in pk:
                    if t == 1:
                        c.send(b"\x20\x02\x00\x00")
                    elif t == 8:
                        pid = body[:2]
                        tl = struct.unpack(">H", body[2:4])[0]
                        c.topics.add(body[4:4 + tl].decode())
                        c.send(b"\x90\x03" + pid + b"\x00")
                    elif t == 3:
                        topic, payload = N.publish_payload(body)
                        self.published.append((topic, payload))
                        for o in list(self.clients):
                            if topic in o.topics:
                                o.send(N.pkt_publish(topic, payload))
                    elif t == 12:
                        c.send(b"\xd0\x00")
                d = s.recv(4096)
                if not d:
                    break
                buf += d
        except OSError:
            pass
        finally:
            self.clients.remove(c)

    def close(self):
        self.srv.close()
