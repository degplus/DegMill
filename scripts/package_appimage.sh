#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VERSION="${VERSION:-1.0.0}"
ARCH="${ARCH:-x86_64}"
BUNDLE_NAME="${BUNDLE_NAME:-DegMill-${VERSION}-linux-${ARCH}}"
DIST_ROOT="${DIST_ROOT:-$ROOT_DIR/dist}"
BUNDLE_DIR="$DIST_ROOT/$BUNDLE_NAME"
APPDIR="$DIST_ROOT/AppDir-${VERSION}-${ARCH}"
OUT_APPIMAGE="$DIST_ROOT/DegMill-${VERSION}-linux-${ARCH}.AppImage"

if [[ "${REBUILD_BUNDLE:-0}" == "1" || ! -x "$BUNDLE_DIR/degmill" ]]; then
    BUNDLE_NAME="$BUNDLE_NAME" DIST_ROOT="$DIST_ROOT" "$ROOT_DIR/scripts/package_linux.sh"
fi

if [[ ! -x "$BUNDLE_DIR/degmill" || ! -x "$BUNDLE_DIR/DegMill.sh" ]]; then
    echo "ERROR: Expected portable Linux bundle in $BUNDLE_DIR" >&2
    exit 1
fi

echo "==> Staging AppDir: $APPDIR"
rm -rf "$APPDIR" "$OUT_APPIMAGE"
mkdir -p \
    "$APPDIR/opt/degmill" \
    "$APPDIR/usr/share/applications" \
    "$APPDIR/usr/share/icons/hicolor/256x256/apps" \
    "$APPDIR/usr/share/mime/packages"

cp -a "$BUNDLE_DIR/." "$APPDIR/opt/degmill/"
rm -f "$APPDIR/opt/degmill/install-desktop.sh" "$APPDIR/opt/degmill/degmill.desktop" "$APPDIR/opt/degmill/degmill.xml"

cat > "$APPDIR/AppRun" <<'EOF'
#!/usr/bin/env bash
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
exec "$HERE/opt/degmill/DegMill.sh" "$@"
EOF
chmod +x "$APPDIR/AppRun"

cat > "$APPDIR/degmill.desktop" <<'EOF'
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
cp -f "$APPDIR/degmill.desktop" "$APPDIR/usr/share/applications/degmill.desktop"

ICON_SRC="$ROOT_DIR/resources/branding/degmill_icon_256.png"
if [[ ! -f "$ICON_SRC" ]]; then
    ICON_SRC="$ROOT_DIR/resources/branding/degmill.png"
fi
if [[ -f "$ICON_SRC" ]]; then
    cp -f "$ICON_SRC" "$APPDIR/degmill.png"
    cp -f "$ICON_SRC" "$APPDIR/.DirIcon"
    cp -f "$ICON_SRC" "$APPDIR/usr/share/icons/hicolor/256x256/apps/degmill.png"
fi

if [[ -f "$ROOT_DIR/docs/packaging/degmill.xml" ]]; then
    cp -f "$ROOT_DIR/docs/packaging/degmill.xml" "$APPDIR/usr/share/mime/packages/degmill.xml"
fi

APPIMAGETOOL_BIN="${APPIMAGETOOL_BIN:-}"
if [[ -z "$APPIMAGETOOL_BIN" ]]; then
    if command -v appimagetool >/dev/null 2>&1; then
        APPIMAGETOOL_BIN="$(command -v appimagetool)"
    elif command -v appimagetool-x86_64.AppImage >/dev/null 2>&1; then
        APPIMAGETOOL_BIN="$(command -v appimagetool-x86_64.AppImage)"
    fi
fi

TMP_TOOL_DIR=""
cleanup_tmp() {
    if [[ -n "$TMP_TOOL_DIR" && -d "$TMP_TOOL_DIR" ]]; then
        rm -rf "$TMP_TOOL_DIR"
    fi
}
trap cleanup_tmp EXIT

if [[ -z "$APPIMAGETOOL_BIN" ]]; then
    if [[ "${ALLOW_DOWNLOAD_APPIMAGETOOL:-0}" == "1" ]]; then
        TMP_TOOL_DIR="$(mktemp -d)"
        APPIMAGETOOL_BIN="$TMP_TOOL_DIR/appimagetool-x86_64.AppImage"
        echo "==> Downloading appimagetool-x86_64.AppImage..."
        curl -fsSL -L -o "$APPIMAGETOOL_BIN" \
            "https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage"
        chmod +x "$APPIMAGETOOL_BIN"
    else
        echo "ERROR: appimagetool not found. Install appimagetool or set ALLOW_DOWNLOAD_APPIMAGETOOL=1." >&2
        exit 1
    fi
fi

echo "==> Building AppImage: $OUT_APPIMAGE"
export ARCH
export APPIMAGE_EXTRACT_AND_RUN=1
"$APPIMAGETOOL_BIN" --no-appstream "$APPDIR" "$OUT_APPIMAGE"
chmod +x "$OUT_APPIMAGE"
rm -rf "$APPDIR"

echo "==> Smoke checking AppImage..."
QT_QPA_PLATFORM=offscreen "$OUT_APPIMAGE" --appimage-extract-and-run --version
echo "==> AppImage ready: $OUT_APPIMAGE"
