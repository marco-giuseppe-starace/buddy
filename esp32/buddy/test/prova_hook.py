"""Prova claude_hook.py + claude_code.py senza scheda (chiudere prima il monitor)."""
import json, os, subprocess, sys, time
R = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, R)
from claude_code import Sessions
S = Sessions()
def go(e, want, tool="", sid="prova", entry="claude-vscode"):
    r = subprocess.run([sys.executable, "-I", "-S", R + "/claude_hook.py"], capture_output=True,
        input=json.dumps({"hook_event_name": e, "session_id": sid, "tool_name": tool, "prompt": "è"}).encode(),
        env={**os.environ, "CLAUDE_CODE_ENTRYPOINT": entry})
    time.sleep(.05); S.poll()
    got = S.line().decode().strip()
    assert (got, r.returncode, r.stdout, r.stderr) == (want, 0, b"", b""), (e, got, want, r)
    print("OK", e, got)
go("SessionStart", "V;1;0;0;0;")
go("UserPromptSubmit", "V;1;1;0;0;")
go("PreToolUse", "V;1;1;0;0;Bash", "Bash")
go("PermissionRequest", "V;1;0;1;0;Bash", "Bash")
go("PostToolUse", "V;1;1;0;0;", "Bash")
go("PreToolUse", "V;1;1;0;0;search", "mcp__drive__search")
go("PreToolUse", "V;1;0;1;0;AskUserQuestion", "AskUserQuestion")
go("UserPromptSubmit", "V;1;0;1;0;AskUserQuestion", entry="claude-desktop")
go("Stop", "V;1;0;0;1;")
go("SessionEnd", "V;0;0;0;1;")
S.sock.close()
