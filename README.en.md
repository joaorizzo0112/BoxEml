<div align="center">
  <img src="https://github.com/user-attachments/assets/bfd08729-60c8-4068-910e-d1179e7e0485" alt="Box Emulator" width="160" />

  <h1>Box Emulator</h1>

  <p><strong>Multi-system desktop emulator in C++17 focused on organized library, performance, and usability.</strong></p>

  <p>
    <img src="https://img.shields.io/badge/VERSION-0.13.0-00bcd4?style=for-the-badge" alt="Version 0.13.0" />
    <img src="https://img.shields.io/badge/STATUS-IN%20DEVELOPMENT-e67e22?style=for-the-badge" alt="In development" />
  </p>

  <p>
    <img src="https://img.shields.io/badge/C%2B%2B-17-00599C?style=for-the-badge&logo=cplusplus&logoColor=white" alt="C++17" />
    <img src="https://img.shields.io/badge/UI-SDL2%20%2B%20DEAR%20IMGUI-2b3e50?style=for-the-badge" alt="SDL2 and Dear ImGui" />
    <img src="https://img.shields.io/badge/ARCHITECTURE-LIBRETRO-7a12d6?style=for-the-badge" alt="libretro-based architecture" />
  </p>

  <h3>Platforms</h3>

  <p>
    <img src="https://img.shields.io/badge/Windows-Supported-0078D4?style=for-the-badge&logo=windows&logoColor=white" alt="Windows supported" />
    <img src="https://img.shields.io/badge/Linux-Supported-FCC624?style=for-the-badge&logo=linux&logoColor=black" alt="Linux supported" />
    <img src="https://img.shields.io/badge/macOS-Planned-777777?style=for-the-badge&logo=apple&logoColor=white" alt="macOS planned" />
  </p>
</div>

---

## 📋 Table of Contents

- [Overview](#overview)
- [Technologies & Architecture](#technologies--architecture)
- [Systems & Formats](#systems--formats)
- [Library, Saves & Presentation](#library-saves--presentation)
- [RetroAchievements & System Files](#retroachievements--system-files)
- [Building](#building)
- [Installation & Usage](#installation--usage)
- [Project Status & Contributing](#project-status--contributing)
- [License](#license)
- [Security & DMCA](#security--dmca)
- [Author](#author)

---

## 🎯 Overview

**Box Emulator** centralizes different video game systems into a single desktop environment, allowing you to manage collections, organize backups, and keep per-game settings independent without interfering with the rest of your library.

### Key Features

- **Library & Organization:** import, search, group by system/category, metadata and local covers
- **Per-Game Profiles:** individual settings applied per title (graphics, controls, BIOS, etc.)
- **Input & Video:** automatic controller detection (via SDL2), hotkey mapping, aspect/scale control, smoothing filters, and multi-screen layouts (Nintendo DS/DSi/3DS)
- **Saves & States:** saves separated by console/game, backup support, and *save states* (per core support)
- **Extras:** **RetroAchievements** integration and BIOS/firmware requirement indicators for compatible cores

---

## ⚙️ Technologies & Architecture

| Component | Technology / Detail |
| :--- | :--- |
| **Language** | C++17 |
| **Window, Audio & Input** | SDL2 |
| **GUI** | Dear ImGui |
| **Emulation Cores** | libretro API (`.dll` / `.so`) |
| **Build System** | Python + Zig (Windows cross-compile) / CMake (Linux) |
| **Rendering** | OpenGL (hardware) + software fallback |
| **Compression/Files** | miniz (ZIP), stb_image |

**Architecture:** The emulator dynamically loads libretro cores. Each core defines its own accepted formats, dependencies, system requirements, and maturity level. The frontend manages library, saves, configs, and presentation, while cores handle pure emulation.

---

## 🎮 Systems & Formats

The tables below list systems in the project scope and their common extensions.

> **⚠️ Important:** Recognizing a file extension **does not mean** the system or game is fully functional in version `0.13.0`. Always check availability and requirements shown in the app or in the active cores of your build.

### Handhelds

| System | Common Extensions | libretro Core | Status |
| :--- | :--- | :--- | :--- |
| Game Boy / Color | `.gb`, `.gbc` | mGBA, SameBoy | Planned / In integration |
| Game Boy Advance | `.gba` | **mGBA 0.11** | ✅ In current header |
| Nintendo DS / DSi | `.nds`, `.dsi` | melonDS, DeSmuME | Planned / In integration |
| Nintendo 3DS / 2DS | `.3ds`, `.cia` | Citra | Planned / In integration |
| Sega Game Gear | `.gg` | Gearsystem | Planned / In integration |
| Atari Lynx | `.lnx` | Handy | Planned / In integration |
| Neo Geo Pocket | `.ngp`, `.ngc` | mednafen_ngp | Planned / In integration |
| PlayStation Portable (PSP) | `.iso`, `.cso` | PPSSPP | Planned / In integration |

### Home Consoles

| System | Common Extensions | libretro Core | Status |
| :--- | :--- | :--- | :--- |
| NES / Famicom | `.nes`, `.fds` | mGBA, FCEUmm | Planned / In integration |
| Super Nintendo (SNES) | `.sfc`, `.smc` | Snes9x | Planned / In integration |
| Nintendo 64 | `.n64`, `.z64`, `.v64` | mupen64plus_next | Planned / In integration |
| Nintendo Wii | `.iso`, `.wbfs`, `.rvz` | Dolphin | Planned / In integration |
| Sega Master System / SG-1000 | `.sms`, `.sg` | Gearsystem | Planned / In integration |
| Sega 32X | `.32x` | PicoDrive | Planned / In integration |
| Atari 2600 / 7800 | `.a26`, `.a78`, `.bin` | Stella2014, ProSystem | Planned / In integration |
| PC Engine / TurboGrafx-16 | `.pce` | mednafen_pce_fast | Planned / In integration |
| PlayStation | `.bin`, `.cue`, `.chd` | PCSX-ReARMed, DuckStation | Planned / In integration |
| PlayStation 2 | `.iso`, `.chd` | **LRPS2 (pcsx2)** | ✅ With 0.11.2+ fixes |

### System-Specific Notes

- **PlayStation 2:** Requires console BIOS. Version 0.11.2+ fixes disc reading (VFS with status-based seek) and OpenGL 4.3 initialization. Software rendering uses 3.3 context.
- **Nintendo DS/DSi/3DS:** Supports vertical, horizontal, and main-screen-with-secondary-in-corner layouts. Touch directed to bottom screen.
- **PlayStation 1:** Multi-disc support (up to 7 + main via CUE/M3U). Save states store disc index.
- **Wii:** Hardware backend with OpenGL. VSync optional.

---

## 📚 Library, Saves & Presentation

- **Collection Organization:** games grouped by system and category, readable titles, local cover storage
- **Saves & Backups:** save files isolated per console/game, with history and backup support planned
- **Save Portability:** saves from other emulators may need conversion or may not be fully compatible
- **Image & Controls:** original aspect ratio without distortion, scale/smoothing modes, secondary screen adaptation, control hotkeys

### Per-Game Graphic Profiles (DS, DSi, PS1, PS2)
- **Original:** native resolution, sharp pixels
- **Balanced:** 2× (DS/DSi/PS1/PS2)
- **High Quality:** 4× (DS/DSi), 2× (PS1), 3× (PS2)
- **Custom:** internal resolution, filters, scale, anisotropic, deinterlacing (PS2)

### Composition Effects (LCD/CRT)
- Drawn by presentation renderer (GPU when accelerated, software fallback)
- Adjustable intensity per game profile
- No RetroArch or external shader dependency

---

## 🏆 RetroAchievements & System Files

### RetroAchievements
Integration planned for compatible systems and cores. Requires a RetroAchievements account and credential configuration in the emulator. Availability varies by game, core, and implementation stage.

### BIOS, Firmware & Additional Files
Some consoles require BIOS, firmware, NAND, or specific system files to boot or run certain games. These files **are not included** with Box Emulator and must be provided by the user at the path indicated by the app.

| System | Typical Required Files |
| :--- | :--- |
| PlayStation 2 | `SCPH-XXXXX.bin` (console BIOS) |
| PlayStation 1 | `scph5500.bin`, `scph5501.bin`, `scph5502.bin` |
| Nintendo DS/DSi | `bios7.bin`, `bios9.bin`, `firmware.bin`, `nand.bin` (DSi) |
| Nintendo 3DS | `aes_keys.txt`, BIOS, NAND (Citra) |
| PSP | `flash0/`, `flash1/`, `flash2/`, `flash3/` (PPSSPP) |
| Game Boy Advance | `gba_bios.bin` (optional, mGBA has free BIOS) |

> Box Emulator **does not distribute** ROMs, games, BIOS, firmware, or proprietary files. Use only legally obtained copies in compliance with your region's laws.

---

## 🔨 Building

### Prerequisites

**Windows (cross-compile via Zig):**
- Python 3.x
- Zig 0.13
- (Optional) GNU Make for recompiling specific cores

**Linux / macOS (native):**
- C++17 compiler (GCC ≥ 11, Clang ≥ 14, MSVC ≥ 19.3)
- CMake 3.16+
- Development libraries: SDL2, libcurl (Linux), OpenGL
- `pkg-config` (Linux)

### Windows (x64)

```bash
# From repository root
python tools/build.py --target windows --zig zig
```
- Produces `BoxEml.exe` in root
- To run: place `BoxEml.exe` in extracted app folder (alongside `SDL2.dll`, `cores/`, `assets/`)
- Recompile PS1 core: `python tools/build_ps1.py --target windows --zig zig` (requires GNU Make)

### Linux (x64)

```bash
# Option 1: Python script (uses native compiler)
python3 tools/build.py --target native

# Option 2: CMake (recommended for development)
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```
- Produces `BoxEml-Linux` (or `BoxEml` with CMake)
- Loads `*_libretro.so` libraries

### Expected Output Structure
```
BoxEml.exe (or BoxEml-Linux)
├── SDL2.dll / libSDL2-2.0.so.0
├── cores/
│   ├── mGBA_libretro.dll/.so
│   ├── pcsx2_libretro.dll/.so
│   ├── ...other cores...
├── assets/
│   ├── engine/ (Dolphin.zip, PPSSPP.zip, info/, freebios/)
│   ├── pads/ (controller images)
│   ├── BoxEml.ico, BoxEml.png, Inter.ttf, app.manifest, app.rc
└── licenses/ (license texts for cores and dependencies)
```

---

## 📦 Installation & Usage

### Windows (End User)
1. Download latest **Release** from [Releases](https://github.com/joaorizzo0112/BoxEml/releases)
2. Download `BoxEml-windows-x64.zip` and extract it (the package includes `BoxEml.exe` and `SDL2.dll`)
3. Run `BoxEml.exe`
4. Keep `SDL2.dll`, `cores/` and `assets/` next to the executable
5. Configure BIOS/firmware in **Tools → Systems and BIOS**

### Linux
```bash
# Via Release (pre-built package, includes libSDL2-2.0.so.0)
wget https://github.com/joaorizzo0112/BoxEml/releases/latest/download/BoxEml-linux-x64.tar.gz
tar -xzf BoxEml-linux-x64.tar.gz
chmod +x BoxEml-Linux
./BoxEml-Linux

# Or build from source (see Building section)
```

### First Run
1. Open **Tools → Systems and BIOS** → **Recognize BIOS folder**
2. Import your games (drag folders/files or use **Import** in library)
3. Configure controls in **Tools → Controls**
4. Adjust per-game graphics in **Game Details → Graphics**

---

## 📊 Project Status & Contributing

| Area | Status |
| :--- | :--- |
| **Core / Frontend** | ✅ Functional (library, saves, profiles, UI) |
| **Build System** | ✅ Windows (Zig) + Linux (CMake/Python) |
| **mGBA Core (GBA/GB/GBC)** | ✅ Integrated in header |
| **LRPS2 Core (PS2)** | ✅ With 0.11.2+ fixes |
| **Other libretro cores** | 🔄 Continuous integration |
| **Linux Frontend** | ✅ Functional |
| **macOS** | 📋 Planned |
| **RetroAchievements** | 🔄 Partial / In development |

### Contributing

1. **Issues:** Report bugs, suggest improvements, or request systems/cores
2. **Pull Requests:**
   - Fork → branch `feature/name` → atomic commits → PR against `main`
   - Follow existing code style (C++17, headers in `src/*.hpp`)
   - Test local build (`python tools/build.py --target windows|native`)
3. **libretro Cores:** Core additions must follow structure in `cores/` and `assets/engine/info/`

> See [CONTRIBUTING.md](CONTRIBUTING.md) and [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md) for details.

---

## 📄 License

This project is licensed under the **GNU General Public License v3.0 (or later)** — see [LICENSE](LICENSE) for details.

> **Why GPL-3.0?** The frontend dynamically loads libretro cores licensed under GPL-2.0/3.0 (LRPS2, Dolphin, PPSSPP, Citra, melonDS, mupen64plus_next, etc.). For compliant combined distribution, the frontend adopts GPL-3.0 (compatible with GPL-2.0 via "or later" clause and MPL-2.0 via upgrade §3.3).

### Third-Party Licenses (detailed)

See **[LICENSES-THIRD-PARTY.md](LICENSES-THIRD-PARTY.md)** for the complete list with versions, upstream repositories, and license texts.

Quick summary:

| Dependency | License | Use |
| :--- | :--- | :--- |
| SDL2 | zlib | Window, audio, input |
| Dear ImGui | MIT | GUI |
| mGBA | MPL-2.0 | GBA/GB/GBC core |
| LRPS2 (pcsx2) | GPL-3.0 | PS2 core |
| melonDS | GPL-3.0 | DS/DSi/3DS core |
| Dolphin | GPL-2.0 | Wii/GC core |
| PPSSPP | GPL-2.0 | PSP core |
| Citra | GPL-2.0 | 3DS core |
| Snes9x | Custom (non-commercial) | SNES core |
| mednafen_* | GPL-2.0 | PCE, NGP, etc. cores |
| miniz | MIT | ZIP compression |
| stb_image / stb_image_write | MIT / Public Domain | Images |
| nlohmann/json | MIT | JSON |
| rcheevos | MIT | RetroAchievements |
| libretro.h / libretro-common | MIT | libretro API |
| picosha2 | MIT | SHA-256 |
| zlib (via miniz) | zlib | Compression |

> **Note on Snes9x:** license prohibits commercial use. This project is non-commercial. If monetized in the future, remove Snes9x core or negotiate license.

---

## 🛡️ Security & DMCA

- **Vulnerabilities**: see [SECURITY.md](SECURITY.md) — use **GitHub Security Advisories** (*Security* tab → *Report a vulnerability*)
- **Copyright / DMCA**: policy in [SECURITY.md](SECURITY.md#dmca--copyright-policy) — follow **GitHub's DMCA process**
- **Anti-circumvention**: this project does not implement copy-protection decryption

---

## 👤 Author

**João Rizzo** — [@joaorizzo0112](https://github.com/joaorizzo0112)

- GitHub: https://github.com/joaorizzo0112/BoxEml
- Issues: https://github.com/joaorizzo0112/BoxEml/issues
- GitHub profile (public email): https://github.com/joaorizzo0112

---

<div align="center">
  <sub>Box Emulator © 2026 João Rizzo. Licensed under GPL-3.0-or-later.</sub>
  <br>
  <sub>See <a href="LICENSES-THIRD-PARTY.md">LICENSES-THIRD-PARTY.md</a> for third-party licenses.</sub>
</div>