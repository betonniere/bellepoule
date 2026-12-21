#!/bin/sh
# Prépare sources/www/livepoule pour un livrable (Debian, Windows) à partir de la version
# publiée de LivePoule, jamais de l'arbre de travail :
#   - le wheel et wheel.txt sont construits depuis le contenu du tag livepoule-v*
#   - LivePoule.exe est téléchargé depuis la Release de ce même tag
# Le tag est celui posé sur HEAD, sinon le plus récent livepoule-v*.
#
# Usage : package.sh
# Variables : PYTHON (interpréteur pour le wheel, défaut python3)
#             GITHUB_REPOSITORY (défaut betonniere/bellepoule)
#             LIVEPOULE_LOCAL=1 : construit le wheel depuis l'arbre de travail et conserve
#                                 l'exe déjà en place (essais locaux uniquement)
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(git -C "$HERE" rev-parse --show-toplevel)
WWW=$REPO/sources/www/livepoule
PYTHON=${PYTHON:-python3}
GITHUB_REPOSITORY=${GITHUB_REPOSITORY:-betonniere/bellepoule}

if [ "${LIVEPOULE_LOCAL:-}" = 1 ]; then
    echo "LivePoule : arbre de travail (LIVEPOULE_LOCAL)"
    exec make -C "$HERE" PYTHON="$PYTHON" WWW_DIR="$WWW"
fi

TAG=$(git -C "$REPO" tag --points-at HEAD 'livepoule-v*' | sort -V | tail -n 1)
[ -n "$TAG" ] || TAG=$(git -C "$REPO" tag --list 'livepoule-v*' | sort -V | tail -n 1)
if [ -z "$TAG" ]; then
    echo "Aucun tag livepoule-v* : en créer un et attendre la Release du workflow livepoule-exe" >&2
    exit 1
fi
echo "LivePoule : $TAG"

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

git -C "$REPO" archive "$TAG" sources/LivePoule | tar -x -C "$TMP"
make -C "$TMP/sources/LivePoule" PYTHON="$PYTHON" WWW_DIR="$WWW"

curl -fsSL -o "$WWW/LivePoule.exe" \
    "https://github.com/$GITHUB_REPOSITORY/releases/download/$TAG/LivePoule.exe"
