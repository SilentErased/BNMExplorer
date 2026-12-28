<p align="center">
  <img src=".github/assets/banner.webp" width="520" alt="BNMExplorer">
</p>

<h1 align="center">BNM Explorer</h1>

<div align="center">

[![Releases](https://img.shields.io/github/v/release/SilentErased/BNMExplorer.svg?label=Release)](https://github.com/SilentErased/BNMExplorer/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/SilentErased/BNMExplorer/total?label=Downloads)](https://github.com/SilentErased/BNMExplorer/releases)
[![License](https://img.shields.io/github/license/SilentErased/BNMExplorer.svg?label=License)](https://github.com/SilentErased/BNMExplorer/blob/main/LICENSE)

</div>

---

<p align="center">
  <a href="https://discord.gg/RrWgzYuEms">Discord</a> ·
  <a href="https://github.com/SilentErased/BNMExplorer/releases/latest">Latest release</a> ·
  <a href="https://silenterased.github.io/BNMExplorer/">Documentation</a>
</p>

---

BNM Explorer is a browser-based runtime inspector for Unity IL2CPP apps on ARM64 Android, including standalone VR headsets. Inspect a live scene, browse managed classes and run Lua from a browser.

<p align="center">
  <a href=".github/assets/uc5usat.webp"><img src=".github/assets/uc5usat.webp" width="820" alt="BNM Explorer with the Scene hierarchy, Inspector, Lua console and Object Search open"></a>
</p>

## Demos

<table>
  <tr>
    <th>Zenith UI</th>
    <th>Signal preview</th>
  </tr>
  <tr>
    <td><img src=".github/assets/demos/zenith_menu.gif" width="410" alt="The Zenith menu switching between visual themes"></td>
    <td><img src=".github/assets/demos/interface.gif" width="410" alt="A live camera preview with a compact controls panel"></td>
  </tr>
  <tr>
    <th>LIV camera</th>
    <th>Explorer in VR</th>
  </tr>
  <tr>
    <td><img src=".github/assets/demos/liv_camera.gif" width="410" alt="A camera preview panel in a VR scene"></td>
    <td><img src=".github/assets/demos/workspace.gif" width="410" alt="The Explorer browser interface in a VR headset"></td>
  </tr>
</table>

## What you can inspect

- **Scene and Inspector:** Browse the hierarchy, find objects and inspect components, transforms, fields and properties.
- **Assemblies and instances:** Search assemblies for classes and methods, then find live instances.
- **LuaBNM:** Write and run Lua scripts in the workspace.
- **Signal:** Preview a Unity camera in the browser.
- **Managed dumps:** Export `dump.cs` with method RVAs and file offsets where available. Field offsets describe the in-memory layout and are specific to the Unity build.
- **Rewind integration:** Decompile assemblies.

## Finding a window

Press **Ctrl+K** or choose **Windows** to search by task. Press **F1** or select **Help** to open instructions for the current view. The bottom arrow switches to the previous window.

- [Workspace guide](docs/api/workspace.md) covers the 14 windows, including keyboard and touch controls.
- [LuaBNM quick start](docs/api/start.md) checks the runtime before the first script.
- [Probe](docs/api/probe.md) compares snapshots of active scripts.
- [Camera setup](docs/api/signal.md) covers the Signal viewer and encoder status.
- [Browser documentation](https://silenterased.github.io/BNMExplorer/) includes search, examples and the reference.

## Installation

Use BNM Explorer with a Unity IL2CPP app you own or have permission to debug. The native library runs inside the app. It is not a standalone Android app.

<details>
<summary><b>Load the ARM64 library</b></summary>

Download the [latest release](https://github.com/SilentErased/BNMExplorer/releases/latest) or [build it from source](#build-the-arm64-library). Package `libBNMExplorer.so` in your Android debug build for `arm64-v8a` and load it with the app.

</details>

<details>
<summary><b>Open Explorer in your browser</b></summary>

On the device or headset, open `http://127.0.0.1:4192`. From a computer with the device connected by USB, run:

```sh
adb forward tcp:4192 tcp:4192
```

Open the same address on your computer. For the Signal WebSocket over USB, forward port `4193` as well. Keep the debug server off shared and public networks: it can run Lua and change app state.

</details>

## Build the ARM64 library

Install Python 3, CMake, Ninja and the Android NDK. Set `ANDROID_NDK_HOME` to your NDK directory or set `ANDROID_SDK_ROOT` to an SDK with an installed NDK.

```powershell
.\build.ps1
```

```sh
python3 tools/build_android.py
```

## Support

If this project helped you, you can support the author.

| Platform  | Link | Address |
|-----------|------|---------|
| Solana    | [![SOL](https://img.shields.io/badge/Solana-Donate-9945FF?style=for-the-badge&logo=solana&logoColor=white)](solana:8Nkp3V4p4meuyx1VRyjhVQnx2A7kSat4qy3MKRu8n1ym) | [8Nkp3V4p4meuyx1VRyjhVQnx2A7kSat4qy3MKRu8n1ym](solana:8Nkp3V4p4meuyx1VRyjhVQnx2A7kSat4qy3MKRu8n1ym) |
| Ethereum  | [![ETH](https://img.shields.io/badge/Ethereum-Donate-blue?style=for-the-badge&logo=ethereum)](ethereum:0x41D43B7A5b9Fb3cBb548476bD670d4Fb801c611A) | [0x41D43B7A5b9Fb3cBb548476bD670d4Fb801c611A](ethereum:0x41D43B7A5b9Fb3cBb548476bD670d4Fb801c611A) |
| Litecoin  | [![LTC](https://img.shields.io/badge/Litecoin-Donate-lightgrey?style=for-the-badge&logo=litecoin)](litecoin:ltc1q4cdf02pgq2lx64jp5dsk922jnzdlvt780rqms3) | [ltc1q4cdf02pgq2lx64jp5dsk922jnzdlvt780rqms3](litecoin:ltc1q4cdf02pgq2lx64jp5dsk922jnzdlvt780rqms3) |

## License

[GNU General Public License v3.0](LICENSE).
