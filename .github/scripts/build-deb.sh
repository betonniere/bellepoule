#!/bin/bash
# Build the BellePoule .deb for one Ubuntu release.
# Must run as root inside a matching ubuntu container (or VM).
# Usage: build-deb.sh <jammy|noble> <output_dir>
set -euo pipefail

DISTRIB=${1:?usage: $0 <distrib> <output_dir>}
OUT=$(realpath -m "${2:?usage: $0 <distrib> <output_dir>}")
REPO=$(cd "$(dirname "$0")/../.." && pwd)
STAGING=$(mktemp -d)

export DEBIAN_FRONTEND=noninteractive

apt-get update
apt-get install -y --no-install-recommends \
    build-essential cmake devscripts equivs fakeroot git ca-certificates lsb-release \
    python3 python3-pip python3-venv curl

git config --global --add safe.directory '*'

# LivePoule.exe (not versioned) comes from the Release of the livepoule-v* tag set on
# this commit, else of the latest livepoule-v* tag, unless already in place (local builds).
EXE=$REPO/sources/www/livepoule/LivePoule.exe
if [ ! -f "$EXE" ]; then
    TAG=$(git -C "$REPO" tag --points-at HEAD 'livepoule-v*' | sort -V | tail -n 1)
    [ -n "$TAG" ] || TAG=$(git -C "$REPO" tag --list 'livepoule-v*' | sort -V | tail -n 1)
    if [ -z "$TAG" ]; then
        echo "Aucun tag livepoule-v* : en créer un et attendre la Release du workflow livepoule-exe" >&2
        exit 1
    fi
    echo "LivePoule.exe : Release $TAG"
    curl -fsSL -o "$EXE" "https://github.com/${GITHUB_REPOSITORY:?}/releases/download/$TAG/LivePoule.exe"
fi

# the wheel served by BellePoule (www/livepoule) is not versioned
VENV=$(mktemp -d)
python3 -m venv "$VENV"
"$VENV/bin/pip" install --quiet build setuptools wheel
make -C "$REPO/sources/LivePoule" PYTHON="$VENV/bin/python"

# the staging step expects a git checkout of goocanvas on its BellePoule branch
GOOCANVAS=$REPO/build/OpenSources/goocanvas
if ! git -C "$GOOCANVAS" rev-parse --verify --quiet BellePoule > /dev/null; then
    rm -rf "$GOOCANVAS"
    git clone --branch BellePoule https://github.com/betonniere/goocanvas.git "$GOOCANVAS"
fi

cmake -DPRODUCT=bellepoule -DREPO_ROOT="$REPO" -DDEBIAN_DIR="$REPO/build/BellePoule/distributions/debian" \
      -DSTAGING="$STAGING" -DDISTRIB="$DISTRIB" -P "$REPO/build/BellePoule/distributions/debian/stage.cmake"

cd "$STAGING"/bellepoule_*/
mk-build-deps --install --remove \
    --tool "apt-get -y --no-install-recommends" debian/control
dpkg-buildpackage -us -uc -b

mkdir -p "$OUT"
cp "$STAGING"/*.deb "$OUT"
ls -l "$OUT"
