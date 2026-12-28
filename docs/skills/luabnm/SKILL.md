---
name: luabnm
description: Inspect Unity game objects and write LuaBNM scripts in an authorized debug build.
---

## Choose a starting point

- For a browser task, read [Explorer windows](../../api/workspace.md) or request the `workspace` topic.
- For Lua runtime checks, start with [Getting started](../../api/start.md).
- For field snapshots, see the [Probe walkthrough](../../api/probe.md).

## Workflow

Read llms.txt, then the topic for the operation. Check il2cpp_loaded and is_main_thread before using Unity. Resolve the fully qualified class and inspect list_fields and list_methods. Select overloads by signature. Keep managed indexes zero-based. Use ptr for addresses. Start with a read and check the returned type before changing state. Keep callback ids for cleanup. If a call times out, inspect state before retrying.

Use snake_case for new functions, variables and filenames. Preserve managed names and the public API. Keep main.lua for wiring. Split larger scripts into local modules. Use the embedded Lua 5.1 libraries and workspace paths. Keep user-facing text short. Preserve credits and avoid decorative boilerplate in library modules.

Check luabnm_capabilities().extensions for mod support. Start with docs/api/mods.md for manifests, ownership, scheduling and unload. Reuse an existing tick hook. Check main_thread_status().tick_phase before subscribing to a Unity phase. Use one shared event loop and cache handles outside it. Give every resource a matching release step. An ordinary repeating task stops on its first error. Mod timers use backoff unless configured otherwise. Verify with a host fixture and mark untested device behavior explicitly.
