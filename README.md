<div align="center">
  <img src="docs/assets/img/degmill_symbol_transp.png" alt="DegMill Logo" width="110" />
  <h1>DegMill</h1>
  <p><strong>Free &amp; Open-Source Artistic 2.5D / 3D CAD/CAM Software for CNC Woodworking, Carving &amp; Relief</strong></p>

  <p>
    <a href="https://github.com/degplus/DegMill/releases"><img src="https://img.shields.io/badge/version-v1.0.1-D97724?style=flat-square" alt="Version v1.0.1" /></a>
    <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0--or--later-2563EB?style=flat-square" alt="License GPL-3.0-or-later" /></a>
    <img src="https://img.shields.io/badge/platform-Linux%20%7C%20Windows%20%7C%20macOS-3F3F46?style=flat-square" alt="Platforms" />
    <img src="https://img.shields.io/badge/C%2B%2B20%20%2F%20Qt%206-Native%20Desktop-16A34A?style=flat-square" alt="Native C++20 and Qt 6" />
  </p>

  <p>
    <a href="https://degplus.github.io/DegMill/">Website</a> •
    <a href="#downloads--verification">All Downloads</a> •
    <a href="https://degplus.github.io/DegMill/manual/?lang=en">User Manual (EN)</a> •
    <a href="https://degplus.github.io/DegMill/manual/?lang=pt">Manual (PT-BR)</a> •
    <a href="https://degplus.github.io/DegMill/manual/?lang=es">Manual (ES)</a> •
    <a href="https://degplus.github.io/DegMill/support.html">Voluntary Support</a>
  </p>

  <p>
    <strong>Direct Download (v1.0.1):</strong>
    <a href="https://github.com/degplus/DegMill/releases/download/v1.0.1/degmill_1.0.1_amd64.deb">Linux (.deb)</a> •
    <a href="https://github.com/degplus/DegMill/releases/download/v1.0.1/DegMill-1.0.1-linux-x86_64.AppImage">Linux (.AppImage)</a> •
    <a href="https://github.com/degplus/DegMill/releases/download/v1.0.1/DegMill-1.0.1-windows-x64-setup.exe">Windows (.exe)</a> •
    <a href="https://github.com/degplus/DegMill/releases/download/v1.0.1/DegMill-1.0.1-macos.zip">macOS (arm64 .zip, Experimental)</a>
  </p>
</div>

---

## Overview

**DegMill** is a native C++20 / Qt 6 desktop CAD/CAM application built for CNC makers, woodworkers, luthiers, and signmakers. It combines **2D vector drafting**, **3D heightfield relief modeling & sculpting**, **2.5D/3D CAM toolpath generation**, and **real-time solid material simulation** in a fast local-first desktop package with **Dark & Light Mode** and translations in **English**, **Português (BR)**, and **Español**.

- **Free & Open Source (`GNU GPL v3+`):** No subscriptions, no feature paywalls, no online activation, and no expiration.
- **Local-First Desktop Workflow:** Works completely offline; external browser links (Website, Manual, Issue Tracker) open only when clicked.
- **AI-Assisted Engineering:** Developed with AI-assisted workflows under human architecture, automated unit/E2E test suites, and hands-on CNC verification.

---

## Key Capabilities

| Area | Features |
| :--- | :--- |
| **2D Vector CAD** | Polylines, lines, rectangles, circles, ellipses, arcs, stars, polygons, cubic Bézier curves, text (TrueType + embedded single-line Hershey fonts), interactive Node Editing (`N`), Vector Doctor, Fillet, Trim, Slice, Offset (Clipper2), Boolean Weld/Subtract/Intersect, Envelope Distortion, Array/Curve Copy, Nesting, DXF/SVG import & export, built-in ornamental Vector Library. |
| **Bitmap & Relief 3D** | Native dual-grid Bitmap-to-Vector Tracer, Halftone patterns, Image-to-Relief heightfield conversion, Shape Editor (`F12`), Extrude, Two-Rail Sweep, Spin/Turn, Weave, Texture Generator, interactive 3D Sculpting brushes (Smooth, Deposit, Carve, Smudge, Erase), Front/Back double-sided relief stack, STL/OBJ and IGES/STEP (OpenCASCADE) import. |
| **CAM Toolpaths** | 2D Profile (ramps, lead-in/out, 2D/3D bridges/tabs, allowance), 2D Pocket (Offset, Adaptive Offset, Raster with island handling), V-Carve (medial axis / corner lift + clearance), Drilling, 3D Relief Finishing, Z-Level Roughing, Feature Machining, Roundover, Toolpath Arc Fitting, and persistent SQLite Tool Database. |
| **Simulation & Post** | High-speed Dexel 3D solid stock simulation with live cutter preview, playback scrubbing, waste-material removal, Relief-from-Simulation, Toolpath Sanity Checker, and customizable `.degpost` post-processors (Mach3, LinuxCNC, GRBL, Generic G-Code, and legacy `.con` support). |
| **Interop & Project** | Native `.deg` ZIP/JSON project container with universal Undo/Redo, legacy `.art`/`.rlf` import, and tiled 1:1/scaled PDF & sheet printing. |

---

## Screenshots (Dark Studio, Light Mode &amp; 3D Dexel Simulation)

<table>
  <tr>
    <td width="50%" align="center">
      <strong>Dark Studio Mode (2D + 3D V-Carve Preview)</strong><br />
      <img src="docs/assets/screenshots/degmill-dark-workspace.png" alt="DegMill Dark Mode Workspace" />
    </td>
    <td width="50%" align="center">
      <strong>Light Mode (2D Vector + 3D Toolpath Preview)</strong><br />
      <img src="docs/assets/screenshots/degmill-light-workspace.png" alt="DegMill Light Mode Workspace" />
    </td>
  </tr>
  <tr>
    <td colspan="2" align="center">
      <strong>3D Dexel Solid Simulation (Animated Stock Removal)</strong><br />
      <img src="docs/assets/screenshots/degmill-3d-simulation.png" alt="DegMill 3D Dexel Solid Simulation" width="78%" />
    </td>
  </tr>
</table>

---

## Downloads & Verification

Choose your operating system below to download **`DegMill v1.0.1`** directly (see the [DegMill Website](https://degplus.github.io/DegMill/) for feature overview and the [Online User Manual](https://degplus.github.io/DegMill/manual/?lang=en)):

| Operating System | Package / Format | Direct Download (`v1.0.1`) | Notes |
| :--- | :--- | :--- | :--- |
| **Linux (`x86_64`)** | `.deb` (Ubuntu / Debian / LinuxCNC) | [degmill_1.0.1_amd64.deb](https://github.com/degplus/DegMill/releases/download/v1.0.1/degmill_1.0.1_amd64.deb) | Recommended for Debian/Ubuntu/LinuxCNC (or use the APT repo below for auto-updates) |
| **Linux (`x86_64`)** | Universal `.AppImage` | [DegMill-1.0.1-linux-x86_64.AppImage](https://github.com/degplus/DegMill/releases/download/v1.0.1/DegMill-1.0.1-linux-x86_64.AppImage) | Single-file executable for Fedora, Arch, openSUSE, and other distros |
| **Linux (`x86_64`)** | Portable `.tar.gz` | [DegMill-1.0.1-linux-x86_64.tar.gz](https://github.com/degplus/DegMill/releases/download/v1.0.1/DegMill-1.0.1-linux-x86_64.tar.gz) | Self-contained archive, extract and run |
| **Windows (`x64`)** | Guided Installer (`.exe`) | [DegMill-1.0.1-windows-x64-setup.exe](https://github.com/degplus/DegMill/releases/download/v1.0.1/DegMill-1.0.1-windows-x64-setup.exe) | Recommended for Windows 10/11 (shortcuts + `.deg` file association) |
| **Windows (`x64`)** | Portable `.zip` | [DegMill-1.0.1-windows-x64.zip](https://github.com/degplus/DegMill/releases/download/v1.0.1/DegMill-1.0.1-windows-x64.zip) | Includes Qt 6, OpenCASCADE, MSVC & OpenMP runtimes |
| **macOS (`Apple Silicon`)** | Unsigned `.app` (`.zip`) — *Experimental* | [DegMill-1.0.1-macos.zip](https://github.com/degplus/DegMill/releases/download/v1.0.1/DegMill-1.0.1-macos.zip) | Built & unit-tested in CI; community-tested |

- **Integrity Checksums:** [SHA256SUMS.txt](https://github.com/degplus/DegMill/releases/download/v1.0.1/SHA256SUMS.txt) • **Release Notes & All Assets:** [GitHub Releases (`latest`)](https://github.com/degplus/DegMill/releases/latest)

> **macOS (`Apple Silicon` — Experimental / Community-Tested):** Built and verified against automated CI unit tests (`GeometryUnitTest`), but not yet manually tested on physical Mac hardware. Community test reports and feedback on [GitHub Discussions](https://github.com/degplus/DegMill/discussions) or [Issues](https://github.com/degplus/DegMill/issues) are very welcome.

### Ubuntu / Debian / LinuxCNC APT Repository (Auto-Updates)

Install and receive automatic updates via `sudo apt update && sudo apt upgrade` from the signed GitHub Pages APT repository:

```bash
curl -fsSL https://degplus.github.io/DegMill/apt/degmill-archive-keyring.gpg | sudo tee /usr/share/keyrings/degmill-archive-keyring.gpg >/dev/null
echo "deb [arch=amd64 signed-by=/usr/share/keyrings/degmill-archive-keyring.gpg] https://degplus.github.io/DegMill/apt stable main" | sudo tee /etc/apt/sources.list.d/degmill.list >/dev/null
sudo apt update && sudo apt install degmill
```

### First-Run Notes (Windows SmartScreen & macOS Gatekeeper)

DegMill is an independent open-source release without paid commercial code-signing certificates:

- **Windows (`SmartScreen`):** On early downloads, Microsoft Defender SmartScreen may display *"Windows protected your PC"*. Verify the installer or archive hash against `SHA256SUMS.txt` (`Get-FileHash DegMill-1.0.1-windows-x64-setup.exe -Algorithm SHA256`) and click **More info** → **Run anyway**.
- **macOS (`Gatekeeper`):** On first launch of an unsigned `.app` bundle, use **Right-Click → Open**, or clear the quarantine attribute in Terminal (`xattr -dr com.apple.quarantine DegMill.app`).

---

## CNC Safety & Disclaimer

> **IMPORTANT SAFETY NOTICE:**  
> DegMill is provided **"AS IS"**, without warranty of any kind, in accordance with Sections 15 and 16 of the GNU General Public License v3.  
> CNC machining involves high-speed rotating cutters and moving machinery. **You are solely responsible for verifying all generated toolpaths, feeds, spindle speeds, Safe Z clearances, workholding, and G-code programs before running them on physical CNC equipment.** Always simulate and perform an air-cut dry run before cutting material. See [CNC_SAFETY.txt](docs/packaging/CNC_SAFETY.txt).

---

## Building from Source

Full build instructions for **Linux**, **Windows (MSVC + vcpkg + Qt 6)**, and **macOS (Homebrew + Qt 6)** are documented in [docs/packaging/BUILD_PLATFORMS.md](docs/packaging/BUILD_PLATFORMS.md).

Quick build on Ubuntu / Debian Linux:

```bash
sudo apt-get install build-essential cmake ninja-build patchelf \
  qt6-base-dev qt6-svg-dev qt6-l10n-tools \
  libocct-foundation-dev libocct-modeling-data-dev \
  libocct-modeling-algorithms-dev libocct-data-exchange-dev \
  libfreetype-dev libsqlite3-dev libboost-dev libomp-dev

cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target degmill test_geometry -j$(nproc)
QT_QPA_PLATFORM=offscreen ctest --test-dir build -R GeometryUnitTest --output-on-failure
```

---

## Voluntary Support

DegMill has **no paywalls, no nagware, and no paid tiers**. If DegMill helps your CNC work or hobby projects and you want to support ongoing maintenance, voluntary tips and contributions are welcome via [degplus.github.io/DegMill/support.html](https://degplus.github.io/DegMill/support.html).

---

## License, Trademarks & Attributions

- **License:** [GNU General Public License v3.0 or later (`GPL-3.0-or-later`)](LICENSE)
- **Trademark & Fork Policy:** [TRADEMARKS.md](TRADEMARKS.md)
- **CNC Safety Notice:** [docs/packaging/CNC_SAFETY.txt](docs/packaging/CNC_SAFETY.txt)
- **Third-Party Components:** [docs/packaging/THIRD_PARTY_LICENSES.txt](docs/packaging/THIRD_PARTY_LICENSES.txt) (Qt 6 LGPL-3.0, OpenCASCADE Technology LGPL-2.1, FreeType FTL, Clipper2 BSL-1.0, Boost.Polygon BSL-1.0, miniz MIT, nlohmann/json MIT, SQLite3 Public Domain, zlib, Hershey Vector Fonts)
- **Contributing & Security:** [CONTRIBUTING.md](CONTRIBUTING.md) • [SECURITY.md](SECURITY.md)
