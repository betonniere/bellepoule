# SmartPoule (version HTML)

Remplace l'application Android : chrono, scores, liste des matches, cartons et lecture des QR codes des feuilles de match.
Elle est hébergée et servie par BellePoule avec le serveur web existant.

## Utilisation

1. Activer le cadre « Electronic refereeing » dans BellePoule (bouton ON), puis sur le téléphone (même réseau local)
   ouvrir `https://<ip ou nom>.local:8443/smartpoule/`.
   Le certificat est auto-signé (créé au premier démarrage dans `~/.config/BellePoule/https_*.pem`) :
   accepter l'avertissement une seule fois. Ce serveur est distinct du « Video server » (HTTP, port 8080) :
   le navigateur n'autorise la caméra qu'en HTTPS.
   Pour BellePoule, les échanges passent par la page elle-même (même origine, le nom `.local` fonctionne),
   et non par l'adresse IP encodée dans le QR code.
2. Onglet 🔑 : scanner le QR code de connexion de BellePoule (et celui de la piste pour PouleRepeater).
3. Scanner le QR code d'une feuille de match papier : les matches arrivent dans l'onglet ☰.
   La liste est resynchronisée avec BellePoule à chaque affichage de l'onglet ☰, au retour de l'application au premier plan et à la reconnexion
   (résultats des matches terminés ; un match en cours n'est pas écrasé).
4. Sélectionner un match : chaque point marqué est renvoyé en direct à BellePoule.

## Différences avec l'application Android

- Un navigateur ne peut ni écouter un port ni émettre en UDP : la page ouvre un WebSocket sécurisé
  (`wss://<hôte>/ws`, sous-protocole `smartpoule`) vers BellePoule (`sources/common/network/webapp_server.cpp`,
  libwebsockets, TLS). Les messages restent chiffrés en AES avec la clé du QR code et sont poussés en direct.
- Contenu mixte : depuis la page HTTPS, l'envoi direct vers PouleRepeater n'est possible qu'en HTTPS (PouleRepeater sert en HTTPS avec un certificat auto-signé) ;
  après le scan du QR code de la piste, toucher « Autoriser » (onglet 🔑) : l'adresse de la piste s'ouvre dans un nouvel onglet pour accepter le certificat une fois,
  puis revenir dans SmartPoule, qui relance la connexion tout seul (un navigateur n'offre aucun autre moyen d'accepter un certificat).
- Le Wi-Fi n'est pas configuré automatiquement : le QR code réseau affiche le SSID et le mot de passe.
- L'appairage « Officer » et les QR codes « Administrator » ne sont pas portés.

## Bibliothèques

- `jsQR.js` (Apache-2.0) : décodage des QR codes.
- `aes.js` (aes-js, MIT) : AES quand WebCrypto est indisponible (page non sécurisée).
