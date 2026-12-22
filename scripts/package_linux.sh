#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$ROOT_DIR/build}"
DIST_ROOT="${DIST_ROOT:-$ROOT_DIR/dist}"
BUNDLE_NAME="${BUNDLE_NAME:-DegMill-1.0.0-linux-x86_64}"
STAGE_DIR="$DIST_ROOT/$BUNDLE_NAME"

echo "==> Packaging DegMill Linux portable bundle into: $STAGE_DIR"
rm -rf "$STAGE_DIR"
mkdir -p "$STAGE_DIR/lib" "$STAGE_DIR/plugins"

cmake --build "$BUILD_DIR" --target degmill -j"$(nproc)"
cmake --install "$BUILD_DIR" --prefix "$STAGE_DIR"

BIN_PATH="$STAGE_DIR/degmill"
if [[ ! -x "$BIN_PATH" ]]; then
    echo "ERROR: Expected installed binary at $BIN_PATH" >&2
    exit 1
fi

# Collect only desktop Qt6 plugins actually needed by DegMill (avoid pulling GTK3/eglfs/linuxfb)
QT_PLUGINS_DIR=""
for cand in \
    "$(command -v qtpaths6 >/dev/null 2>&1 && qtpaths6 --query QT_INSTALL_PLUGINS || true)" \
    "$([[ -x /usr/lib/qt6/bin/qtpaths ]] && /usr/lib/qt6/bin/qtpaths --query QT_INSTALL_PLUGINS || true)" \
    "/usr/lib/x86_64-linux-gnu/qt6/plugins" \
    "/usr/lib/aarch64-linux-gnu/qt6/plugins" \
    "/usr/lib64/qt6/plugins"; do
    if [[ -n "$cand" && -d "$cand" ]]; then
        QT_PLUGINS_DIR="$cand"
        break
    fi
done

if [[ -z "$QT_PLUGINS_DIR" ]]; then
    echo "ERROR: Could not locate Qt6 plugins directory." >&2
    exit 1
fi

copy_qt_plugin() {
    local sub="$1"
    local pattern="$2"
    if [[ -d "$QT_PLUGINS_DIR/$sub" ]]; then
        mkdir -p "$STAGE_DIR/plugins/$sub"
        find "$QT_PLUGINS_DIR/$sub" -maxdepth 1 -type f -name "$pattern" -exec cp -a {} "$STAGE_DIR/plugins/$sub/" \;
    fi
}

copy_qt_plugin "platforms" "libqxcb.so"
copy_qt_plugin "platforms" "libqwayland*.so"
copy_qt_plugin "platforms" "libqoffscreen.so"
copy_qt_plugin "xcbglintegrations" "*.so"
copy_qt_plugin "iconengines" "libqsvgicon.so"
copy_qt_plugin "imageformats" "libqsvg.so"
copy_qt_plugin "imageformats" "libqjpeg.so"
copy_qt_plugin "imageformats" "libqwebp.so"
copy_qt_plugin "imageformats" "libqtiff.so"
copy_qt_plugin "imageformats" "libqico.so"
copy_qt_plugin "imageformats" "libqgif.so"

# Helper: copy non-base-OS shared library dependencies for a binary/plugin
copy_deps() {
    local target="$1"
    ldd "$target" | awk '/=> \// { print $3 }' | while read -r dep; do
        local base
        base="$(basename "$dep")"
        # Keep core glibc/kernel/GPU/system bus & desktop base libs provided by host OS (AppImage exclude convention)
        case "$base" in
            libc.so*|libm.so*|libdl.so*|libpthread.so*|librt.so*|libresolv.so*|libutil.so*|\
            ld-linux*.so*|libstdc++.so*|libgcc_s.so*|libGL*.so*|libEGL*.so*|libOpenGL*.so*|\
            libdrm*.so*|libwayland-client.so*|libwayland-egl.so*|libwayland-cursor.so*|\
            libX11*.so*|libXext*.so*|libXrender*.so*|libXi*.so*|libXrandr*.so*|libXfixes*.so*|\
            libXcursor*.so*|libXinerama*.so*|libxcb*.so*|libXau*.so*|libXdmcp*.so*|\
            libXcomposite.so*|libXdamage.so*|libICE.so*|libSM.so*|\
            libvulkan*.so*|libgbm*.so*|libfontconfig.so*|libexpat.so*|libz.so*|\
            libdbus-1.so*|libglib-2.0.so*|libgobject-2.0.so*|libgmodule-2.0.so*|libgio-2.0.so*|\
            libsystemd.so*|libudev.so*|libselinux.so*|libmount.so*|libblkid.so*|libuuid.so*|\
            libcap.so*|libxkbcommon*.so*|libgcrypt.so*|libgpg-error.so*|libffi.so*)
                continue
                ;;
        esac
        if [[ ! -e "$STAGE_DIR/lib/$base" ]]; then
            cp -L "$dep" "$STAGE_DIR/lib/$base"
        fi
    done
}

copy_deps "$BIN_PATH"
while IFS= read -r -d '' plug; do
    copy_deps "$plug"
done < <(find "$STAGE_DIR/plugins" -name '*.so' -print0)

# Ensure bundled libs and plugins resolve $ORIGIN/lib cleanly
PATCHELF_APPLIED=0
if command -v patchelf >/dev/null 2>&1; then
    patchelf --set-rpath '$ORIGIN/lib' "$BIN_PATH"
    while IFS= read -r -d '' plug; do
        patchelf --set-rpath '$ORIGIN/../../lib' "$plug" || true
    done < <(find "$STAGE_DIR/plugins" -name '*.so' -print0)
    while IFS= read -r -d '' libf; do
        patchelf --set-rpath '$ORIGIN' "$libf" || true
    done < <(find "$STAGE_DIR/lib" -name '*.so*' -type f -print0)
    PATCHELF_APPLIED=1
fi

cat > "$STAGE_DIR/qt.conf" <<'EOF'
[Paths]
Plugins = plugins
Libraries = lib
EOF

if [[ "$PATCHELF_APPLIED" -eq 1 ]]; then
cat > "$STAGE_DIR/DegMill.sh" <<'EOF'
#!/usr/bin/env bash
SCRIPT_PATH="$(readlink -f "${BASH_SOURCE[0]}")"
HERE="$(cd "$(dirname "$SCRIPT_PATH")" && pwd)"
export QT_PLUGIN_PATH="$HERE/plugins"
exec "$HERE/degmill" "$@"
EOF
else
cat > "$STAGE_DIR/DegMill.sh" <<'EOF'
#!/usr/bin/env bash
SCRIPT_PATH="$(readlink -f "${BASH_SOURCE[0]}")"
HERE="$(cd "$(dirname "$SCRIPT_PATH")" && pwd)"
export LD_LIBRARY_PATH="$HERE/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QT_PLUGIN_PATH="$HERE/plugins"
exec "$HERE/degmill" "$@"
EOF
fi
chmod +x "$STAGE_DIR/DegMill.sh"

# Desktop launcher icon & optional user-local menu integration
if [[ -f "$ROOT_DIR/resources/branding/degmill.png" ]]; then
    cp -f "$ROOT_DIR/resources/branding/degmill.png" "$STAGE_DIR/degmill.png"
fi
if [[ -f "$ROOT_DIR/docs/packaging/degmill.xml" ]]; then
    cp -f "$ROOT_DIR/docs/packaging/degmill.xml" "$STAGE_DIR/degmill.xml"
fi

cat > "$STAGE_DIR/degmill.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=DegMill
GenericName=Artistic 2.5D/3D CAD/CAM
Comment=Artistic 2.5D/3D CAD/CAM software for CNC woodworking and carving
Exec=degmill %F
Icon=degmill
Terminal=false
Categories=Graphics;Engineering;3DGraphics;
MimeType=application/x-degmill;
StartupWMClass=degmill
EOF

cat > "$STAGE_DIR/install-desktop.sh" <<'EOF'
#!/usr/bin/env bash
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
APP_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
ICON_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/icons/hicolor/256x256/apps"
MIME_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/mime"
mkdir -p "$APP_DIR" "$ICON_DIR" "$MIME_DIR/packages"
if [[ -f "$HERE/degmill.png" ]]; then
    cp -f "$HERE/degmill.png" "$ICON_DIR/degmill.png"
fi
if [[ -f "$HERE/degmill.xml" ]]; then
    cp -f "$HERE/degmill.xml" "$MIME_DIR/packages/degmill.xml"
    command -v update-mime-database >/dev/null 2>&1 && update-mime-database "$MIME_DIR" || true
fi
cat > "$APP_DIR/degmill.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=DegMill
GenericName=Artistic 2.5D/3D CAD/CAM
Comment=Artistic 2.5D/3D CAD/CAM software for CNC woodworking and carving
Exec="$HERE/DegMill.sh" %F
Path=$HERE
Icon=$ICON_DIR/degmill.png
Terminal=false
Categories=Graphics;Engineering;3DGraphics;
MimeType=application/x-degmill;
StartupWMClass=degmill
DESKTOP
chmod +x "$APP_DIR/degmill.desktop"
command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database "$APP_DIR" || true
echo "DegMill desktop shortcut installed to: $APP_DIR/degmill.desktop"
EOF
chmod +x "$STAGE_DIR/install-desktop.sh"

# Strict Prohibited Dependency & License Audit
echo "==> Running prohibited dependency & license audit..."
if ldd "$BIN_PATH" | grep -iE 'libgsl|2geom|potrace|livarot'; then
    echo "ERROR: Prohibited external dependency found in binary linkage!" >&2
    exit 1
fi
if find "$STAGE_DIR/lib" -maxdepth 1 -type f | grep -iE 'libgsl|2geom|potrace|livarot|libgtk-3|libcurl|libsystemd'; then
    echo "ERROR: Prohibited or unwanted system library copied into bundle lib/!" >&2
    exit 1
fi
for req_lic in \
    "$STAGE_DIR/LICENSE" \
    "$STAGE_DIR/CNC_SAFETY.txt" \
    "$STAGE_DIR/THIRD_PARTY_LICENSES.txt" \
    "$STAGE_DIR/licenses/LGPL-3.0.txt" \
    "$STAGE_DIR/licenses/LGPL-2.1.txt" \
    "$STAGE_DIR/licenses/OCCT_LGPL_EXCEPTION.txt"; do
    if [[ ! -f "$req_lic" ]]; then
        echo "ERROR: Missing required license artifact: $req_lic" >&2
        exit 1
    fi
done
SO_COUNT="$(find "$STAGE_DIR/lib" -maxdepth 1 -type f | wc -l)"
echo "==> Bundled shared libraries count: $SO_COUNT"

# Smoke check isolated bundle CLI (--help / --version without X display, including symlink invocation)
echo "==> Smoke checking bundled executable..."
QT_QPA_PLATFORM=offscreen "$STAGE_DIR/DegMill.sh" --version
TMP_SYM_DIR="$(mktemp -d)"
ln -s "$STAGE_DIR/DegMill.sh" "$TMP_SYM_DIR/degmill"
QT_QPA_PLATFORM=offscreen "$TMP_SYM_DIR/degmill" --version
rm -rf "$TMP_SYM_DIR"

if command -v tar >/dev/null 2>&1; then
    (cd "$DIST_ROOT" && tar -czf "${BUNDLE_NAME}.tar.gz" "$BUNDLE_NAME")
    echo "==> Created archive: $DIST_ROOT/${BUNDLE_NAME}.tar.gz"
fi

echo "==> Bundle ready: $STAGE_DIR"
