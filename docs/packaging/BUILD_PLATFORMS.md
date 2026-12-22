# DegMill Cross-Platform Build & Packaging Guide

DegMill builds as a native C++20 / Qt 6 application with dynamic LGPL library packaging (`Qt6` + `OpenCASCADE`) and **zero external GPL-incompatible dependencies** (`livarot`, `potrace`, `lib2geom`, and `libgsl` are completely absent).

## 1. Linux (Ubuntu / Debian)
### Dependencies
```bash
sudo apt-get install build-essential cmake ninja-build \
  qt6-base-dev qt6-svg-dev qt6-l10n-tools \
  libocct-foundation-dev libocct-modeling-data-dev \
  libocct-modeling-algorithms-dev libocct-data-exchange-dev \
  libtbb-dev libfreetype-dev libsqlite3-dev libboost-dev libomp-dev patchelf
```
### Build & Portable Bundle / `.deb` / `.AppImage`
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target degmill test_geometry -j$(nproc)
ctest --test-dir build --output-on-failure
./scripts/package_linux.sh
./scripts/package_deb.sh
ALLOW_DOWNLOAD_APPIMAGETOOL=1 ./scripts/package_appimage.sh
```
The self-contained bundle is produced under `dist/DegMill-1.0.0-linux-x86_64/` (`degmill`, `DegMill.sh`, `lib/`, `plugins/`, `qt.conf`, `postp/`, `LICENSE`, `CNC_SAFETY.txt`, `THIRD_PARTY_LICENSES.txt`, `licenses/`) and verified for zero `libgsl`/`2geom`/`potrace`/`livarot` linkage. `./scripts/package_deb.sh` produces `dist/degmill_1.0.0_amd64.deb` installing into `/opt/degmill` with `/usr/bin/degmill`, `.deg` MIME association, and desktop menu integration. `./scripts/package_appimage.sh` wraps the bundle into `dist/DegMill-1.0.0-linux-x86_64.AppImage`.

## 2. Windows (MSVC + vcpkg + `windeployqt6`)
### Dependencies (vcpkg manifest / classic)
```powershell
vcpkg install qtbase:x64-windows qtsvg:x64-windows qttools:x64-windows `
  opencascade:x64-windows freetype:x64-windows sqlite3:x64-windows boost-polygon:x64-windows
```
### Build & Package
```powershell
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT\scripts\buildsystems\vcpkg.cmake"
cmake --build build --target degmill test_geometry
cmake --install build --prefix dist\DegMill-windows-x64
windeployqt6 --release --no-translations dist\DegMill-windows-x64\DegMill.exe
```
`LICENSE`, `CNC_SAFETY.txt`, `THIRD_PARTY_LICENSES.txt`, `licenses\`, `postp\*.degpost`, and vcpkg runtime DLLs (`TK*.dll`, `freetype.dll`, `sqlite3.dll`) sit cleanly beside `DegMill.exe`. To build the guided Inno Setup installer (`DegMill-<version>-windows-x64-setup.exe` with `.deg` file association and Start Menu/Desktop shortcuts):
```powershell
iscc /DMyAppVersion=1.0.0 /DStageDir="$PWD\dist\DegMill-windows-x64" /DRepoRoot="$PWD" /DOutputDir="$PWD\dist" scripts\windows\degmill.iss
```

## 3. macOS (Apple Clang + Homebrew + `macdeployqt`)
### Dependencies
```bash
brew install cmake ninja qt@6 opencascade freetype sqlite boost libomp
```
### Build & Package
```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$(brew --prefix qt@6);$(brew --prefix opencascade)"
cmake --build build --target degmill test_geometry
cmake --install build --prefix dist/DegMill-macos
macdeployqt dist/DegMill-macos/DegMill.app -always-overwrite
```
Notes:
- `OpenMP` is optional in `CMakeLists.txt` (`if(OpenMP_CXX_FOUND)`), so macOS builds work both with `libomp` and in single-thread fallback.
- `Viewport3D` uses universal GLSL `#version 120`, compatible with macOS OpenGL 2.1 Compatibility Profile without requiring Core Profile rewrites.

## 4. Automated Cloud Builds (GitHub Actions)
The release build workflow is `.github/workflows/build-release.yml` (mirrored in `docs/packaging/build-release.yml.example`). It uses **manual on-demand triggers (`workflow_dispatch`)** with per-OS checkboxes so maintainers can build only the target platforms needed for each release, producing artifacts for Linux (`.tar.gz`, `.deb`, `.AppImage`), Windows (`.zip` + Inno Setup `-setup.exe`), and macOS (`.zip`).

## 5. GitHub Pages APT Repository Setup (One-Time GPG Key)
`.github/workflows/deploy-pages-apt.yml` deploys the website (`docs/`), user manual (`docs/manual/`), and signed APT repository (`/apt/`) under `https://degplus.github.io/DegMill/` whenever a GitHub Release is published or triggered manually (`workflow_dispatch`), without committing `.deb` binaries into Git.

One-time setup on the public repository (`degplus/DegMill`):
1. Enable **Settings → Pages → Build and deployment → Source: GitHub Actions**.
2. Generate a dedicated GPG signing key locally (keep the private key secret; never commit it):
   ```bash
   gpg --full-generate-key
   # Choose RSA and RSA (4096 bits), name: "DegPlus APT Archive", email: your noreply/release email
   gpg --list-secret-keys --keyid-format LONG
   gpg --armor --export-secret-keys <KEY_ID>
   ```
3. Add Repository Secrets in **Settings → Secrets and variables → Actions**:
   - `APT_GPG_PRIVATE_KEY`: armored private key output from step 2.
   - `APT_GPG_PASSPHRASE`: key passphrase (leave unset if the dedicated signing key has no passphrase).
4. Attach `degmill_<version>_amd64.deb` to the GitHub Release and publish (or run `Deploy Website & APT Repository` manually). Users can then install and auto-update via `sudo apt update && sudo apt upgrade`.
