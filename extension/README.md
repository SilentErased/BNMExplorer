# LuaBNM for VS Code

Edit `.luab` scripts on your PC and run them on the headset.

## Set up

1. Start the game with BNM Explorer on the headset. Both devices need the same network.
2. Install `luabnm-1.0.0.vsix`: Extensions view, `...` menu, **Install from VSIX**.
3. Run **LuaBNM: Connect to device** and enter the headset IP.

The status bar shows the connection. Output from `print` and from scripts that run later appears in the **LuaBNM** output panel.

## What it does

| Action | How |
| --- | --- |
| Run the open file | `Ctrl+Alt+R` or the play button |
| Stop all scripts | Stop button or **LuaBNM: Stop running scripts** |
| Copy files to the device | Automatic on save. **LuaBNM: Sync workspace to device** copies everything. |
| Run after every save | Turn on `luabnm.runOnSave` |

Saved files land in the device workspace under the same relative path, so `require("lib.util")` works the same on both sides. A deleted file is removed from the device.

## Completion

Suggestions come from the running game, so they match its assemblies.

- `find_class("Unity` lists matching classes.
- `find_class("UnityEngine.Camera", "Assem` lists assemblies.
- `hook_method("Player", "Tak` lists methods of `Player`.
- After `local cam = find_class("UnityEngine.Camera")`, typing `cam:` lists its methods and fields.

Class names work in `find_class`, `has_class`, `find_object`, `find_objects_of_type`, `dump_class`, `enum_values`, `enum_name`, `make_array`, `new_struct` and `hook_method`. Hover and signature help cover the built-in functions, including `memory.patch`.

## Settings

| Setting | Default | Meaning |
| --- | --- | --- |
| `luabnm.host` | empty | Headset IP. Asked on connect when empty. |
| `luabnm.port` | 4192 | BNM Explorer port |
| `luabnm.syncOnSave` | true | Upload on save |
| `luabnm.runOnSave` | false | Run after upload |
| `luabnm.runOnMainThread` | true | Run on the Unity main thread |
| `luabnm.syncGlob` | `**/*.{luab,lua}` | Files that are mirrored |
| `luabnm.pollInterval` | 400 | Output polling in ms |

## Limits

- Sync goes from PC to device. Edits made in the browser editor are not pulled back.
- Completion needs the game loaded. Before that the list is empty.
- The connection is plain HTTP on your local network. Do not expose port 4192 to the internet.

## Build

```powershell
./build.ps1
```

Writes `dist/luabnm-<version>.vsix`. Node.js 18 or newer is the only requirement.
