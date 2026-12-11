#!/usr/bin/env python3
"""Hook tests for the gogol Vibe plugin, driven by JSON payloads.

Feeds gogol_hooks.py the payloads Vibe would send and checks its output. No gogol
daemon is needed. Run: python3 plugin/tests/test_hooks.py
"""

from __future__ import annotations

import json
import subprocess
import sys
from pathlib import Path

HOOK = Path(__file__).resolve().parent.parent / "hooks" / "gogol_hooks.py"
BASE = {"session_id": "s1", "cwd": "/repo/a", "transcript_path": "", "parent_session_id": None}
failures = 0


def check(cond: bool, msg: str) -> None:
    global failures
    print(("PASS " if cond else "FAIL ") + msg)
    if not cond:
        failures += 1


def run_hook(payload: dict) -> dict | None:
    out = subprocess.run([sys.executable, str(HOOK)], input=json.dumps(payload),
                         capture_output=True, text=True, timeout=20)
    assert out.returncode == 0, out.stderr
    return json.loads(out.stdout) if out.stdout.strip() else None


def pre(tool: str, args: dict, **extra) -> dict | None:
    return run_hook({**BASE, "hook_event_name": "pre_tool", "tool_name": tool,
                     "tool_call_id": "c", "tool_input": args, **extra})


def main() -> int:
    r = pre("gogol.recall", {"text": "auth"})
    check(r == {"hook_specific_output": {"tool_input": {"text": "auth", "scope": "/repo/a"}}},
          "recall without scope gets scope = cwd")
    check(pre("gogol.recall", {"text": "x", "scope": "web"}) is None, "explicit scope is left alone")
    check(pre("gogol.recall", {"text": "x", "ref": "abc"}) is None, "explicit ref is left alone")
    r = pre("gogol.recall", {"text": "x", "scope": "all"})
    check(r == {"hook_specific_output": {"tool_input": {"text": "x"}}}, "scope 'all' means global")
    for tool in ("delve", "links", "metrics", "literal"):
        r = pre(f"gogol.{tool}", {"symbol": "f"})
        check(r is not None and r["hook_specific_output"]["tool_input"]["scope"] == "/repo/a",
              f"{tool} gets scope = cwd")
    check(pre("gogol.remember", {"content": "n"}) is None, "tools without scope are untouched")
    check(pre("gogol.status", {}) is None, "status is untouched")
    r = pre("mcp_gogol.recall", {"text": "x"})
    check(r is not None and r["hook_specific_output"]["tool_input"]["scope"] == "/repo/a",
          "mcp_gogol.<tool> spelling is recognised")
    check(pre("file_system.bash", {"command": "ls"}) is None, "non-gogol tools are untouched")
    check(pre("gogol.recall", {"text": "x"}, cwd="") is None, "no cwd, no scope")
    check(run_hook({**BASE, "hook_event_name": "session_end"}) is None, "other events pass through")
    print(f"\n{'FAILED' if failures else 'all passed'}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
