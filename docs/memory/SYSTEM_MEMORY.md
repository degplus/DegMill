# DegMill System Memory - Core Architecture & Routing Hub

## 1. System Invariants & Global Conventions

- **Coordinate System & Z-Levels:**
  - $Z = 0.0$ always represents the top physical surface of the stock material.
  - Machining / cutting depths are strictly negative ($Z \le 0.0$).
  - Default Safe Z: $+5.0\text{ mm}$ (rapid travel $G0$ clearance plane).
  - Micro Z-lift: $+0.5\text{ mm}$ (smooth stay-down traverse inside connected closed shapes).
  - Rapid motion ($G0$) below $Z_{\text{safe}}$ across unconnected boundaries is strictly prohibited.
  - **Canonical XY Reference (Bounding-Box Center):** For any vector, multi-vector selection, bitmap layer, or 3D relief model, the canonical `(X, Y)` reference point for `(0, 0)` origin alignment and coordinate positioning is strictly its combined bounding-box center (`bbox.center()`), unless an explicit corner anchor mode is chosen.

- **Vector Topology & Contour Orientation:**
  - Outer cutting boundaries must be oriented Counter-Clockwise (CCW).
  - Internal holes, cavities, and islands must be oriented Clockwise (CW).
  - Closed polylines must have duplicates removed at closure ($P_0 \neq P_{N-1}$).

- **Undo / Redo Architecture:**
  - All modifying vector, relief, and toolpath actions must register previous state via `pushUndo`.
  - Relief layers use immutable snapshots in `ProjectDocument::pushReliefUndo`.

- **Numerical Tolerance:**
  - Default spatial tolerance: $\epsilon = 0.01\text{ mm}$.
  - Angular deflection for smooth curve filtering: $\cos\theta > 0.985$.

- **Icon Assets & Resource Hygiene:**
  - Modern vector SVG is mandatory for all UI actions, menus, and toolbars.
  - Active assets are strictly indexed in `resources/resources.qrc`; loose raster PNG copies of existing SVGs are prohibited.
  - Cross-Qt SVG invariant: never mix inline `style="..."` with CSS classes; preserve pure classes for universal Qt 6.4/Qt 6.7+ rendering.

- **Build, Binary & i18n (`tr()`) Invariants:**
  - CMake `project(DegMill VERSION 1.0.1)`, shared static `degmill_core` library, executable target `degmill` with OS-native `OUTPUT_NAME` (`degmill` on Linux, `DegMill` on Windows/macOS), native transparent `"D"` app icons (`resources/branding/degmill.rc`+`.ico`+`degmill.manifest` UTF-8 `activeCodePage` on Win32, `degmill.icns` + `docs/packaging/Info.plist.in` `.deg` document type on macOS, `degmill.png`+`degmill.desktop`+`docs/packaging/degmill.xml` MIME on Linux), `INSTALL_RPATH "$ORIGIN/lib"` / `@executable_path/../Frameworks`, single-pass `find_package(OpenCASCADE CONFIG QUIET)` linking only explicit imported targets (`DEGMILL_OCCT_LIBRARIES`, never monolithic `OpenCASCADE_LIBRARIES`), optional `Qt6::Svg`, dynamic `Qt6` + `OCCT` packaging (`scripts/package_linux.sh` with selective desktop Qt6 plugins, AppImage host-lib exclusions, and RPATH-only `DegMill.sh`; `scripts/package_deb.sh` for `/opt/degmill` `.deb`; `scripts/package_appimage.sh` for `.AppImage`; `scripts/windows/degmill.iss` for Inno Setup `-setup.exe` with `.deg` association; `scripts/build_apt_repo.sh` + `.github/workflows/deploy-pages-apt.yml` for signed GitHub Pages APT; `.github/workflows/build-release.yml` manual per-OS dispatch with `libtbb-dev` on Ubuntu 24.04 for OCCT targets, `install-qt-action` exporting `QT_ROOT_DIR`, `C:\vcpkg` pinned `x64-windows-release` overlay triplet + immediate `actions/cache/save` on Windows; `LICENSE` GNU GPL v3+, `docs/packaging/CNC_SAFETY.txt`, `THIRD_PARTY_LICENSES.txt`, and `docs/packaging/licenses/` verbatim LGPL-3.0/LGPL-2.1/OCCT-Exception texts), and zero external GPL-incompatible linkage; CTest registers `GeometryUnitTest` (`test_geometry` unbuffers `stdout`/`stderr`, and Windows CI invokes `test_geometry.exe -o -,txt -v1`) and `E2E_All_Tiers`. MSVC/AppleClang builds enforce `/utf-8`, `/bigobj`, `NOMINMAX`, `_USE_MATH_DEFINES`, `detail::constexprAbs` (C++20 `constexpr` without `std::abs`), unconditional `{ }` block scopes around `#pragma omp parallel` for non-OpenMP fallbacks, and OpenMP 2.0 compatibility (signed loop indices `std::ptrdiff_t`/`int`, `collapse(2)` guarded for `!defined(_MSC_VER)`, and thread-local `#pragma omp critical` instead of `reduction(min/max)`). Startup shell/Finder launch supports positional file paths via `StartupFileHelper.hpp` + `QFileOpenEvent` while suppressing conflicting auto-recovery prompts.
  - `BrandInfo.hpp` (`kVersion="1.0.1"`, `kAuthorName="DegPlus"`, `kOrgName=""`, `kWebsiteUrl`, `kSupportUrl`, `kManualBaseUrl`, `kIssuesUrl`, `kRepositoryUrl`) and `SupportLinks.hpp` (`manualUrlForLanguage`, `systemInfoText`, `bugReportUrl` targeting `bug_report.yml` with `title=[Bug] ` and `environment=...`) centralize official URLs without background telemetry.
  - Legal & Testing Invariants: root `LICENSE` (`GNU GPL v3+`) is embedded into Qt resources at `:/legal/LICENSE` (used offline by `AboutDialog`'s `GNU GPL v3` tab) and `--version` in `src/main.cpp` emits the canonical FSF GPLv3+ notice; all authored `src/`, `CMakeLists.txt`, `scripts/`, `tests/`, and `.github/vcpkg-triplets/x64-windows-release.cmake` files carry `SPDX-License-Identifier: GPL-3.0-or-later` + `Copyright (C) 2026 DegPlus` (preserving `src/io/BlowfishTables.hpp` as `LicenseRef-Public-Domain`); `TRADEMARKS.md` includes nominative third-party trademarks (including `Mach4`), `CONTRIBUTING.md` enforces AI-assisted PR verification, release integrity relies strictly on `SHA256SUMS.txt` (no `VirusTotal`), `.github/CODEOWNERS` protects frozen legacy parsers/legal files, `docs/manual/data/{en,pt,es}/mod01.js` document `.deb`/APT, `.AppImage`, Windows `-setup.exe`/`.zip`, and macOS Experimental, CI/docs avoid deprecated external-dependency tags and non-public-staging wording, `src/logo/logo-concept.md` + `resources/icons/**/*.svg` comments are strictly EN-US, `docs/assets/screenshots/*` have XMP/EXIF/`tEXt`/`iTXt` stripped, and public tests (`tests/unit/test_geometry.cpp`, `tests/e2e/`) use clean synthetic + native `.deg`/CAM/Dexel/`postp/*.degpost` inputs (verified via `scripts/export_public_repo.sh`).
  - Wrap all user-facing UI strings in `tr(...)` / `MainWindow::tr(...)` / `QT_TRANSLATE_NOOP(...)` (`en_US`, `pt_BR`, `es_ES` `.ts`/`.qm` via `degmill_translations` / `degmill_update_ts` embedded under `:/translations/degmill_<lang>.qm`); never translate `QSettings` keys, shortcut IDs, `objectName`, disk category folders (`User Library` / `User 3D Library`), QSS, QRC paths, or G-Code/file extensions.
  - Numeric formatting safety: `std::setlocale(LC_NUMERIC, "C")` in `main.cpp` and `.imbue(std::locale::classic())` in `CadFileIO` (`exportDXF`, `exportSvgPath`, `exportSVG`), `ToolpathMetrics`, `HeightfieldMatrix`, and `StlFileIO` enforce dot decimal `.` regardless of active UI language.

---

## 2. Technical Memory Routing Table

When working on a specific subsystem, the agent MUST read the corresponding specialized memory module:

| Subsystem Area | Memory Module File | Focus & Topics |
| :--- | :--- | :--- |
| **CAM & Toolpaths** | `docs/memory/cam_engine.md` | V-Carve, 2D Pocket, Profiling, Drilling, Stay-Down, Clipper2, Voronoi, G-Code |
| **3D Relief & Simulation** | `docs/memory/relief_simulation.md` | Dexel 3D Simulation Engine, 3D Mesh, OpenMP, Horn/Sobel, Waste Removal |
| **2D Geometry & Nodes** | `docs/memory/geometry_vectors.md` | Polyline, Bézier cubic curves, Arc bulge, Vector Doctor, DXF/ART import |
| **UI & 3D Viewport** | `docs/memory/ui_viewport.md` | Viewport2D, Viewport3D, OpenGL Shaders, Royal Blue G0, Docks, Mouse events |

---

## 3. Memory Lifecycle Rules

1. **Add:** When a new invariant, toolpath strategy, or Legacy `.art` interoperability rule is validated.
2. **Modify:** When an algorithmic threshold, tolerance, or data structure is refined.
3. **Delete:** When legacy/experimental code is permanently removed (keep each module under 100 lines).

---

## 4. Architectural Deep-Dive Reference (`docs/architecture/`)

For complete system design, class relationships, and subsystem internals:
- `01_cad_geometry.md`: 2D CAD, Bézier splines, Clipper2 offsets & booleans, DXF/SVG.
- `02_cam_strategies.md`: CAM engine, Profile (ramps/tabs), Pocket, V-Carve, Drill, 3D Relief.
- `03_postprocessors_filtering.md`: ToolpathArcFitter, Legacy .art / Reference `.con` parser, 5-line canonical headers, ATC.
- `04_simulation_dexel.md`: 3D voxel heightmap stock, 10° arc interpolation, tool subtraction.
- `05_ui_viewports.md`: Viewport2D, Viewport3D (OpenGL 3.3+), ArcBall camera, toolpath rendering.
- `06_document_io.md`: `.deg` ZIP/JSON structure, Legacy .art / Reference `.art` binary ingestion, Universal Undo.
- `07_testing_golden_masters.md`: Two-tier testing, Golden Master snapshots, ToolpathSanityChecker.
- `08_icon_design_system.md`: Technical CAD vector icon system, Dark Studio palette, and control subcontrols.

