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
    build-essential cmake devscripts equivs fakeroot git ca-certificates lsb-release

git config --global --add safe.directory '*'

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
