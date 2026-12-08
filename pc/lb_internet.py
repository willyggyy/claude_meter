"""排行榜「跨網路」模式：透過免費的公開 MQTT 中繼站（預設 broker.emqx.io）交換用量

不同網路（你在宿舍、朋友在家）的 ClaudeMeter 都連到同一個公開中繼站，用「群組密語」算出一個隨機的頻道名稱，
只有密語一樣的人會在同一個頻道。內容用密語加密＋驗證，中繼站和其他人只看得到一串亂碼。

只用 Python 內建模組（socket、ssl、hashlib、hmac），不用另外裝套件：
  - 自己實作最基本的 MQTT 3.1.1（CONNECT / SUBSCRIBE / PUBLISH QoS 0 / PING）
  - 先試 TLS（8883）；學校網路擋那個 port 的話改走 WebSocket over TLS（8084，跟 HTTPS 很像，比較不會被擋）
"""
import base64
import hashlib
import hmac
import os
import socket
import ssl
import struct
import threading
import time

DEFAULT_BROKER = "broker.emqx.io"
# (方式, port)：一個不行就換下一個
TRANSPORTS = (("tls", 8883), ("wss", 8084))
KEEPALIVE = 60
PBKDF2_ROUNDS = 20000


# ---------------------------------------------------------------- 加密：密語 → 金鑰 → 頻道名稱
def derive(secret):
    k = hashlib.pbkdf2_hmac("sha256", ("claude-meter:" + secret.strip()).encode("utf-8"), b"claude-meter-lb-net", PBKDF2_ROUNDS, 64)
    enc, mac = k[:32], k[32:]
    topic = "claude-meter/lb1/" + hashlib.sha256(b"topic:" + mac).hexdigest()[:24]
    return enc, mac, topic


def _stream(enc, nonce, n):
    out, ctr = b"", 0
    while len(out) < n:
        out += hmac.new(enc, nonce + struct.pack(">I", ctr), hashlib.sha256).digest()
        ctr += 1
    return out[:n]


def seal(keys, data):
    """HMAC-SHA256 計數器模式加密＋HMAC 驗證：nonce(12) + 密文 + tag(16)"""
    enc, mac = keys[0], keys[1]
    nonce = os.urandom(12)
    ct = bytes(a ^ b for a, b in zip(data, _stream(enc, nonce, len(data))))
    return nonce + ct + hmac.new(mac, nonce + ct, hashlib.sha256).digest()[:16]


def open_sealed(keys, blob):
    enc, mac = keys[0], keys[1]
    if len(blob) < 29 or len(blob) > 2048:
        return None
    nonce, ct, tag = blob[:12], blob[12:-16], blob[-16:]
    if not hmac.compare_digest(tag, hmac.new(mac, nonce + ct, hashlib.sha256).digest()[:16]):
        return None                                        # 密語不一樣，或被改過
    return bytes(a ^ b for a, b in zip(ct, _stream(enc, nonce, len(ct))))


# ---------------------------------------------------------------- 最簡單的 MQTT 3.1.1
def _rl(n):
    out = b""
    while True:
        b, n = n % 128, n // 128
        out += bytes([b | (0x80 if n else 0)])
        if not n:
            return out


def _s(t):
    b = t.encode("utf-8")
    return struct.pack(">H", len(b)) + b


def pkt_connect(cid):
    vh = _s("MQTT") + bytes([4, 0x02]) + struct.pack(">H", KEEPALIVE)
    body = vh + _s(cid)
    return b"\x10" + _rl(len(body)) + body


def pkt_subscribe(topic, pid=1):
    body = struct.pack(">H", pid) + _s(topic) + b"\x00"
    return b"\x82" + _rl(len(body)) + body


def pkt_publish(topic, payload):
    body = _s(topic) + payload
    return b"\x30" + _rl(len(body)) + body


PINGREQ = b"\xc0\x00"


def parse_packets(buf):
    """從緩衝區切出完整的 MQTT 封包：回傳 [(type, flags, body)], 剩下的位元組"""
    out = []
    while len(buf) >= 2:
        mult, n, i = 1, 0, 1
        while True:
            if i >= len(buf):
                return out, buf
            b = buf[i]
            n += (b & 0x7F) * mult
            mult *= 128
            i += 1
            if not b & 0x80:
                break
            if i > 4:
                raise ValueError("bad length")
        if len(buf) < i + n:
            return out, buf
        out.append((buf[0] >> 4, buf[0] & 15, buf[i:i + n]))
        buf = buf[i + n:]
    return out, buf


def publish_payload(body):
    tl = struct.unpack(">H", body[:2])[0]
    return body[2:2 + tl].decode("utf-8", "replace"), body[2 + tl:]


# ---------------------------------------------------------------- 傳輸層：TCP / TLS / WebSocket over TLS
class Conn:
    def __init__(self, host, port, mode, timeout=8):
        raw = socket.create_connection((host, port), timeout=timeout)
        if mode in ("tls", "wss"):
            raw = ssl.create_default_context().wrap_socket(raw, server_hostname=host)
        self.s, self.ws, self.rx = raw, mode in ("ws", "wss"), b""
        if self.ws:
            self._ws_handshake(host, port)
        self.s.settimeout(0.5)

    def _ws_handshake(self, host, port):
        key = base64.b64encode(os.urandom(16)).decode()
        req = (f"GET /mqtt HTTP/1.1\r\nHost: {host}:{port}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
               f"Sec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Protocol: mqtt\r\n\r\n")
        self.s.sendall(req.encode())
        head = b""
        while b"\r\n\r\n" not in head:
            c = self.s.recv(1024)
            if not c:
                raise OSError("WebSocket 握手失敗")
            head += c
        head, self.rx = head.split(b"\r\n\r\n", 1)
        if b" 101 " not in head.split(b"\r\n")[0]:
            raise OSError("WebSocket 被拒絕：" + head.split(b"\r\n")[0].decode("latin-1"))
        self.wsbuf = self.rx
        self.rx = b""

    def send(self, data):
        if self.ws:                                        # 用戶端送出去的框架一定要加遮罩
            mask = os.urandom(4)
            n = len(data)
            hdr = b"\x82" + (bytes([0x80 | n]) if n < 126 else bytes([0x80 | 126]) + struct.pack(">H", n))
            data = hdr + mask + bytes(b ^ mask[i % 4] for i, b in enumerate(data))
        self.s.sendall(data)

    def recv(self):
        """收一點資料（最多等 0.5 秒）；回傳 MQTT 位元組（可能是空的）"""
        try:
            c = self.s.recv(4096)
        except (socket.timeout, ssl.SSLWantReadError):
            c = None
        if c == b"":
            raise OSError("中繼站斷線了")
        if not self.ws:
            return c or b""
        self.wsbuf += c or b""
        out = b""
        while len(self.wsbuf) >= 2:
            b0, b1 = self.wsbuf[0], self.wsbuf[1]
            n, i = b1 & 0x7F, 2
            if n == 126:
                if len(self.wsbuf) < 4:
                    break
                n, i = struct.unpack(">H", self.wsbuf[2:4])[0], 4
            elif n == 127:
                if len(self.wsbuf) < 10:
                    break
                n, i = struct.unpack(">Q", self.wsbuf[2:10])[0], 10
            if b1 & 0x80:
                i += 4                                     # 伺服器不該加遮罩，有的話跳過（不支援）
            if len(self.wsbuf) < i + n:
                break
            payload, op = self.wsbuf[i:i + n], b0 & 0x0F
            self.wsbuf = self.wsbuf[i + n:]
            if op in (0, 2):
                out += payload
            elif op == 9:                                  # ping → pong
                self.send_ctrl(0x8A, payload)
            elif op == 8:
                raise OSError("中繼站關閉連線")
        return out

    def send_ctrl(self, op, payload):
        mask = os.urandom(4)
        self.s.sendall(bytes([op, 0x80 | len(payload)]) + mask + bytes(b ^ mask[i % 4] for i, b in enumerate(payload)))

    def close(self):
        try:
            self.s.close()
        except OSError:
            pass


# ---------------------------------------------------------------- 背景執行緒：連線、訂閱、收送、斷線重連
class Relay:
    def __init__(self, secret, on_message, broker=DEFAULT_BROKER, transports=TRANSPORTS, log=print):
        self.keys = derive(secret)
        self.topic = self.keys[2]
        self.on_message, self.broker, self.transports, self.log = on_message, broker, transports, log
        self.outq, self.lock = [], threading.Lock()
        self.stop_ev = threading.Event()
        self.state = "連線中…"
        self.connected = False
        self.via = ""
        threading.Thread(target=self._run, daemon=True).start()

    def publish(self, data):
        with self.lock:
            self.outq = [seal(self.keys, data)]            # 只留最新的一包

    def close(self):
        self.stop_ev.set()

    def _run(self):
        backoff, ti = 5, 0
        while not self.stop_ev.is_set():
            mode, port = self.transports[ti % len(self.transports)]
            try:
                self._session(mode, port)
                backoff = 5
            except (OSError, ValueError, ssl.SSLError) as e:
                if self.connected:
                    self.log(f"[排行榜] 跨網路中繼斷線：{e}")
                else:
                    self.state = f"連不上中繼站（{mode} {port}：{e}）"
                ti += 1                                    # 換另一種方式試
            self.connected = False
            if self.stop_ev.wait(backoff):
                return
            backoff = min(backoff * 2, 120)

    def _session(self, mode, port):
        c = Conn(self.broker, port, mode)
        try:
            c.send(pkt_connect("cm-" + os.urandom(6).hex()))
            buf, t0, ok = b"", time.time(), False
            while not ok:
                buf += c.recv()
                pk, buf = parse_packets(buf)
                for t, _, body in pk:
                    if t == 2:
                        if len(body) < 2 or body[1] != 0:
                            raise OSError(f"中繼站拒絕連線（代碼 {body[1] if len(body) > 1 else '?'}）")
                        ok = True
                if time.time() - t0 > 10:
                    raise OSError("中繼站沒有回應")
            c.send(pkt_subscribe(self.topic))
            self.connected, self.via = True, f"{self.broker}（{mode} {port}）"
            self.state = "已連上 " + self.via
            self.log(f"[排行榜] 跨網路：已連上中繼站 {self.via}")
            last_ping = last_rx = time.time()
            while not self.stop_ev.is_set():
                with self.lock:
                    q, self.outq = self.outq, []
                for p in q:
                    c.send(pkt_publish(self.topic, p))
                if time.time() - last_ping > KEEPALIVE / 2:
                    c.send(PINGREQ)
                    last_ping = time.time()
                data = c.recv()
                if data:
                    last_rx = time.time()
                    buf += data
                    pk, buf = parse_packets(buf)
                    for t, _, body in pk:
                        if t == 3:
                            topic, payload = publish_payload(body)
                            if topic == self.topic:
                                plain = open_sealed(self.keys, payload)
                                if plain:
                                    self.on_message(plain)
                if time.time() - last_rx > KEEPALIVE * 1.5:
                    raise OSError("太久沒收到中繼站的回應")
        finally:
            c.close()
