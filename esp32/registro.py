"""Cosa sta facendo Claude Code: legge il registro locale della sessione e ne ricava le sole azioni.

Le richieste dell'utente e le risposte di Claude vengono scartate qui e non lasciano mai il PC. Funziona solo
mentre il tablet lo chiede (CLA;comando completo;ha gia' le righe), cioe' con la pagina Claude aperta.
"""
import datetime
import json
import re
import time
import unicodedata
from pathlib import Path
from urllib.parse import urlsplit

SEP = "\x1f"
ROWS = 14           # quante ne stanno sullo schermo
TAIL = 3_000_000    # del registro si legge solo la fine
ASK_FOR = 10        # secondi di validita' di una richiesta del tablet
OPEN, OK, BAD, CUT = range(4)

SECRETS = [(re.compile(p, re.I | re.S), r) for p, r in (
    (r"-----BEGIN.*?(-----END[^-]*-----|$)", "***"),
    (r"([a-z][a-z0-9+.-]*://)[^/\s@]+@", r"\1***@"),
    (r"\b(authorization\W{0,3}\s*(?:bearer|basic|token)?|bearer)\s+[^\s'\"]+", r"\1 ***"),
    (r"(--?[\w-]*(?:passw(?:or)?d|token|secret|key|psk)[\w-]*\s+)(\"[^\"]*\"|'[^']*'|[^\s;&|]+)", r"\1***"),
    (r"([\w-]*(?:passw(?:or)?d|passphrase|pwd|token|secret|segret[oa]|api[_-]?key|access[_-]?key|psk)[\w-]*)"
     r"(['\"]?\s*[=:]\s*)(\"[^\"]*\"|'[^']*'|[^\s;&|]+)", r"\1\2***"),
    (r"(\bsshpass\s+-p\s*|\bcurl\b[^|;&\n]*?\s(?:-u|--user)[ =]?)(\"[^\"]*\"|'[^']*'|\S+)", r"\1***"),
    (r"\b(sk|pk|gh[pousr]|github_pat|xox[a-z]|glpat|AKIA|AIza)[-_]?[A-Za-z0-9_-]{12,}", "***"),
    (r"[\w.+-]+@[\w-]+(\.[\w-]+)+", "***"),
    (r"(?<![\w/\\.-])(?=[A-Za-z0-9+_=-]*\d)(?=[A-Za-z0-9+_=-]*[A-Za-z])[A-Za-z0-9+_=-]{28,}", "***"),
)]
SKIP = {"cd", "echo", "sleep", "export", "set", "for", "do", "done", "if", "then", "else", "fi", "while", "wait", "true",
        "false", "printf", "exit", "return", "in", "case", "esac", "function", "local", "unset", "read", "foreach"}
RUNNERS = {"python", "python3", "bash", "sh", "node", "powershell"}


def plain(s, n):
    """Una riga sola di caratteri semplici, senza cio' che somiglia a una password."""
    s = str(s or "")[:6000]
    for p, r in SECRETS:
        s = p.sub(r, s)
    s = unicodedata.normalize("NFKD", s).encode("ascii", "ignore").decode()
    s = " ".join(re.sub(r"[\x00-\x1f\x7f]", " ", s).split())
    return s if len(s) <= n else s[:n - 3] + "..."


def name(path):
    return re.split(r"[\\/]", str(path or "").rstrip("\\/"))[-1]


def programs(cmd):
    """Senza una descrizione si dicono solo i programmi usati, mai gli argomenti."""
    out = []
    # via i testi tra virgolette e tutto cio' che segue "|": resterebbero pezzi di argomenti
    cmd = re.sub(r"\\\n", " ", str(cmd or "").split("<<")[0])
    cmd = re.sub(r"\"(?:\\.|[^\"\\])*(?:\"|$)|'[^']*(?:'|$)", "''", cmd)
    for part in re.split(r"&&|\|\||[;\n]", cmd):
        words = part.split("|")[0].strip("& ()").split()
        while words and (re.match(r"^\$?\w+=", words[0]) or words[0] in ("do", "then", "else", "{", "sudo", "timeout") or words[0].isdigit()):
            words.pop(0)
        w = name(words[0].strip("\"'")).lower().removesuffix(".exe") if words else ""
        if not re.fullmatch(r"[a-z][a-z0-9_.-]{0,24}", w) or w in SKIP:
            continue
        if w in RUNNERS and len(words) > 1 and re.fullmatch(r"[\w./\\:~-]+\.(py|sh|js|ps1)", words[1]):
            w = name(words[1])
        if w not in out:
            out.append(w)
    return ", ".join(out[:10]) or "un comando"


def describe(tool, i):
    """(verbo, testo breve, comando completo) di uno strumento."""
    file = i.get("file_path") or i.get("notebook_path")
    if tool == "Read":
        return "Legge", name(file), file
    if tool in ("Edit", "NotebookEdit", "MultiEdit"):
        return "Modifica", name(file), file
    if tool == "Write":
        return "Scrive", name(file), file
    if tool in ("Bash", "PowerShell"):
        return "Esegue", i.get("description") or programs(i.get("command")), i.get("command")
    if tool in ("Grep", "Glob"):
        return "Cerca", i.get("pattern"), f"{i.get('pattern')}  in  {i.get('path') or 'cartella del progetto'}"
    if tool == "WebSearch":
        return "Web", i.get("query"), i.get("query")
    if tool == "WebFetch":
        return "Apre", urlsplit(str(i.get("url") or "")).hostname, i.get("url")
    if tool in ("Agent", "Task"):
        return "Delega", i.get("description"), i.get("description")
    if tool == "Skill":
        return "Usa", i.get("skill"), i.get("skill")
    if tool == "ToolSearch":
        return "Prepara", "altri strumenti", ""
    if tool in ("AskUserQuestion", "ExitPlanMode"):
        return "Chiede", "aspetta la tua risposta", ""
    if tool.startswith("mcp__"):
        server, _, what = tool[5:].partition("__")
        return "Servizio", f"{server}: {what}".replace("_", " "), ""
    return "Usa", tool, ""


class Log:
    def __init__(self, sessions, root=None):
        self.sessions = sessions
        self.root = Path(root or Path.home() / ".claude" / "projects")
        self.until = self.next = self.look = 0.0
        self.full = self.fresh = False
        self.file, self.pos, self.project, self.moved = None, 0, "", 0.0
        self.rows, self.ids, self.seq, self.changed, self.said = [], {}, 0, [], None

    def ask(self, raw):
        """Richiesta del tablet, dal filo del collegamento."""
        p = raw.split(";")
        full = len(p) > 1 and p[1] == "1"
        if full != self.full or len(p) < 3 or p[2] != "1" or time.monotonic() > self.until:
            self.fresh = True
        self.full = full
        self.until = time.monotonic() + ASK_FOR

    def poll(self):
        """Righe da mandare al tablet (vuoto se nessuno guarda)."""
        now = time.monotonic()
        if now > self.until or (now < self.next and not self.fresh):
            return []
        self.next = now + 0.7
        if now >= self.look:
            self.look = now + 3
            self.choose()
        self.read()
        state = self.state()
        if state == 0:  # finito: cio' che e' rimasto a meta' e' stato interrotto
            for r in self.rows:
                if r["end"] == OPEN:
                    r["end"] = CUT
                    self.changed.append(r)
        out, status = [], f"C;S;{state};{plain(self.project, 24)}\n"
        if self.fresh:
            self.fresh, self.said, self.changed = False, None, list(self.rows)
            out.append("C;Z\n")
        if status != self.said:
            self.said = status
            out.append(status)
        for r in {r["n"]: r for r in self.changed if r in self.rows}.values():
            full = plain(r["full"], 560) if self.full else ""
            out.append("C;R;" + SEP.join((str(r["n"]), str(r["end"]), r["at"], r["verb"], r["text"], full)) + "\n")
        self.changed = []
        return [x.encode("ascii", "replace") for x in out]

    def state(self):
        s = self.sessions.items.get(self.file.stem) if self.file else None
        if s and s[0] == "wait":
            return 2
        busy = any(r["end"] == OPEN for r in self.rows)
        if s:
            return int(s[0] == "run" and (busy or time.monotonic() - s[1] < 600))
        return int(time.time() - self.moved < (600 if busy else 30))

    def choose(self):
        best = {}
        for f in self.root.glob("*/*.jsonl"):
            try:
                best[f] = f.stat().st_mtime
            except OSError:
                pass
        if not best:
            return
        f = max(best, key=best.get)
        if self.file in best and best[f] - best[self.file] < 60:  # due sessioni insieme: non si salta di continuo
            f = self.file
        self.moved = best[f]
        if f != self.file:
            self.file, self.project, self.rows, self.ids, self.fresh = f, "", [], {}, True
            self.pos = max(0, f.stat().st_size - TAIL)

    def read(self):
        if not self.file:
            return
        try:
            if self.file.stat().st_size < self.pos:
                self.pos = 0
            with open(self.file, "rb") as h:
                h.seek(self.pos)
                for raw in h:
                    if not raw.endswith(b"\n"):
                        break
                    self.pos += len(raw)
                    if b'"tool_use' in raw:  # tutto il resto non viene nemmeno interpretato
                        self.line(raw)
        except OSError:
            pass

    def line(self, raw):
        try:
            d = json.loads(raw)
            if d.get("type") not in ("assistant", "user") or d.get("isSidechain"):
                return
            blocks = d["message"]["content"]
            for b in blocks if isinstance(blocks, list) else ():
                if b.get("type") == "tool_use" and d["type"] == "assistant" and b["id"] not in self.ids:
                    self.project = name(d.get("cwd")) or self.project
                    at = datetime.datetime.fromisoformat(d["timestamp"].replace("Z", "+00:00")).astimezone()
                    verb, text, full = describe(str(b["name"]), b.get("input") or {})
                    self.seq += 1
                    r = {"n": self.seq, "end": OPEN, "at": at.strftime("%H:%M"), "verb": verb, "text": plain(text, 110), "full": full}
                    self.ids[b["id"]] = r
                    self.rows = (self.rows + [r])[-ROWS:]
                    self.changed.append(r)
                elif b.get("type") == "tool_result" and b.get("tool_use_id") in self.ids:
                    r = self.ids[b["tool_use_id"]]
                    r["end"], r["full"] = BAD if b.get("is_error") else OK, r["full"] if r in self.rows else ""
                    self.changed.append(r)
        except (ValueError, KeyError, TypeError, AttributeError):
            return
