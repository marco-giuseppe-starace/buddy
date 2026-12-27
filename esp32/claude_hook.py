"""Hook di Claude Code: avvisa pc_monitor.py di cosa sta facendo la sessione.

Invia solo evento, id sessione e nome dello strumento, e solo a questo PC.
Non stampa nulla e non fallisce mai, per non disturbare Claude Code.
"""
import json
import os
import socket
import sys

try:
    # Le sessioni aperte nell'app desktop arrivano gia' alla scheda via Bluetooth.
    if os.environ.get("CLAUDE_CODE_ENTRYPOINT") != "claude-desktop":
        d = json.loads(sys.stdin.buffer.read())
        msg = {"e": d.get("hook_event_name"), "s": d.get("session_id"), "t": d.get("tool_name") or ""}
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
            s.sendto(json.dumps(msg).encode(), ("127.0.0.1", 47813))
except Exception:
    pass
