"""Comandi che il display puo far eseguire al PC. Solo quelli in elenco sono accettati."""
import ctypes
import subprocess
import time

GRACE = 10  # secondi per annullare spegnimento e riavvio
NO_WINDOW = 0x08000000


def key(code):
    ctypes.windll.user32.keybd_event(code, 0, 0, 0)
    ctypes.windll.user32.keybd_event(code, 0, 2, 0)


def open_app(target):
    # Passando da explorer le app si aprono senza i permessi di amministratore.
    subprocess.Popen(["explorer.exe", target])


def power(flag):
    # Senza /f: un programma con lavoro non salvato puo ancora fermare lo spegnimento.
    subprocess.run(["shutdown.exe", flag, "/t", "0"], creationflags=NO_WINDOW, check=True)


def screen_off():
    ctypes.windll.user32.PostMessageW(0xFFFF, 0x0112, 0xF170, 2)


COMMANDS = {
    "play": ("", lambda: key(0xB3)),
    "next": ("", lambda: key(0xB0)),
    "prev": ("", lambda: key(0xB1)),
    "volup": ("", lambda: key(0xAF)),
    "voldown": ("", lambda: key(0xAE)),
    "mute": ("", lambda: key(0xAD)),
    "browser": ("Apro il browser", lambda: open_app("https://www.google.com")),
    "files": ("Apro Esplora file", lambda: subprocess.Popen(["explorer.exe"])),
    "calc": ("Apro la calcolatrice", lambda: open_app(r"C:\Windows\System32\calc.exe")),
    "taskmgr": ("Apro Gestione attivita", lambda: open_app(r"C:\Windows\System32\Taskmgr.exe")),
    "settings": ("Apro le impostazioni", lambda: open_app("ms-settings:")),
    "snip": ("Cattura schermo", lambda: open_app("ms-screenclip:")),
    "lock": ("PC bloccato", lambda: ctypes.windll.user32.LockWorkStation()),
    "screenoff": ("Monitor spento", screen_off),
    "sleep": ("Sospensione...", lambda: ctypes.windll.powrprof.SetSuspendState(0, 0, 0)),
}
DELAYED = {
    "shutdown": ("Spegnimento", lambda: power("/s")),
    "restart": ("Riavvio", lambda: power("/r")),
}


class Runner:
    def __init__(self, log):
        self.log = log
        self.pending = None  # (scadenza, nome, azione)

    def handle(self, name):
        """Esegue un comando e restituisce il messaggio per il display."""
        self.log.info("Comando: %s", name)
        if name == "cancel":
            had, self.pending = self.pending, None
            return "Annullato" if had else "Niente da annullare"
        if name in DELAYED:
            label, action = DELAYED[name]
            self.pending = (time.monotonic() + GRACE, name, action)
            return f"{label} tra {GRACE} s - tocca Annulla"
        if name not in COMMANDS:
            return "Comando sconosciuto"
        text, action = COMMANDS[name]
        return self._run(name, action) or text

    def tick(self):
        if self.pending and time.monotonic() >= self.pending[0]:
            _, name, action = self.pending
            self.pending = None
            self.log.info("Eseguo: %s", name)
            return self._run(name, action)
        return ""

    def _run(self, name, action):
        try:
            action()
        except Exception:
            self.log.exception("Comando %s non riuscito", name)
            return "Comando non riuscito"
        return ""
