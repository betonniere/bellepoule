#!/bin/sh
# Installe PouleRepeater depuis BellePoule (Linux, Raspberry Pi OS).
# Usage : curl -ksS https://IP:8443/poulerepeater/install.sh | sh -s IP:8443
set -e

SERVER="${1:?usage: install.sh IP:PORT}"
BASE="https://$SERVER/poulerepeater"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

apt_install() {
    if command -v apt-get >/dev/null 2>&1; then
        sudo apt-get install -y "$@"
    else
        echo "Installez manuellement : $*" >&2
        exit 1
    fi
}

python3 -c 'import tkinter' 2>/dev/null || apt_install python3-tk
command -v pipx >/dev/null 2>&1 || apt_install pipx

# Le certificat de BellePoule est auto-signé : -k
WHEEL="$(curl -fsSk "$BASE/wheel.txt")"
curl -fsSk -o "$TMP/$WHEEL" "$BASE/$WHEEL"

pipx install --force "$TMP/$WHEEL"
pipx ensurepath

echo
echo "PouleRepeater est installé. Lancement : poulerepeater --strip 1"
