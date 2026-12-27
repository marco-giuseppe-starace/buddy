import datetime, json, os, sys, tempfile
from pathlib import Path
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
from gettoni import TokenCounter
now = datetime.datetime.now(datetime.timezone.utc)
def row(i, n, t=now): return json.dumps({"timestamp": t.isoformat(), "message": {"id": i, "usage": {"output_tokens": n}}}) + "\n"
with tempfile.TemporaryDirectory() as d:
    f = Path(d, "p", "a.jsonl"); f.parent.mkdir(); c = TokenCounter(d)
    f.write_text(row("a", 5) + row("a", 50) + row("ieri", 999, now - datetime.timedelta(days=2)) + 'rotto "output_tokens"\n')
    assert c.update() == 50
    r = row("b", 7)
    with open(f, "a") as h: h.write(r[:20])
    assert c.update() == 50
    with open(f, "a") as h: h.write(r[20:])
    assert c.update() == 57 and c.update() == 57
print("OK token")
