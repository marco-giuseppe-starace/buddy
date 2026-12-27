"""Prova la scheda via USB con messaggi simulati di Claude. Uso: python prova_usb.py [COM13]"""
import json, sys, time
import serial

p = serial.Serial()
p.port = sys.argv[1] if len(sys.argv) > 1 else "COM13"
p.baudrate, p.timeout = 115200, 0.05
p.dtr = p.rts = False
p.open()
p.rts = True; time.sleep(0.1); p.rts = False  # riavvio pulito
bad = 0

def step(name, text, expect=None, absent=None, wait=0.7):
    global bad
    if text:
        p.write((text if isinstance(text, str) else json.dumps(text)).encode() + b"\n")
    end, out = time.time() + wait, ""
    while time.time() < end:
        out += p.read(4096).decode("utf-8", "replace")
    ok = (expect is None or expect in out) and (absent is None or absent not in out) \
        and "Guru" not in out and "rst:" not in (out if text else "")
    bad += not ok
    print("OK  " if ok else "FAIL", name, "|", " / ".join(out.split("\n"))[-230:].strip())
    return out

def beat(**k):
    return {"total": 2, "running": 1, "waiting": 0, "msg": "ok", "tokens_today": 31200,
            "entries": ["10:42 è già così", "10:41 test"], **k}

def heap(name): step(name, {"cmd": "status"}, '"heap"')

ask = {"id": "r1", "tool": "Bash", "hint": "npm test"}
step("avvio", None, "READY", wait=4)
step("bluetooth visibile", '{"cmd":"owner","name":"x"}', '"ack":"owner"')
heap("stato, pagina Buddy")
step("ora", {"time": [1775731234, 3600]})
step("al lavoro", beat())
step("menu", "T;30;10", "P;0")
step("apre Reattore", "T;200;170", "P;7")
step("dati PC", "S;50;60;40;55;8;32;4;12;10:42;GPU fan=900", "OK")
heap("stato, pagina Reattore")
step("permesso apre Buddy", beat(waiting=1, prompt=ask), "P;9", wait=0.3)
step("tocco troppo presto ignorato", "T;240;208", absent='"decision"', wait=0.7)
step("tocco fuori dai pulsanti ignorato", "T;160;208", absent='"decision"')
out = step("APPROVA", "T;240;208", '"id":"r1","decision":"once"')
if "P;7" in out:  # Bluetooth collegato: risposta consegnata, pagina gia' chiusa
    step("consegnata: non richiede di nuovo", beat(waiting=1, prompt=ask), absent="P;9")
else:
    out = step("senza Bluetooth resta aperto; NEGA", "T;80;208", '"decision":"deny"')
    # Se nel frattempo il Bluetooth si e' collegato, la pagina si e' gia' chiusa.
    step("permesso risolto, torna al Reattore", beat(), None if "P;7" in out else "P;7")
step("menu", "T;30;10", "P;0")
step("apre Buddy", "T;290;170", "P;9")
step("richiesta lunga", beat(waiting=1, prompt={**ask, "id": "r2", "hint": "rm -rf " + "a/b " * 120}))
step("esce al menu senza essere bloccato", "T;30;10", "P;0", "P;9", wait=1.2)
step("JSON rotto ignorato", '{"total":', absent="Guru")
step("chiusa", beat())
step("menu", "T;30;10")
step("VS Code al lavoro non cambia pagina", "V;1;1;0;0;Bash", absent="P;9")
step("VS Code chiede: apre Buddy", "V;1;0;1;0;Bash", "P;9")
step("nessun pulsante di approvazione", "T;240;208", absent='"decision"')
step("risolto: torna al menu", "V;1;1;0;0;", "P;0")
step("riga VS Code rotta ignorata", "V;1;x", absent="P;9")
heap("stato finale")
p.close()
print("FALLITI:", bad)
sys.exit(bool(bad))
