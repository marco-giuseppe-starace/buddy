"""Token generati oggi da Claude Code, sommati dai registri locali (~/.claude/projects).

Dei registri usa solo i conteggi: il testo delle conversazioni viene ignorato.
"""
import datetime
import json
import threading
import time
from pathlib import Path

EVERY = 10


class TokenCounter(threading.Thread):
    def __init__(self, root=None, log=None):
        super().__init__(daemon=True)
        self.root = Path(root or Path.home() / ".claude" / "projects")
        self.log, self.total = log, 0
        self.day, self.offsets, self.seen = None, {}, {}

    def update(self):
        today = datetime.date.today()
        if today != self.day:  # mezzanotte: si riparte da zero
            self.day, self.offsets, self.seen = today, {}, {}
        midnight = time.mktime(today.timetuple())
        for f in self.root.rglob("*.jsonl"):
            try:
                st = f.stat()
                pos = self.offsets.get(f, 0)
                if st.st_size < pos:  # file riscritto
                    pos = 0
                if st.st_mtime < midnight or st.st_size == pos:
                    continue
                with open(f, "rb") as h:
                    h.seek(pos)
                    for raw in h:
                        if not raw.endswith(b"\n"):  # riga ancora in scrittura
                            break
                        pos += len(raw)
                        self.line(raw, today)
                self.offsets[f] = pos
            except OSError:
                continue
        self.total = sum(self.seen.values())
        return self.total

    def line(self, raw, today):
        if b'"output_tokens"' not in raw:
            return
        try:
            d = json.loads(raw)
            m = d["message"]
            when = datetime.datetime.fromisoformat(d["timestamp"].replace("Z", "+00:00")).astimezone()
            n = int(m["usage"]["output_tokens"])
        except (ValueError, KeyError, TypeError, AttributeError):
            return
        if when.date() == today:
            # Lo stesso messaggio e' scritto piu' volte: vale il conteggio piu' alto.
            key = m.get("id") or d.get("uuid")
            self.seen[key] = max(n, self.seen.get(key, 0))

    def run(self):
        while True:
            try:
                self.update()
            except Exception as e:
                if self.log:
                    self.log.info("Conteggio dei token non riuscito: %s", e)
            time.sleep(EVERY)
