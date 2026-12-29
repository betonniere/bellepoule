#!/bin/sh
# Prépare sources/www/poulerepeater pour un livrable (Debian, Windows) à partir de la version
# publiée de PouleRepeater, jamais de l'arbre de travail :
#   - le wheel et wheel.txt sont construits depuis le contenu du tag poulerepeater-v*
#   - PouleRepeater.exe est téléchargé depuis la Release de ce même tag
# Le tag est celui posé sur HEAD, sinon le plus récent poulerepeater-v*.
#
# Usage : package.sh
# Variables : PYTHON (interpréteur pour le wheel, défaut python3)
#             GITHUB_REPOSITORY (défaut betonniere/bellepoule)
#             POULEREPEATER_LOCAL=1 : construit le wheel depuis l'arbre de travail et conserve
#                                 l'exe déjà en place (essais locaux uniquement)
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(git -C "$HERE" rev-parse --show-toplevel)
WWW=$REPO/sources/www/poulerepeater
PYTHON=${PYTHON:-python3}
GITHUB_REPOSITORY=${GITHUB_REPOSITORY:-betonniere/bellepoule}

if [ "${POULEREPEATER_LOCAL:-}" = 1 ]; then
    echo "PouleRepeater : arbre de travail (POULEREPEATER_LOCAL)"
    exec make -C "$HERE" PYTHON="$PYTHON" WWW_DIR="$WWW"
fi

TAG=$(git -C "$REPO" tag --points-at HEAD 'poulerepeater-v*' | sort -V | tail -n 1)
[ -n "$TAG" ] || TAG=$(git -C "$REPO" tag --list 'poulerepeater-v*' | sort -V | tail -n 1)
if [ -z "$TAG" ]; then
    echo "Aucun tag poulerepeater-v* : en créer un et attendre la Release du workflow poulerepeater-exe" >&2
    exit 1
fi
echo "PouleRepeater : $TAG"

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

git -C "$REPO" archive "$TAG" sources/PouleRepeater | tar -x -C "$TMP"
make -C "$TMP/sources/PouleRepeater" PYTHON="$PYTHON" WWW_DIR="$WWW"

curl -fsSL -o "$WWW/PouleRepeater.exe" \
    "https://github.com/$GITHUB_REPOSITORY/releases/download/$TAG/PouleRepeater.exe"
