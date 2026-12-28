---
name: bnm-mcp
description: Use the BNMExplorer MCP endpoint to inspect a local Unity debug build.
---

## Choose a starting point

- For a browser task, read [Explorer windows](../../api/workspace.md) or request the `workspace` topic.
- For Lua runtime checks, start with [Getting started](../../api/start.md).
- For field snapshots, see the [Probe walkthrough](../../api/probe.md).

## Workflow

Connect to /mcp on the private device connection. Initialize, send the initialized notification and request tools/list. Check the advertised input schema for each call. Call lua_api_docs with a topic before writing Lua. Read a scene_branch page or search_symbols first. Continue with the returned cursor. Use small pages and stop on stale data. Before writing, confirm the object and previous value. Check isError, then read the result back. Use lua_stop or dump_cancel if the operation is still running.

Use calls_reasons to investigate missing entries. For read-only method previews, start with native.resolve and retry if pending. Use native.read for bytes and native.disasm for instructions. Treat the nearest indexed method as an estimate. Use mod_list, mod_hooks and mod_profiler for an overview. Reload and unload require the exact mod id.
