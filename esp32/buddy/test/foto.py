"""Fotografa le espressioni della faccia. Uso: python foto.py COM13 cartella"""
import json, struct, sys, time, zlib
import serial
p = serial.Serial(); p.port = sys.argv[1]; p.baudrate = 115200; p.timeout = 4; p.dtr = p.rts = False
p.open(); p.rts = True; time.sleep(.1); p.rts = False; time.sleep(3)
def send(o): p.write((o if isinstance(o, str) else json.dumps(o)).encode() + b"\n")
rows = []
def shot(name, wait):
    time.sleep(wait); p.reset_input_buffer(); send("SHOT")
    while not (l := p.readline()).startswith(b"SHOT;"):
        if not l: sys.exit("nessuna immagine: " + name)
    d = p.read(32 + 25600)
    assert len(d) == 25632, len(d)
    pal = [((c >> 11) * 255 // 31, (c >> 5 & 63) * 255 // 63, (c & 31) * 255 // 31) for c in struct.unpack(">16H", d[:32])]
    rows.append([[v for b in d[32 + y*160:32 + y*160 + 160] for i in (b >> 4, b & 15) for v in pal[i]] for y in range(160)])
    print("ok", name)
NAMES = ("dorme tranquillo lavora chiama festeggia triste cuori caldo spirali occhiali turbo "
         "download arrabbiato occhiolino sospettoso sorpreso risatina sbadiglio balla").split()
for i, n in enumerate(NAMES):
    if len(sys.argv) > 3 and n not in sys.argv[3:]: continue
    send(f"F;{i}"); shot(n, .7)
p.close()
while len(rows) % 3: rows.append([[40]*960]*160)
line = [[90]*(320*9 + 12)]*4
img = [r for i in range(0, len(rows), 3) for r in [rows[i][y] + [90]*6 + rows[i+1][y] + [90]*6 + rows[i+2][y] for y in range(160)] + line]
raw = b"".join(b"\0" + bytes(r) for r in img)
ch = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
open(sys.argv[2] + "/facce.png", "wb").write(b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">2I5B", 964, len(img), 8, 2, 0, 0, 0)) + ch(b"IDAT", zlib.compress(raw)) + ch(b"IEND", b""))
