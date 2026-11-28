#!/usr/bin/env bash
set -euo pipefail

# TVosSapp Debian 13 (debian-13.8.0-amd64-netinst) & Linux One-Line Installer
# Editions:
#   Standard:         curl -fsSL https://raw.githubusercontent.com/samirbinaziz0001-wq/TVosSapp/main/install.sh | sudo bash
#   No Mouse Edition: curl -fsSL https://raw.githubusercontent.com/samirbinaziz0001-wq/TVosSapp/main/install.sh | sudo bash -s -- --no-mouse

REPO="samirbinaziz0001-wq/TVosSapp"
NO_MOUSE=0
if [[ "${TVOS_EDITION:-}" == "nomouse" || "${TVOS_EDITION:-}" == "no-mouse" ]]; then
  NO_MOUSE=1
fi
for arg in "$@"; do
  case "$arg" in
    --no-mouse|--nomouse) NO_MOUSE=1 ;;
  esac
done

if [[ $NO_MOUSE -eq 1 ]]; then
  DEB_NAME="tvossapp-nomouse-linux-amd64.deb"
  EDITION_LABEL="No Mouse Edition"
  BIN_NAME="tvossapp-nomouse"
else
  DEB_NAME="tvossapp-linux-amd64.deb"
  EDITION_LABEL="Standard Edition"
  BIN_NAME="tvossapp"
fi

DEB_URL="https://github.com/${REPO}/releases/latest/download/${DEB_NAME}"
TMP_DIR="$(mktemp -d)"
trap 'rm -rf "$TMP_DIR"' EXIT

if [[ $EUID -ne 0 ]]; then
  SUDO="sudo"
else
  SUDO=""
fi

echo "=== Installing TVosSapp (${EDITION_LABEL} · Pure C++20 Fullscreen TV OS) ==="

# 1. Ensure runtime dependencies for Debian 13 / netinst
$SUDO apt-get update -y
$SUDO apt-get install -y --no-install-recommends \
  curl ca-certificates \
  libsdl2-2.0-0 libsdl2-ttf-2.0-0 \
  fonts-dejavu-core fonts-liberation || true

# Install Chromium for bezel-free YouTube TV mode if no browser is installed
if ! command -v chromium >/dev/null 2>&1 && ! command -v google-chrome >/dev/null 2>&1; then
  $SUDO apt-get install -y --no-install-recommends chromium || true
fi

# 2. Try downloading pre-built Debian 13 .deb from GitHub Releases
echo "Downloading latest Debian amd64 ${EDITION_LABEL} from ${REPO}..."
if curl -fsSL "$DEB_URL" -o "${TMP_DIR}/tvossapp.deb"; then
  $SUDO apt-get install -y "${TMP_DIR}/tvossapp.deb" || $SUDO dpkg -i "${TMP_DIR}/tvossapp.deb"
  $SUDO apt-get install -f -y
  echo ""
  echo "TVosSapp (${EDITION_LABEL}) installed successfully!"
  echo "Run '${BIN_NAME}' (or 'tvossapp') to launch Fullscreen TV OS, or 'tvos-add \"App\" \"cmd\"' to add apps."
  exit 0
fi

# 3. Fallback: Build from source directly from GitHub on Debian 13 netinst
echo "Prebuilt .deb release not found yet; compiling pure C++20 binary from GitHub source..."
$SUDO apt-get install -y --no-install-recommends \
  git cmake g++ pkg-config make \
  libsdl2-dev libsdl2-ttf-dev

git clone --depth 1 "https://github.com/${REPO}.git" "${TMP_DIR}/TVosSapp"
cmake -S "${TMP_DIR}/TVosSapp" -B "${TMP_DIR}/build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build "${TMP_DIR}/build" -j"$(nproc)"

if [[ $NO_MOUSE -eq 1 ]]; then
  $SUDO install -Dm755 "${TMP_DIR}/build/tvossapp-nomouse" /usr/bin/tvossapp-nomouse
  $SUDO install -Dm755 "${TMP_DIR}/build/tvos-add" /usr/bin/tvos-add
  $SUDO ln -sf tvossapp-nomouse /usr/bin/tvossapp
  $SUDO install -Dm644 "${TMP_DIR}/TVosSapp/packaging/tvossapp-nomouse.desktop" /usr/share/applications/tvossapp-nomouse.desktop
  echo ""
  echo "TVosSapp (No Mouse Edition) built and installed to /usr/bin/tvossapp-nomouse!"
  echo "Launch with: tvossapp-nomouse (or tvossapp)"
else
  $SUDO cmake --install "${TMP_DIR}/build"
  echo ""
  echo "TVosSapp built and installed to /usr/bin/tvossapp!"
  echo "Launch with: tvossapp"
fi
echo "Add apps from terminal with: tvos-add \"My App\" \"command\""
