#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus
set -euo pipefail

# Build a static APT repository tree (pool/, dists/<suite>/, Release.gpg,
# InRelease, and degmill-archive-keyring.gpg) suitable for GitHub Pages hosting.
#
# Usage:
#   ./scripts/build_apt_repo.sh <deb-input-dir> <apt-output-dir>

DEB_IN_DIR="${1:-}"
APT_OUT_DIR="${2:-}"
SUITE="${SUITE:-stable}"
COMPONENT="${COMPONENT:-main}"
ARCH="${ARCH:-amd64}"
GPG_KEY_ID="${GPG_KEY_ID:-}"
GPG_PASSPHRASE="${GPG_PASSPHRASE:-}"
ALLOW_UNSIGNED="${ALLOW_UNSIGNED:-0}"

if [[ -z "$DEB_IN_DIR" || -z "$APT_OUT_DIR" ]]; then
    echo "Usage: $0 <deb-input-dir> <apt-output-dir>" >&2
    exit 1
fi

if [[ ! -d "$DEB_IN_DIR" ]]; then
    echo "ERROR: Input directory does not exist: $DEB_IN_DIR" >&2
    exit 1
fi

mapfile -t DEB_FILES < <(find "$DEB_IN_DIR" -maxdepth 2 -type f -name '*.deb' | sort)
if [[ "${#DEB_FILES[@]}" -eq 0 ]]; then
    echo "ERROR: No .deb packages found in $DEB_IN_DIR" >&2
    exit 1
fi

for tool in apt-ftparchive gzip; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "ERROR: Required tool not found: $tool" >&2
        exit 1
    fi
done

POOL_DIR="$APT_OUT_DIR/pool/${COMPONENT}/d/degmill"
BIN_DIR="$APT_OUT_DIR/dists/${SUITE}/${COMPONENT}/binary-${ARCH}"
DIST_DIR="$APT_OUT_DIR/dists/${SUITE}"

echo "==> Generating APT repository in: $APT_OUT_DIR (suite=$SUITE, arch=$ARCH, debs=${#DEB_FILES[@]})"
rm -rf "$APT_OUT_DIR"
mkdir -p "$POOL_DIR" "$BIN_DIR"

for deb in "${DEB_FILES[@]}"; do
    cp -f "$deb" "$POOL_DIR/"
done

(
    cd "$APT_OUT_DIR"
    apt-ftparchive packages "pool/${COMPONENT}" > "dists/${SUITE}/${COMPONENT}/binary-${ARCH}/Packages"
    gzip -9 -c "dists/${SUITE}/${COMPONENT}/binary-${ARCH}/Packages" > "dists/${SUITE}/${COMPONENT}/binary-${ARCH}/Packages.gz"

    apt-ftparchive \
        -o APT::FTPArchive::Release::Origin="DegPlus" \
        -o APT::FTPArchive::Release::Label="DegMill APT Repository" \
        -o APT::FTPArchive::Release::Suite="${SUITE}" \
        -o APT::FTPArchive::Release::Codename="${SUITE}" \
        -o APT::FTPArchive::Release::Architectures="${ARCH}" \
        -o APT::FTPArchive::Release::Components="${COMPONENT}" \
        -o APT::FTPArchive::Release::Description="Official DegMill CAD/CAM APT Repository" \
        release "dists/${SUITE}" > "dists/${SUITE}/Release"
)

if [[ -z "$GPG_KEY_ID" && "$ALLOW_UNSIGNED" != "1" ]] && command -v gpg >/dev/null 2>&1; then
    GPG_KEY_ID="$(gpg --list-secret-keys --with-colons 2>/dev/null | awk -F: '$1 == "fpr" { print $10; exit }' || true)"
fi

if [[ -n "$GPG_KEY_ID" ]]; then
    if ! command -v gpg >/dev/null 2>&1; then
        echo "ERROR: GPG_KEY_ID is set but gpg is not installed." >&2
        exit 1
    fi
    GPG_BASE=(gpg --batch --yes --digest-algo SHA256 --local-user "$GPG_KEY_ID")
    if [[ -n "$GPG_PASSPHRASE" ]]; then
        printf '%s' "$GPG_PASSPHRASE" | "${GPG_BASE[@]}" --pinentry-mode loopback --passphrase-fd 0 \
            --armor --detach-sign -o "$DIST_DIR/Release.gpg" "$DIST_DIR/Release"
        printf '%s' "$GPG_PASSPHRASE" | "${GPG_BASE[@]}" --pinentry-mode loopback --passphrase-fd 0 \
            --clearsign -o "$DIST_DIR/InRelease" "$DIST_DIR/Release"
    else
        "${GPG_BASE[@]}" --armor --detach-sign -o "$DIST_DIR/Release.gpg" "$DIST_DIR/Release"
        "${GPG_BASE[@]}" --clearsign -o "$DIST_DIR/InRelease" "$DIST_DIR/Release"
    fi
    gpg --batch --yes --export "$GPG_KEY_ID" > "$APT_OUT_DIR/degmill-archive-keyring.gpg"
    echo "==> Signed Release.gpg, InRelease, and exported degmill-archive-keyring.gpg (key=$GPG_KEY_ID)"
elif [[ "$ALLOW_UNSIGNED" == "1" ]]; then
    echo "WARNING: Generating unsigned APT repository (ALLOW_UNSIGNED=1)." >&2
else
    echo "ERROR: No GPG signing key found. Set GPG_KEY_ID or ALLOW_UNSIGNED=1." >&2
    exit 1
fi

echo "==> APT repository ready: $APT_OUT_DIR"
