"""Stato delle sessioni di Claude Code, ricevuto da claude_hook.py."""
import json
import re
import socket
import time

PORT = 47813
STALE = 600        # dopo 10 min senza notizie una sessione non e' piu' "al lavoro"
FORGET = 4 * 3600
ASKING = ("AskUserQuestion", "ExitPlanMode")  # strumenti che aspettano una risposta


class Sessions:
    def __init__(self, port=PORT):
        self.items = {}  # id -> [stato, ora, strumento]
        self.done = 0
        self.port, self.sock, self.retry = port, None, 0.0
        self.open()

    def open(self):
        # Al riavvio la porta puo' essere ancora del monitor precedente: si riprova.
        if self.sock or time.monotonic() < self.retry:
            return
        self.retry = time.monotonic() + 3
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        try:
            s.bind(("127.0.0.1", self.port))
            s.setblocking(False)
            self.sock = s
        except OSError:
            s.close()

    def poll(self):
        """Legge gli avvisi arrivati; True se lo stato e' cambiato."""
        before = self.line()
        self.open()
        while self.sock:
            try:
                raw = self.sock.recv(4096)
            except OSError:
                break
            try:
                d = json.loads(raw)
                self.event(str(d["e"]), str(d["s"])[:64], str(d.get("t", "")))
            except (ValueError, KeyError, TypeError):
                continue
        return self.line() != before

    def event(self, e, sid, tool):
        now = time.monotonic()
        tool = re.sub(r"[^A-Za-z0-9_ -]", "", tool.split("__")[-1])[:20]
        if e == "SessionEnd":
            self.items.pop(sid, None)
        elif e == "SessionStart":
            self.items[sid] = ["idle", now, ""]
        elif e == "Stop":
            self.items[sid] = ["idle", now, ""]
            self.done += 1
        elif e == "PermissionRequest" or (e == "PreToolUse" and tool in ASKING):
            self.items[sid] = ["wait", now, tool]
        elif e in ("UserPromptSubmit", "PreToolUse", "PostToolUse"):
            self.items[sid] = ["run", now, tool if e == "PreToolUse" else ""]

    def line(self):
        now = time.monotonic()
        self.items = {k: v for k, v in self.items.items() if now - v[1] < FORGET}
        live = [v for v in self.items.values() if now - v[1] < STALE]
        wait = [v for v in live if v[0] == "wait"]
        run = [v for v in live if v[0] == "run"]
        newest = max(wait or run, key=lambda v: v[1], default=("", 0, ""))
        return f"V;{len(self.items)};{len(run)};{len(wait)};{self.done};{newest[2]}\n".encode("ascii")
