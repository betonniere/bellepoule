# LivePoule

Afficheur de match BellePoule : scores, chrono et noms des tireurs, alimentés par SmartPoule.
SmartPoule se connecte en flashant le QR code affiché par l'application (touche Entrée).

## Installation

**Windows** : télécharger `LivePoule.exe` depuis `https://IP:8443/livepoule/` (page servie
par BellePoule) et le lancer par double-clic. Aucune installation de Python n'est nécessaire.

**Linux** : Python 3.8 minimum, avec Tkinter.

| Système | Préparation |
|---|---|
| Debian / Ubuntu / Raspberry Pi OS | `sudo apt install python3-tk pipx` |
| Fedora | `sudo dnf install python3-tkinter pipx` |

Puis, depuis ce dossier ou depuis l'URL du paquet :

```
pipx install .
```

Mise à jour : `pipx install --force .`

À la connexion de SmartPoule, celui-ci transmet la version de LivePoule publiée par BellePoule
(`wheel.txt`). Si elle est plus récente, LivePoule l'indique en bas à gauche de l'écran.
Aucun accès internet n'est nécessaire.

## Utilisation

```
livepoule --strip 1
```

| Option | Rôle |
|---|---|
| `--strip N` | numéro de piste |
| `--ip A.B.C.D` | adresse IP annoncée dans le QR code (détectée par défaut) |
| `--port N` | port (par défaut le premier libre à partir de 35830) |
| `--wifi ssid-WPA-motdepasse` | réseau wifi à inclure dans le QR code |
| `--windowed` | ne pas démarrer en plein écran |

Touches : Entrée affiche/masque le QR code, `+` / `-` changent la piste,
F11 bascule le plein écran, Échap le quitte, Ctrl+Q ferme l'application.

## Réseau

- Le PC de piste et les téléphones doivent être sur le même réseau.
- Ouvrir les ports TCP 35830 à 35839 dans le pare-feu.
- SmartPoule étant servi en HTTPS, LivePoule l'est aussi avec un certificat auto-signé,
  créé dans le dossier de configuration (`~/.config/LivePoule` ou `%APPDATA%\LivePoule`).
  À la première connexion, toucher « Autoriser » dans SmartPoule pour l'accepter ;
  c'est à refaire si l'adresse IP de la machine change.

## Publication par BellePoule

Les livrables (paquet Debian, installeur Windows) n'embarquent que la version taguée de LivePoule,
jamais l'arbre de travail. `package.sh` (appelé par `build-deb.sh` et par la cible `windows_installer`) :

- choisit le tag `livepoule-v*` posé sur HEAD, sinon le plus récent ;
- construit le wheel et `wheel.txt` depuis le contenu de ce tag (`make`, qui nécessite `build`,
  `setuptools` et `wheel`) ;
- télécharge `LivePoule.exe` depuis la Release de ce tag.

Le tout est déposé dans `../www/livepoule/` (servi par BellePoule sur `https://IP:8443/livepoule/`),
sans être versionné. `LIVEPOULE_LOCAL=1 ./package.sh` construit le wheel depuis l'arbre de travail
et garde l'exe en place, pour les essais.

`LivePoule.exe` (PyInstaller, mode `--onefile`) est produit par le workflow GitHub `livepoule-exe.yml`
(via `build_exe.bat`) quand on pousse un tag `livepoule-v*`, et publié dans la Release du même nom.
Pour les releases BellePoule :

1. Si LivePoule a changé : mettre à jour `__version__` dans `livepoule_core.py`, committer, taguer
   `livepoule-v*`, pousser le tag et attendre la fin du workflow.
2. Taguer `v*` et pousser. Si LivePoule n'a pas changé, le tag `v*` suffit.
3. Les builds Debian et Windows reprennent ensuite le tag `livepoule-v*` automatiquement.
