"""假的 ESP32 ROM＋stub（TCP），用來測 esptool 燒錄流程：python fake_esp32.py PORT DUMPFILE"""
import hashlib
import socket
import struct
import sys
import zlib

FLASH = bytearray(b"\xff" * 0x400000)
FLASH[0x9000:0x9007] = b"NVSDATA"
FLASH[0xE000:0xE004] = b"\x01\0\0\0"
REGS = {0x40001000: 0x00F01D83, 0x3FF40014: 347}
W0 = 0x3FF42080          # SPI0 W0（esp32 SPI_W0_OFFS 0x80）


def slip_frames(sock):
    buf, inframe, esc = bytearray(), False, False
    while True:
        b = sock.recv(65536)
        if not b:
            return
        for c in b:
            if c == 0xC0:
                if inframe and buf:
                    yield bytes(buf)
                    buf = bytearray()
                inframe = True
                continue
            if not inframe:
                continue
            if esc:
                buf.append({0xDC: 0xC0, 0xDD: 0xDB}[c])
                esc = False
            elif c == 0xDB:
                esc = True
            else:
                buf.append(c)


def slip(b):
    return b"\xc0" + b.replace(b"\xdb", b"\xdb\xdd").replace(b"\xc0", b"\xdb\xdc") + b"\xc0"


def serve(port, dump):
    srv = socket.socket()
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind(("127.0.0.1", port))
    srv.listen(1)
    print("ready", flush=True)
    while True:
        c, _ = srv.accept()
        stub = False
        fb = {"off": 0, "pos": 0, "z": None}
        log = []

        def reply(op, val=0, data=b"", ok=True, err=0):
            st = (bytes([0 if ok else 1, err]) + (b"" if stub else b"\0\0"))
            body = data + st
            c.sendall(slip(struct.pack("<BBHI", 1, op, len(body), val) + body))
        try:
            for f in slip_frames(c):
                if len(f) < 8 or f[0] != 0:
                    continue
                op, n, _chk = struct.unpack("<BHI", f[1:8])
                d = f[8:8 + n]
                log.append(op)
                if op == 0x08:
                    for _ in range(8):
                        reply(op, 0 if stub else 0x20120707)
                elif op == 0x0A:
                    a = struct.unpack("<I", d[:4])[0]
                    reply(op, 0x1640EF if a == W0 else REGS.get(a, 0))
                elif op == 0x14:
                    reply(op, ok=False, err=0x05)
                elif op in (0x09, 0x0B, 0x0D, 0x0F, 0x05, 0x07):
                    reply(op)
                elif op == 0x06:
                    reply(op)
                    if struct.unpack("<II", d[:8])[0] == 0:          # 有 entry：跑 stub
                        c.sendall(slip(b"OHAI"))
                        stub = True
                elif op in (0x02, 0x10):
                    size, blocks, bs, off = struct.unpack("<IIII", d[:16])
                    fb.update(off=off, pos=off, z=zlib.decompressobj() if op == 0x10 else None)
                    era = (size + 0xFFF) & ~0xFFF                      # 跟真的一樣：先擦掉要寫的磁區
                    FLASH[off:off + era] = b"\xff" * era
                    reply(op)
                elif op in (0x03, 0x11):
                    ln = struct.unpack("<I", d[:4])[0]
                    data = d[16:16 + ln]
                    if fb["z"]:
                        data = fb["z"].decompress(data)
                    FLASH[fb["pos"]:fb["pos"] + len(data)] = data
                    fb["pos"] += len(data)
                    reply(op)
                elif op in (0x04, 0x12):
                    reply(op)
                elif op == 0x13:
                    a, sz = struct.unpack("<II", d[:8])
                    m = hashlib.md5(FLASH[a:a + sz])
                    reply(op, data=m.digest() if stub else m.hexdigest().encode())
                elif op == 0xD0:
                    FLASH[:] = b"\xff" * len(FLASH)
                    reply(op)
                elif op == 0xD1:
                    a, sz = struct.unpack("<II", d[:8])
                    FLASH[a:a + sz] = b"\xff" * sz
                    reply(op)
                else:
                    print("unknown op", hex(op), flush=True)
                    reply(op, ok=False, err=0x05)
        except Exception as e:
            print("conn err", e, flush=True)
        c.close()
        open(dump, "wb").write(FLASH)
        print("ops", sorted(set(hex(o) for o in log)), flush=True)


if __name__ == "__main__":
    serve(int(sys.argv[1]), sys.argv[2])
