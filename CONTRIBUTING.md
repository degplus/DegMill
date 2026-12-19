# Contributing to DegMill

Thank you for your interest in contributing to **DegMill**!

## License for Contributions

DegMill is free and open-source software distributed under the **GNU General Public License v3.0 or later (`GPL-3.0-or-later`)**.

By submitting a pull request, patch, or code contribution to this repository, you agree that your contribution will be licensed under **`GPL-3.0-or-later`** and may be redistributed under those terms.

## Maintainer Governance

Pull requests are reviewed for architectural fit, CNC safety, numerical precision, and cross-platform maintainability. The project maintainer reserves full discretion to accept, request revisions to, or decline any pull request. If your changes have a different scope or direction, you are always welcome to maintain your own fork under the terms of the GNU GPL v3+.

## Development Guidelines

1. **Language & UI:**
   - All source code, identifiers, comments, commit messages, and UI source strings (`tr(...)`) must be written in **English (`en-US`)**.
   - Keep `resources/translations/` (`en_US`, `pt_BR`, `es_ES`) updated when modifying user-facing strings.
2. **Safety & Offline Invariants:**
   - DegMill is **100% offline with zero telemetry**. Do not add background network requests, analytics, update-check pings, or hidden data collection.
   - Respect CNC safety invariants: $Z = 0$ is top of stock, cutting depths are $Z \le 0$, rapid moves ($G0$) below Safe $Z$ across unconnected shapes are strictly prohibited, and all generated toolpaths must pass `ToolpathSanityChecker`.
3. **Cross-Platform & UI Consistency:**
   - Keep C++20 builds compatible with GCC/Clang (Linux/macOS) and MSVC + OpenMP 2.0 (Windows).
   - Ensure all UI changes work cleanly in both **Dark Mode** and **Light Mode** (including `:disabled` states).
   - Use `std::locale::classic()` / `"C"` numeric formatting for all G-code, DXF, SVG, and STL output.
4. **Undo/Redo:**
   - Every user action that modifies vectors, relief layers, bitmaps, or toolpaths must register undo state.
5. **AI-Assisted Contributions:**
   - AI-assisted pull requests are welcome provided you personally reviewed, compiled, and tested all changes locally and understand the submitted code. Unreviewed or untested AI-generated PRs will be declined.

## Building & Running Tests Locally

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target degmill test_geometry -j$(nproc)
QT_QPA_PLATFORM=offscreen ctest --test-dir build -R GeometryUnitTest --output-on-failure
```

## Before Opening a Pull Request

- Keep changes focused and modular.
- Add or update unit tests in `tests/unit/test_geometry.cpp` (especially regression tests for bug fixes).
- Verify that `degmill` and `test_geometry` compile cleanly and `GeometryUnitTest` passes 100%.
- Never include proprietary third-party files, commercial CAD samples, or private credentials/paths in commits.
