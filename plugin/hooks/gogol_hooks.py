#!/usr/bin/env python3
"""Vibe hook for the gogol plugin: scope gogol calls to the session's repo.

Vibe runs each hook as a short-lived process with the payload as JSON on stdin and
reads a JSON response from stdout (empty = passthrough). See docs.mistral.ai/vibe/
code/cli/hooks. Every payload carries the session's cwd, which gogol's shared MCP
process cannot see; this hook carries it into the call.

  pre_tool (gogol tools)  fill `scope` from cwd when the model gave no scope or ref;
                          `scope: "all"` drops the selector (search everything)

Stdlib only.
"""

from __future__ import annotations

import json
import re
import sys

# Tools that take `scope` (repo selector). Others ignore it, and Vibe re-validates
# rewritten arguments against the tool schema, so only add it where it exists.
SCOPED = {"recall", "literal", "delve", "links", "metrics"}


def gogol_tool(tool_name: str) -> str | None:
    """The gogol tool a Vibe tool name refers to, or None if it is not ours.

    Vibe names plugin MCP tools `<namespace>.<tool>` (namespace from plugin.json);
    older spellings use `mcp_<server>.<tool>` or `<ns>_<tool>`. Accept any of them.
    """
    m = re.fullmatch(r"(?:gogol|mcp_gogol)[._](\w+)", tool_name or "")
    return m.group(1) if m else None


def on_pre_tool(p: dict) -> dict | None:
    tool = gogol_tool(p.get("tool_name", ""))
    if tool is None:
        return None
    args = dict(p.get("tool_input") or {})
    if tool in SCOPED and not args.get("scope") and not args.get("ref") and p.get("cwd"):
        args["scope"] = p["cwd"]
    elif args.get("scope") == "all":
        del args["scope"]  # 'all' = global: drop the selector
    else:
        return None
    return {"hook_specific_output": {"tool_input": args}}


def main() -> int:
    payload = json.load(sys.stdin)
    out = on_pre_tool(payload) if payload.get("hook_event_name") == "pre_tool" else None
    if out:
        sys.stdout.write(json.dumps(out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
