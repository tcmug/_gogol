# gogol plugin (Agent Plugins 1.0)

A [Mistral Vibe](https://github.com/mistralai/mistral-vibe) plugin for
[gogol](https://github.com/tcmug/gogol): semantic code search, call graph and notes.

Vibe has no in-process tool API; plugin tools are MCP servers. This plugin runs gogol's
own MCP server (`gogol mcp`) and adds a hook for what a shared MCP process can't know:
which repo a call comes from.

## What it does

- **Tools:** `gogol.recall`, `literal`, `delve`, `links`, `metrics`, `get`, `related`,
  `remember`, `forget`, `status`.
- **Auto-scope:** a `pre_tool` hook sets `scope` to the session's `cwd` when the model
  gives none. `scope: "all"` searches everything.

## Install (Vibe)

Requires `gogol` on `PATH` (Vibe resolves the bare `gogol` command), `python3`, and
gogol's MCP enabled. In `~/.gogol/config`:

```ini
[mcp]
enabled = true
socket = on
```

Link this directory into Vibe's user plugins (Vibe resolves the link and pins the
content per session):

```bash
mkdir -p ~/.vibe/plugins
ln -s "$PWD/plugin" ~/.vibe/plugins/gogol      # run from the gogol checkout
```

If Vibe lists it under **Not loaded** because of the link, copy it instead:
`cp -R plugin ~/.vibe/plugins/gogol`.

Then `/reload-plugins` in a running Vibe session (or start a new one) and check
`/plugins`: `gogol` should be listed with one MCP server, one skill and one hook.
To update after a `git pull`, run `/reload-plugins` (re-copy first if you copied); hook changes apply to
new sessions.

Other Agent Plugins clients (Cursor, Copilot, Codex, Kiro, ...) load the portable core
(`plugin.json`, `mcp.json`, `skills/`) and ignore `ai.mistral.vibe/`: they get the tools
and the skill, without auto-scope.

## Tests

```bash
python3 plugin/tests/test_hooks.py   # JSON payloads through the hook; no daemon needed
```

Not yet verified inside a running Vibe (no live session tested): Vibe's exact tool name
for plugin MCP tools at hook time (the hooks accept `gogol.x`, `mcp_gogol.x`, `gogol_x`),
and whether Vibe accepts the hook-added `scope` argument.
