#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VERSION="${VERSION:-1.0.0}"
ARCH="${ARCH:-amd64}"
BUNDLE_NAME="${BUNDLE_NAME:-DegMill-${VERSION}-linux-x86_64}"
DIST_ROOT="${DIST_ROOT:-$ROOT_DIR/dist}"
BUNDLE_DIR="$DIST_ROOT/$BUNDLE_NAME"
DEB_STAGE="$DIST_ROOT/deb-stage-${VERSION}-${ARCH}"
OUT_DEB="$DIST_ROOT/degmill_${VERSION}_${ARCH}.deb"

if [[ "${REBUILD_BUNDLE:-0}" == "1" || ! -x "$BUNDLE_DIR/degmill" ]]; then
    BUNDLE_NAME="$BUNDLE_NAME" DIST_ROOT="$DIST_ROOT" "$ROOT_DIR/scripts/package_linux.sh"
fi

if [[ ! -x "$BUNDLE_DIR/degmill" || ! -x "$BUNDLE_DIR/DegMill.sh" ]]; then
    echo "ERROR: Expected portable Linux bundle in $BUNDLE_DIR" >&2
    exit 1
fi

echo "==> Building Debian/Ubuntu package: $OUT_DEB"
rm -rf "$DEB_STAGE" "$OUT_DEB"
mkdir -p \
    "$DEB_STAGE/DEBIAN" \
    "$DEB_STAGE/opt/degmill" \
    "$DEB_STAGE/usr/bin" \
    "$DEB_STAGE/usr/share/applications" \
    "$DEB_STAGE/usr/share/mime/packages" \
    "$DEB_STAGE/usr/share/doc/degmill"

cp -a "$BUNDLE_DIR/." "$DEB_STAGE/opt/degmill/"
rm -f "$DEB_STAGE/opt/degmill/install-desktop.sh" "$DEB_STAGE/opt/degmill/degmill.desktop" "$DEB_STAGE/opt/degmill/degmill.xml"
ln -s "/opt/degmill/DegMill.sh" "$DEB_STAGE/usr/bin/degmill"

if [[ -f "$ROOT_DIR/docs/packaging/degmill.xml" ]]; then
    cp -f "$ROOT_DIR/docs/packaging/degmill.xml" "$DEB_STAGE/usr/share/mime/packages/degmill.xml"
fi

cat > "$DEB_STAGE/usr/share/applications/degmill.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=DegMill
GenericName=Artistic 2.5D/3D CAD/CAM
Comment=Artistic 2.5D/3D CAD/CAM software for CNC woodworking and carving
Exec=/usr/bin/degmill %F
Icon=degmill
Terminal=false
Categories=Graphics;Engineering;3DGraphics;
MimeType=application/x-degmill;
StartupWMClass=degmill
EOF

for sz in 16 32 48 64 128 256 512; do
    ICON_SRC="$ROOT_DIR/resources/branding/degmill_icon_${sz}.png"
    if [[ -f "$ICON_SRC" ]]; then
        ICON_DST_DIR="$DEB_STAGE/usr/share/icons/hicolor/${sz}x${sz}/apps"
        mkdir -p "$ICON_DST_DIR"
        cp -f "$ICON_SRC" "$ICON_DST_DIR/degmill.png"
    fi
done

cat > "$DEB_STAGE/usr/share/doc/degmill/copyright" <<'EOF'
Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/
Upstream-Name: DegMill
Source: https://github.com/degplus/DegMill

Files: *
Copyright: 2026 DegPlus
License: GPL-3.0-or-later
 DegMill is free software: you can redistribute it and/or modify it under
 the terms of the GNU General Public License as published by the Free Software
 Foundation, either version 3 of the License, or (at your option) any later
 version.
 .
 Full license texts are installed under /opt/degmill/LICENSE,
 /opt/degmill/THIRD_PARTY_LICENSES.txt, and /opt/degmill/licenses/.
EOF

INSTALLED_SIZE="$(du -sk "$DEB_STAGE" | awk '{print $1}')"

cat > "$DEB_STAGE/DEBIAN/control" <<EOF
Package: degmill
Version: ${VERSION}
Section: graphics
Priority: optional
Architecture: ${ARCH}
Installed-Size: ${INSTALLED_SIZE}
Maintainer: DegPlus <degplus@users.noreply.github.com>
Homepage: https://degplus.github.io/DegMill/
Depends: libc6 (>= 2.35), libstdc++6, libgl1, libegl1, libx11-6, libxcb1, libxkbcommon0, libxkbcommon-x11-0, libfontconfig1, libdbus-1-3, libglib2.0-0
Description: Free and open-source artistic 2.5D/3D CAD/CAM for CNC
 DegMill is a native C++20 / Qt 6 desktop CAD/CAM application combining
 2D vector drafting, 3D heightfield relief modeling and sculpting,
 2.5D/3D CNC toolpath strategies, real-time 3D Dexel solid simulation,
 and customizable .degpost G-code post-processors.
EOF

cat > "$DEB_STAGE/DEBIAN/postinst" <<'EOF'
#!/bin/sh
set -e
if command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database /usr/share/applications >/dev/null 2>&1 || true
fi
if command -v update-mime-database >/dev/null 2>&1; then
    update-mime-database /usr/share/mime >/dev/null 2>&1 || true
fi
if command -v gtk-update-icon-cache >/dev/null 2>&1; then
    gtk-update-icon-cache -f -t /usr/share/icons/hicolor >/dev/null 2>&1 || true
fi
exit 0
EOF

cat > "$DEB_STAGE/DEBIAN/postrm" <<'EOF'
#!/bin/sh
set -e
if command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database /usr/share/applications >/dev/null 2>&1 || true
fi
if command -v update-mime-database >/dev/null 2>&1; then
    update-mime-database /usr/share/mime >/dev/null 2>&1 || true
fi
if command -v gtk-update-icon-cache >/dev/null 2>&1; then
    gtk-update-icon-cache -f -t /usr/share/icons/hicolor >/dev/null 2>&1 || true
fi
exit 0
EOF

chmod 0755 "$DEB_STAGE/DEBIAN/postinst" "$DEB_STAGE/DEBIAN/postrm"

dpkg-deb --build --root-owner-group "$DEB_STAGE" "$OUT_DEB"
rm -rf "$DEB_STAGE"

echo "==> Inspecting .deb metadata & required contents..."
dpkg-deb --info "$OUT_DEB"
DEB_CONTENTS="$(dpkg-deb --contents "$OUT_DEB")"
for req_path in \
    "./opt/degmill/degmill" \
    "./opt/degmill/licenses/LGPL-3.0.txt" \
    "./usr/bin/degmill" \
    "./usr/share/applications/degmill.desktop" \
    "./usr/share/mime/packages/degmill.xml"; do
    if ! grep -Fq "$req_path" <<<"$DEB_CONTENTS"; then
        echo "ERROR: Missing expected path in .deb archive: $req_path" >&2
        exit 1
    fi
done

echo "==> Debian package ready: $OUT_DEB"
