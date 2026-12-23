# Changelog

All notable changes to **DegMill** will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [1.0.1] - 2026-12-23

### Added
- Cross-platform startup file opening for `.deg`, `.art`, `.dxf`, and `.svg` via CLI positional argument and macOS `QFileOpenEvent` (`StartupFileHelper.hpp`, `src/main.cpp`, `MainWindow::openFileFromShell`), with macOS `CFBundleDocumentTypes` in `docs/packaging/Info.plist.in` and Linux `shared-mime-info` rules in `docs/packaging/degmill.xml`.
- Guided Windows `x64` Inno Setup installer (`scripts/windows/degmill.iss`) generating `DegMill-<version>-windows-x64-setup.exe` in `.github/workflows/build-release.yml` with per-user or system-wide installation, Start Menu/Desktop shortcuts, and `.deg` file association.
- Universal Linux `.AppImage` packaging script (`scripts/package_appimage.sh`) integrated into `.github/workflows/build-release.yml`, plus `.deg` MIME integration in `.deb` and portable `.tar.gz` bundles.
- Bilingual/trilingual (`EN`, `PT-BR`, `ES`) static **Privacy Policy** (`docs/privacy.html`) and **Terms of Service** (`docs/terms.html`) pages linked from the website footer and staged in the GitHub Pages workflow.

### Changed
- Updated `docs/index.html` and `docs/assets/site.js` to dynamically hydrate version labels and release download links from GitHub's latest release API (falling back safely to `v1.0.0`), and documented `.AppImage` / `-setup.exe` / `.deg` file associations across `README.md`, `docs/packaging/BUILD_PLATFORMS.md`, and `docs/manual/data/{en,pt,es}/mod01.js`.
- Activated voluntary support channels in `docs/assets/site.js` (`Ko-fi`, `Stripe Pix BRL`, and `MetaMask EVM` across Ethereum, BNB Chain, Polygon, Base, Arbitrum, and Optimism) and enabled `ko_fi: degplus` in `.github/FUNDING.yml`.
- Added direct per-OS `v1.0.0` binary download links (`.deb`, `.tar.gz`, Windows `.zip`, macOS `.zip`, and `SHA256SUMS.txt`) at the top and download table of `README.md`, in the OS-detected Hero CTA button, and in the `#downloads` cards of `docs/index.html` (`EN`, `PT-BR`, `ES`).
- Separated **Website** and direct **Downloads (Releases)** links in `README.md` (with platform-specific release links and updated `Voluntary Support` wording).

## [1.0.0] - 2026-12-19

### Added
- Initial public open-source release under **GNU General Public License v3.0 or later (`GPL-3.0-or-later`)**.
- **2D Vector CAD:** Polylines, lines, rectangles, circles, ellipses, arcs, stars, polygons, cubic Bézier curves, TrueType and embedded single-line Hershey text, Node Editing (`N`), Vector Doctor, Clipper2 offsets and booleans, Dog-Bone/T-Bone fillets, Trim, Nesting, Envelope Distortion, DXF/SVG import and export, and built-in Vector Library.
- **2D Bitmaps & 3D Reliefs:** Dual-grid Bitmap-to-Vector Tracer, Halftone patterns, Image-to-Relief heightfield conversion, Shape Editor (`F12`), Extrude, Two-Rail Sweep, Spin/Turn, Weave, Texture Generator, 5 interactive 3D Sculpt brushes, Front/Back double-sided relief stack, STL/OBJ and IGES/STEP (OpenCASCADE) import.
- **2.5D & 3D CAM Engine:** 2D Profile (ramps, lead-in/out, 2D/3D bridges), 2D Pocket (Offset, Adaptive, Raster with island handling), V-Carve (medial axis / corner lift), Peck Drilling, 3D Relief Finishing, Z-Level Roughing, Feature Machining, Roundover, Toolpath Arc Fitting, and persistent SQLite Tool Database.
- **Dexel 3D Simulation & Post-Processors:** Fast and animated 3D solid stock simulation, waste-material removal, Relief-from-Simulation, Toolpath Sanity Checker, and 12 customizable `.degpost` post-processor presets (GRBL, Mach3, LinuxCNC, Syntec, Generic G-Code, and legacy `.con` import).
- **Interoperability & Desktop Experience:** Native `.deg` ZIP/JSON project format with universal Undo/Redo, read-only `.art`/`.rlf` import assistant, tiled 1:1/scaled PDF & sheet printing, bimodal Dark & Light themes, translations in `en_US`, `pt_BR`, and `es_ES`, Linux `.tar.gz`/`.deb`/APT repository packaging, Windows `x64`, and macOS (`Experimental`).
