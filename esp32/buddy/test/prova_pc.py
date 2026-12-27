"""Prova le reazioni ai dati del PC. Uso: python prova_pc.py [COM13]"""
import sys, time
import serial
p = serial.Serial(); p.port = sys.argv[1] if len(sys.argv) > 1 else "COM13"
p.baudrate, p.timeout = 115200, .05; p.dtr = p.rts = False
p.open(); p.rts = True; time.sleep(.1); p.rts = False; time.sleep(3); p.reset_input_buffer()
bad = 0
def feed(name, want, secs, cpu=10, ct=50, gpu=5, gt=45, ram=16, dl="3 KB/s"):
    global bad
    out, end, nxt = "", time.time() + secs, 0
    while time.time() < end:
        if time.time() > nxt:
            p.write(f"S;{cpu};{ct};{gpu};{gt};{ram};32;1;8;15:00;D:Download={dl}\n".encode()); nxt = time.time() + .5
        out += p.read(999).decode(errors="replace")
    got = [int(l[5:]) for l in out.split("\n") if l.startswith("MOOD;")]
    ok = got == want and "Guru" not in out; bad += not ok
    print("OK  " if ok else "FAIL", name, got)
feed("normale", [], 1.5)
feed("picco breve ignorato", [], 1.5, cpu=99)
feed("CPU a tutta", [10], 4, cpu=95)
feed("si gioca", [9], 4, cpu=95, gpu=90)
feed("RAM piena", [8], 4, cpu=95, gpu=90, ram=30)
feed("caldo", [7], 4, cpu=95, gpu=90, ram=30, ct=90)
feed("tutto a posto", [-1], 6)
feed("download", [11], 4, dl="24.5 MB/s")
time.sleep(7); out = p.read(9999).decode(errors="replace")
ok = "MOOD;-1" in out; bad += not ok; print("OK  " if ok else "FAIL", "monitor chiuso: reazione tolta")
p.write(b"T;30;10\n"); time.sleep(.3); p.write(b"T;290;170\n"); p.close()
print("FALLITI:", bad); sys.exit(bool(bad))
