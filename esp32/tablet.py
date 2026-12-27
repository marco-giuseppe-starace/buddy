"""Collegamento col tablet Buddy: dal cavo USB se c'e', altrimenti via Wi-Fi dentro SSH (cifrato, chiavi fisse).

Via Wi-Fi il PC trova l'indirizzo chiedendolo alla rete locale; il tablet vero si riconosce dalla sua chiave SSH.
"""
import collections
import socket
import subprocess
import threading
import time
from pathlib import Path

import serial
from serial.tools import list_ports

KEYS = Path(__file__).resolve().parent.parent / "tablet-linux" / "chiavi"
SSH = r"C:\Windows\System32\OpenSSH\ssh.exe"
NO_WINDOW = 0x08000000
ASK, ANSWER = b"BUDDY-TABLET-?", b"BUDDY-TABLET-!"
RETRY = 10
SILENCE = 15  # secondi senza risposte: collegamento morto


def configured():
    return (KEYS / "monitor").exists() and (KEYS / "known_hosts").exists()


def usb_port():
    """Porta seriale del tablet Linux attaccato col cavo (g_serial, con numero di prodotto a4a7)."""
    for p in list_ports.comports():
        if p.vid == 0x0525 and p.pid == 0xA4A7:
            return p.device
    return None


def find(timeout=1.5):
    """Indirizzi che rispondono alla richiesta, da ogni scheda di rete del PC."""
    socks, found = [], []
    for ip in {a[4][0] for a in socket.getaddrinfo(socket.gethostname(), None, socket.AF_INET)}:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        try:
            s.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
            s.bind((ip, 0))
            s.setblocking(False)
            s.sendto(ASK, ("255.255.255.255", 7334))
            socks.append(s)
        except OSError:
            s.close()
    end = time.monotonic() + timeout
    while time.monotonic() < end and not found:
        for s in socks:
            try:
                data, who = s.recvfrom(64)
                if data == ANSWER and who[0] not in found:
                    found.append(who[0])
            except OSError:
                pass
        time.sleep(0.02)
    for s in socks:
        s.close()
    return found


def command(ip):
    return [SSH, "-T", "-F", "none", "-i", str(KEYS / "monitor"), "-o", "IdentitiesOnly=yes", "-o", "BatchMode=yes",
            "-o", "StrictHostKeyChecking=yes", "-o", "HostKeyAlias=buddy-tablet", "-o", "GlobalKnownHostsFile=none",
            "-o", f'UserKnownHostsFile="{KEYS / "known_hosts"}"', "-o", "ConnectTimeout=6",
            "-o", "ServerAliveInterval=5", "-o", "ServerAliveCountMax=2", f"root@{ip}"]


class Tablet:
    """Si collega e ricollega da solo; `write` non blocca mai il monitor."""

    def __init__(self, on_line, log):
        self.on_line, self.log = on_line, log
        self.queue = collections.deque(maxlen=200)
        self.wake = threading.Event()
        self.up = self.switch = False
        self.last_ip = None
        self.song = b""  # il titolo arriva solo quando cambia: si ripete a ogni collegamento

    def start(self):
        threading.Thread(target=self._run, daemon=True).start()
        return self

    def write(self, data):
        if data.startswith(b"N;"):
            self.song = data
        if self.up:
            self.queue.append(data)
            self.wake.set()

    def _run(self):
        said = None
        while True:
            state = "tablet non trovato in rete"
            try:
                usb = usb_port()
                if usb and self._usb_session(usb):
                    said = None
                    self.log.info("Tablet: collegamento USB finito")
                    continue
                for ip in find() or ([self.last_ip] if self.last_ip else []):
                    if self._session(ip):
                        said = None
                        state = "collegamento perso"
                        break
                    state = "il tablet non accetta il collegamento"
            except Exception as e:
                state = f"errore: {e}"
            if self.switch:
                self.switch = False
                continue
            if state != said:
                self.log.info("Tablet: %s, riprovo ogni %d s", state, RETRY)
                said = state
            time.sleep(RETRY)

    @staticmethod
    def _usb_free():
        try:
            serial.Serial(usb_port(), 115200, timeout=0).close()
            return True
        except (serial.SerialException, ValueError):
            return False

    def _usb_session(self, name):
        """Sul cavo risponde "buddy usb", che inoltra le righe al programma."""
        try:
            port = serial.Serial(name, 115200, timeout=0.05, write_timeout=3)
        except serial.SerialException:  # porta usata dalla manutenzione
            return False
        ok, buf, seen, start, asked = False, b"", time.monotonic(), time.monotonic(), 0
        try:
            port.dtr = True
            self.queue.clear()
            if self.song:
                self.queue.append(self.song)
            port.write(b"\nexit\n")  # chiude un'eventuale shell di manutenzione rimasta aperta
            while True:
                now = time.monotonic()
                buf += port.read(max(1, port.in_waiting))
                *lines, buf = buf.split(b"\n")
                for raw in lines:
                    raw = raw.decode("ascii", "replace").strip()
                    if not ok:
                        if raw != "ERR":
                            continue
                        ok = self.up = True
                        self.log.info("Tablet: collegato col cavo (%s)", name)
                    if raw in ("OK", "ERR"):  # solo il programma vero risponde cosi'
                        seen = now
                    self.on_line(raw)
                if not ok:
                    if now - start > 1.2 * (asked + 1) and asked < 4:
                        asked += 1
                        port.write(b"\nECO\n")  # il programma risponde ERR
                    elif now - start > 7:
                        return False
                    continue
                while self.queue:
                    port.write(self.queue.popleft())
                if now - seen > SILENCE:
                    return True
        except (serial.SerialException, OSError):
            return ok
        finally:
            self.up = False
            port.close()

    def _session(self, ip):
        p = subprocess.Popen(command(ip), stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                             stderr=subprocess.DEVNULL, creationflags=NO_WINDOW)
        seen = [time.monotonic()]
        ok = []

        def reader():
            for raw in iter(lambda: p.stdout.readline(4096), b""):
                seen[0] = time.monotonic()
                if not ok:
                    ok.append(1)
                    self.last_ip = ip
                    self.log.info("Tablet: collegato (%s)", ip)
                self.on_line(raw.decode("ascii", "replace").strip())
            p.kill()

        threading.Thread(target=reader, daemon=True).start()
        self.queue.clear()
        if self.song:
            self.queue.append(self.song)
        self.up = True
        try:
            check = time.monotonic() + RETRY
            while p.poll() is None and time.monotonic() - seen[0] < SILENCE:
                if time.monotonic() > check:
                    check = time.monotonic() + RETRY
                    if ok and usb_port() and self._usb_free():
                        self.log.info("Tablet: passo al cavo USB")
                        self.switch = True
                        break
                self.wake.wait(1)
                self.wake.clear()
                while self.queue:
                    p.stdin.write(self.queue.popleft())
                p.stdin.flush()
        except OSError:
            pass
        finally:
            self.up = False
            p.kill()
            p.wait()
        return bool(ok)
