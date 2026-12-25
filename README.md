# CS:S v34 Client
[![GitHub Actions Status](https://github.com/sl1mshady-cs/cssv34-client/actions/workflows/build_cmake.yml/badge.svg)](https://github.com/sl1mshady-cs/cssv34-client/actions/workflows/build_cmake.yml)

Fork of [nillerusr's source engine](https://github.com/nillerusr/source-engine) patched to work with CS:S v34 servers.

**For non-commercial use only.**

Releases can be found [here](https://github.com/sl1mshady-cs/cssv34-client/releases)

---

# Supported platforms:

| Platform      | Status         |
|---------------|-----------------|
| Windows-x86   | ⚠️ Legacy      |
| Windows-amd64 | ✅ Supported   |
| Windows-arm   | ⚠️ Not tested  |
| armeabi-v7a   | ⚠️ Legacy      |
| arm64-v8a     | ✅ Supported   |
| Debian 13     | ✅ Supported   |
| Fedora 45     | ✅ Supported   |
| Ubuntu        | ⚠️ Not tested  |

**For linux users: Nouveau has issues with ToGL, installing nvidia-driver is recommended.**

---

# Features:
- Modern toolchains support
- Fixed many undefined behaviours and bugs
- Touch support(even on windows/linux/osx)
- VTF 7.5 support
- PBR support
- bsp v19-v21 support( bsp v21 support is partial, portal 2 and csgo maps works fine )
- mdl v46-49 support
- Removed useless/unnecessary dependencies
- Features from [CS:GO 2019 leak](https://github.com/rusherr-c/csgo-src)
- RevEmu 9.83 support (almost working ServerBrowser, P2P support)

---

# Contributing
Read [CONTRIBUTING.md](https://github.com/sl1mshady-cs/cssv34-client/blob/master/CONTRIBUTING.md)

# How to Build?
Read [Build Instructions](https://github.com/sl1mshady-cs/cssv34-client/blob/master/BUILDING.md)

---

# How to Run?
- Content can be downloaded from releases tab: [Game and Dedicated Server Content](https://github.com/sl1mshady-cs/cssv34-client/releases/tag/content-v1.0)
- Unpack this content into the output folder that you configurated.
- Run hl2_launcher.exe with `-game cstrike` (you can create .bat file for it)

---

# Debugging the engine
- Set hl2_launcher as the startup project (if it isn't already) by right clicking it and pressing "Set as Startup Project".
- Right click launcher_main, go to properties and click on the debugging section. Set "Command" to point to your compiled `hl2_launcher.exe` (in the your output folder).
- Set "Command Line Arguments" to `-game cstrike -insecure -sw -dev -allowdebug` (feel free to add more such as `+sv_cheats 1`).
- Press "Local Windows Debugger" at the top of Visual Studio to then launch the game and debug it.
