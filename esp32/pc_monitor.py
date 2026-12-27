"""Legge i sensori del PC e li invia all'ESP32 via USB e al tablet via Wi-Fi.

Uso: python pc_monitor.py [--port COM13] [--count N]
Come amministratore legge anche temperatura CPU e ventole della scheda madre.
"""
import argparse
import logging
import logging.handlers
import queue
import shutil
import threading
import time
from pathlib import Path

import psutil
import serial
from serial.tools import list_ports
from HardwareMonitor.Hardware import Computer

from canzone import SongWatcher
from claude_code import Sessions
from comandi import Runner
from gettoni import TokenCounter
from musica import Listener
from programma import AppWatcher
from registro import Log
import tablet as tablet_link

INTERVAL = 1.0
MAX_FANS = 4
MAX_DETAILS = 18
SLOW_EVERY = 30  # secondi fra due letture dei dischi
LOG = Path(__file__).with_name("pc_monitor.log")
log = logging.getLogger("pc_monitor")

_net = {}
_slow = {"next": 0.0, "data": []}


def net_speed():
    """(download, upload) in byte/s della scheda di rete piu attiva."""
    now = time.monotonic()
    best = (0.0, 0.0)
    for name, c in psutil.net_io_counters(pernic=True).items():
        old = _net.get(name)
        _net[name] = (now, c.bytes_recv, c.bytes_sent)
        if old and now > old[0] and "Loopback" not in name:
            dt = now - old[0]
            speed = (max(0, c.bytes_recv - old[1]) / dt, max(0, c.bytes_sent - old[2]) / dt)
            if sum(speed) > sum(best):
                best = speed
    return best


def speed_text(v):
    return f"{v / 1e6:.1f} MB/s" if v >= 1e6 else f"{v / 1e3:.0f} KB/s"


def find_port():
    for p in list_ports.comports():
        if p.vid == 0x1A86:  # CH340
            return p.device
    return None


def read_hardware(hw, out):
    hw.Update()
    kind = str(hw.HardwareType)
    for s in hw.Sensors:
        if s.Value is not None:
            out.append((kind, str(hw.Name), str(s.SensorType), str(s.Name), float(s.Value)))
    for sub in hw.SubHardware:
        read_hardware(sub, out)


def build_line(computer):
    data = []
    refresh = time.monotonic() >= _slow["next"]
    if refresh:
        _slow["data"] = []
        _slow["next"] = time.monotonic() + SLOW_EVERY
    for hw in computer.Hardware:
        if str(hw.HardwareType) == "Storage":
            if refresh:
                read_hardware(hw, _slow["data"])
        else:
            read_hardware(hw, data)
    data += _slow["data"]

    def get(kind, sensor, *names, hw_name=""):
        for name in names:
            for k, h, t, n, v in data:
                if k.startswith(kind) and hw_name in h and t == sensor and n == name:
                    return v
        return -1.0

    cpu_temp = get("Cpu", "Temperature", "CPU Package", "Core Max", "Core Average")
    if cpu_temp <= 0:
        cpu_temp = -1.0
    ram_used = get("Memory", "Data", "Memory Used", hw_name="Total")
    ram_free = get("Memory", "Data", "Memory Available", hw_name="Total")
    vram_used = get("Gpu", "SmallData", "GPU Memory Used")
    vram_total = get("Gpu", "SmallData", "GPU Memory Total")

    values = [
        get("Cpu", "Load", "CPU Total"),
        cpu_temp,
        get("Gpu", "Load", "GPU Core"),
        get("Gpu", "Temperature", "GPU Core"),
        ram_used,
        ram_used + ram_free if ram_used >= 0 and ram_free >= 0 else -1.0,
        vram_used / 1024 if vram_used >= 0 else -1.0,
        vram_total / 1024 if vram_total >= 0 else -1.0,
    ]

    # La ventola GPU si mostra anche da ferma; quelle della scheda madre solo se girano.
    fans = [("GPU", v) for k, _, t, _, v in data if k.startswith("Gpu") and t == "Fan"][:1]
    for k, _, t, n, v in data:
        if t == "Fan" and not k.startswith("Gpu") and v > 0:
            fans.append((n.replace("Fan #", "Fan ").replace("Chassis", "Case")[:9], v))
    fields = ["S"] + [f"{v:.1f}" for v in values] + [time.strftime("%H:%M")]
    fields += [f"F:{n}={v:.0f}" for n, v in fans[:MAX_FANS]]

    det = []

    def add(label, value, fmt):
        if value is not None and value > 0:
            det.append((label, fmt.format(value)))

    clocks = [v for k, _, t, n, v in data if k == "Cpu" and t == "Clock" and n.startswith("CPU Core")]
    add("CPU freq", max(clocks, default=0) / 1000, "{:.2f} GHz")
    add("CPU watt", get("Cpu", "Power", "CPU Package"), "{:.0f} W")
    add("CPU max", get("Cpu", "Temperature", "Core Max"), "{:.0f} C")
    add("GPU freq", get("Gpu", "Clock", "GPU Core"), "{:.0f} MHz")
    add("GPU watt", get("Gpu", "Power", "GPU Package"), "{:.0f} W")
    add("GPU volt", get("Gpu", "Voltage", "GPU Core"), "{:.2f} V")
    down, up = net_speed()
    det.append(("Download", speed_text(down)))
    det.append(("Upload", speed_text(up)))
    disk = shutil.disk_usage("C:\\")
    det.append(("Disco C", f"{disk.used * 100 / disk.total:.0f}%"))
    det.append(("C libero", f"{disk.free / 1e9:.0f} GB"))
    temps = [v for k, _, t, n, v in data
             if k == "Storage" and t == "Temperature" and 0 < v < 100
             and not any(w in n.lower() for w in ("warning", "critical", "limit"))]
    add("Disco max", max(temps, default=0), "{:.0f} C")
    minutes = int(time.time() - psutil.boot_time()) // 60
    det.append(("Acceso da", f"{minutes // 1440}g {minutes // 60 % 24}h {minutes % 60}m"))
    det += [(n, f"{v:.0f} rpm") for n, v in fans]
    fields += [f"D:{a}={b}" for a, b in det[:MAX_DETAILS]]
    return ";".join(fields).encode("ascii", "replace") + b"\n"


class Port(serial.Serial):
    """Seriale su cui possono scrivere sia il monitor sia l'ascolto della musica."""

    def __init__(self):
        self.lock = threading.Lock()
        super().__init__()

    def write(self, data):
        with self.lock:
            return super().write(data)


def open_port(name):
    port = Port()
    port.port = name
    port.baudrate = 115200
    port.timeout = 0.1
    port.write_timeout = 2
    port.dtr = False  # evita di riavviare la scheda
    port.rts = False
    port.open()
    port.reset_input_buffer()  # niente comandi vecchi
    return port


def handle(raw, runner):
    """Una riga arrivata da uno dei due schermi; restituisce l'eventuale messaggio di risposta."""
    if raw.startswith("CMD;"):
        return runner.handle(raw[4:])
    if raw.startswith("TOUCH;"):
        log.info(raw)
    return ""


def serve(port, send, inbox, runner, until, claude, feed=None):
    """Fino a `until` ascolta i pulsanti premuti sui due schermi."""
    while True:
        replies = [runner.tick()]
        if port:
            replies.append(handle(port.readline().decode("ascii", "replace").strip(), runner))
        try:
            while True:
                replies.append(handle(inbox.get(timeout=0 if port else 0.1), runner))
        except queue.Empty:
            pass
        if claude.poll():
            send(claude.line())
        if feed:
            feed()
        for reply in filter(None, replies):
            send(f"M;{reply}\n".encode("ascii", "replace"))
        if time.monotonic() >= until:
            return


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", help="porta seriale (predefinita: cerca il CH340)")
    ap.add_argument("--count", type=int, default=0, help="invii da fare, 0 = continuo")
    args = ap.parse_args()

    handler = logging.handlers.RotatingFileHandler(LOG, maxBytes=200_000, backupCount=1, encoding="utf-8")
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(message)s",
                        handlers=[handler, logging.StreamHandler()] if args.count else [handler])
    runner = Runner(log)
    claude = Sessions()
    tokens = TokenCounter(log=log)
    tokens.start()
    computer = Computer()
    computer.IsCpuEnabled = True
    computer.IsGpuEnabled = True
    computer.IsMemoryEnabled = True
    computer.IsMotherboardEnabled = True
    computer.IsStorageEnabled = True
    computer.Open()
    port = None
    next_try = 0.0
    inbox = queue.Queue(maxsize=50)  # righe dal tablet

    actions = Log(claude)
    actions_ok = True

    def from_tablet(raw):
        if raw.startswith("CLA;"):  # pagina Claude aperta sul tablet
            actions.ask(raw)
            return
        try:
            inbox.put_nowait(raw)
        except queue.Full:
            pass

    tab = tablet_link.Tablet(from_tablet, log).start() if tablet_link.configured() else None

    def send_music(data):
        if tab:
            tab.write(data)
        p = port
        try:
            if p and p.is_open:
                p.write(data)
        except Exception:  # scheda scollegata: se ne occupa il ciclo principale
            pass

    def feed():
        nonlocal actions_ok
        try:
            for row in actions.poll():
                tab.write(row)
            actions_ok = True
        except Exception as e:  # la pagina Claude non deve mai fermare il monitor
            if actions_ok:
                log.info("Azioni di Claude non disponibili: %s", type(e).__name__)
            actions_ok = False

    def send(data):
        if tab:
            tab.write(data)
        if port:
            port.write(data)

    Listener(send_music, log).start()
    SongWatcher(send_music, log).start()
    if tab:  # solo il tablet sa recitare i programmi
        AppWatcher(tab.write, log).start()
    sent = 0
    last_error = None
    try:
        while not args.count or sent < args.count:
            start = time.monotonic()
            try:
                if port is None and start >= next_try:
                    next_try = start + 3
                    name = args.port or find_port()
                    if name:
                        port = open_port(name)
                        log.info("Collegato a %s", name)
                        last_error = None
                    elif last_error != "assente":
                        last_error = "assente"
                        log.info("ESP32 non trovato, lo cerco ogni 3 s")
                line = build_line(computer)
                send(line)
                claude.poll()
                send(claude.line())
                send(b"K;%d\n" % tokens.total)
                if args.count:
                    print(line.decode().strip())
                serve(port, send, inbox, runner, start + INTERVAL, claude, feed if tab else None)
                if sent == 3:
                    log.info("Dati inviati: %s", line.decode().strip())
                sent += 1
            except (serial.SerialException, OSError) as e:
                if str(e) != last_error:
                    log.info("Errore seriale, riprovo ogni 3 s: %s", e)
                    last_error = str(e)
                if port:
                    port.close()
                port = None
                next_try = time.monotonic() + 3
                if not tab or not tab.up:
                    runner.pending = None
                time.sleep(0.5)
    except KeyboardInterrupt:
        pass
    finally:
        if port:
            port.close()
        computer.Close()


if __name__ == "__main__":
    try:
        main()
    except Exception:
        log.exception("Errore imprevisto")
        raise
