#!/usr/bin/env python3
"""Fixe __version__ de PouleRepeater, committe et pose le tag poulerepeater-vX.Y.Z.

La version proposée est __version__ si elle n'est pas encore taguée, sinon la dernière
version taguée avec son dernier nombre incrémenté. Elle est demandée, sauf si
POULEREPEATER_VERSION est fourni. Le push du tag (non fait ici) déclenche le workflow
poulerepeater-exe.
"""

import os
import re
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
CORE = HERE / 'poulerepeater_core.py'
PREFIX = 'poulerepeater-v'
VERSION_LINE = re.compile(r"^__version__ = '(.*)'$", re.MULTILINE)


def git(*args, check=True):
    result = subprocess.run(
        ['git', '-C', str(HERE), *args],
        capture_output=True,
        text=True,
        check=check,
    )
    return result.stdout.strip()


def key(version):
    return tuple(int(n) for n in version.split('.'))


def fail(message):
    sys.exit(message)


def main():
    text = CORE.read_text(encoding='utf-8')
    current = VERSION_LINE.search(text).group(1)

    tags = sorted(
        (t[len(PREFIX):] for t in git('tag', '--list', PREFIX + '*').split()),
        key=key,
    )
    last = tags[-1] if tags else None

    if last:
        changes = git('log', '--oneline', f'{PREFIX}{last}..HEAD', '--', '.')
        if not changes:
            fail(f"PouleRepeater n'a pas changé depuis {PREFIX}{last} : rien à taguer")

        print(f'Modifications depuis {PREFIX}{last} :')
        print('\n'.join(f'  {line}' for line in changes.splitlines()))

    if last is None or key(current) > key(last):
        suggested = current
    else:
        numbers = key(last)
        suggested = '.'.join(map(str, (*numbers[:-1], numbers[-1] + 1)))

    version = os.environ.get('POULEREPEATER_VERSION')
    if not version:
        if not sys.stdin.isatty():
            fail('Version à fournir : POULEREPEATER_VERSION=X.Y.Z')
        version = input(f'Version de PouleRepeater [{suggested}] : ').strip() or suggested

    if not re.fullmatch(r'\d+(\.\d+)*', version):
        fail(f'Version invalide : {version}')
    if version in tags:
        fail(f'Le tag {PREFIX}{version} existe déjà')
    if last and key(version) <= key(last):
        fail(f"La version {version} n'est pas postérieure à {last}")

    if git('status', '--porcelain', '--untracked-files=no'):
        fail('Des modifications non commitées empêchent de tagger proprement')

    if version != current:
        CORE.write_text(
            VERSION_LINE.sub(f"__version__ = '{version}'", text, count=1),
            encoding='utf-8',
        )
        git('commit', '-q', '-m', f'PouleRepeater {version}.', '--', str(CORE))

    git('tag', PREFIX + version)
    print(
        f"Tag {PREFIX}{version} posé. Pour lancer la construction de l'exe : "
        f'git push origin {PREFIX}{version}'
    )


if __name__ == '__main__':
    main()
