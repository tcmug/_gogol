---
name: gogol
description: >
  How to use the gogol tools (gogol.recall, literal, delve, links, metrics, get, related,
  remember, forget, status). Load when searching code by meaning, tracing callers/callees,
  ranking refactor candidates, or storing a durable finding as a note.
---

# gogol in Vibe

gogol is a local semantic code index plus a note store. Its tools are already scoped to
the repo you are working in; pass `scope` only to search another repo (a name like `web`
or a path), or `scope: "all"` for every indexed repo.

| Need | Tool |
|---|---|
| Find code by meaning | `gogol.recall` (`text`) |
| Find an exact string or symbol | `gogol.literal` (`pattern`) |
| A symbol's definition, callers, callees | `gogol.delve` (`symbol`) |
| Walk the call/import graph | `gogol.links` (`node`, `direction`, `kind`) |
| Refactor candidates by complexity | `gogol.metrics` |
| Full entry by id / similar entries | `gogol.get` / `gogol.related` (`id`) |
| Store a durable finding | `gogol.remember` (`content`; `consolidate` to replace a note) |

Results are already trimmed to relevant hits; paths are relative to the `repo` shown
once at the top. Prefer recall/delve over grep for "where is X handled" questions. Notes outlive the
session: write one for decisions and findings worth keeping.
