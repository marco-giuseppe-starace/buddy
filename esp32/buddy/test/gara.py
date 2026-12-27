"""Fotografa la gara e prova il cambio con il tocco. Uso: python gara.py COM13 cartella"""
import struct, sys, time, zlib
import serial
p = serial.Serial(); p.port = sys.argv[1]; p.baudrate = 115200; p.timeout = 4; p.dtr = p.rts = False
p.open(); p.rts = True; time.sleep(.1); p.rts = False; time.sleep(3)
rows = []
def music(sec):
    end = time.time() + sec; i = 0
    while time.time() < end:
        p.write(f"A;{90 if i % 12 < 3 else 45};{int(i % 12 == 0)};0\n".encode()); i += 1; time.sleep(.04)
def ask(cmd, start):
    p.reset_input_buffer(); p.write(cmd + b"\n")
    while True:
        l = p.readline()
        if l.startswith(start): return l
        if not l: sys.exit(f"nessuna risposta a {cmd}")
def shot():
    ask(b"SHOT", b"SHOT;"); d = p.read(25632); assert len(d) == 25632
    pal = [((c >> 11) * 255 // 31, (c >> 5 & 63) * 255 // 63, (c & 31) * 255 // 31) for c in struct.unpack(">16H", d[:32])]
    rows.append([[v for b in d[32 + y*160:192 + y*160] for i in (b >> 4, b & 15) for v in pal[i]] for y in range(160)])
if ask(b"R;-1", b"SCENE;").startswith(b"SCENE;1"): sys.exit("scena iniziale errata")
assert ask(b"T;160;100", b"SCENE;") == b"SCENE;1\n"; time.sleep(.3)
assert ask(b"T;160;200", b"SCENE;") == b"SCENE;0\n"; time.sleep(.3)
assert ask(b"T;160;100", b"SCENE;") == b"SCENE;1\n"; print("OK il tocco cambia animazione")
for s in range(6):
    p.write(b"R;%d\n" % s)
    for w in (1.1, 1.9): music(w); shot()
music(3); print(ask(b"R;0", b"SCENE;").decode().strip())
p.write(b"A;-1;0;0\n"); p.close()
line = [[90] * 2892] * 4
img = [r for i in range(0, 12, 3) for r in [rows[i][y] + [90]*6 + rows[i+1][y] + [90]*6 + rows[i+2][y] for y in range(160)] + line]
ch = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
open(sys.argv[2] + "/gara.png", "wb").write(b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">2I5B", 964, len(img), 8, 2, 0, 0, 0)) + ch(b"IDAT", zlib.compress(b"".join(b"\0" + bytes(r) for r in img))) + ch(b"IEND", b""))
