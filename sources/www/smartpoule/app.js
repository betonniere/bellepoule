// Copyright (C) Yannick Le Roux.
// This file is part of SmartPoule.
//
//   SmartPoule is free software: you can redistribute it and/or modify
//   it under the terms of the GNU General Public License as published by
//   the Free Software Foundation, either version 3 of the License, or
//   (at your option) any later version.
//
//   SmartPoule is distributed in the hope that it will be useful,
//   but WITHOUT ANY WARRANTY; without even the implied warranty of
//   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//   GNU General Public License for more details.
//
//   You should have received a copy of the GNU General Public License
//   along with SmartPoule.  If not, see <http://www.gnu.org/licenses/>.

'use strict';

(() =>
{
  const {Bout, Message, Cryptor, parseSheet, parseQrCode, competitionTitle} = SmartPouleCore;

  const $            = (id) => document.getElementById (id);

  // Afficheur 7 segments : chaque chiffre est composé de segments a-g
  const SEGMENTS = {'0': 'abcdef', '1': 'bc', '2': 'abged', '3': 'abgcd', '4': 'fgbc',
                    '5': 'afgcd', '6': 'afgedc', '7': 'abc', '8': 'abcdefg', '9': 'abcdfg'};

  function setSegments (element, text)
  {
    if (element.dataset.text === text)
    {
      return;
    }
    element.dataset.text = text;

    if (element.children.length !== text.length)
    {
      element.textContent = '';
      for (const c of text)
      {
        const digit = document.createElement ('span');

        if (c === ':')
        {
          digit.className = 'colon';
          digit.innerHTML = '<i></i><i></i>';
        }
        else
        {
          digit.className = 'digit';
          digit.innerHTML = [...'abcdefg'].map (s => `<i class="${s}"></i>`).join ('');
        }
        element.appendChild (digit);
      }
    }

    [...text].forEach ((c, index) =>
    {
      const on = SEGMENTS[c] || '';

      for (const segment of element.children[index].querySelectorAll ('.digit > i'))
      {
        segment.classList.toggle ('on', on.includes (segment.className.charAt (0)));
      }
    });
  }
  const STORAGE_KEY  = 'SmartPoule';
  const RECONNECT_PERIOD = 5000;
  const DEFAULT_TIME = 3 * 60;

  const state = {
    brokers: {BellePoule: null, PouleRepeater: null},  // {url, name, ref, key}
    round:   null,                                 // {competition, title, bouts}
    selected: 0
  };

  let default_bout = new Bout ({fencers: {}}, null, null, '', 45, null, null);

  // --------------------------------------------------------
  // Persistance
  // --------------------------------------------------------
  function save ()
  {
    const round = state.round && {
      competition: state.round.competition,
      title:       state.round.title,
      bouts:       state.round.bouts.map (b => ({
        stage: b.stage, batch: b.batch, id: b.id, table: b.inTable, max: b.scoreA.max, refA: b.refA, refB: b.refB,
        a: [b.scoreA.value, b.scoreA.victory], b: [b.scoreB.value, b.scoreB.victory]
      }))
    };

    try
    {
      localStorage.setItem (STORAGE_KEY, JSON.stringify ({brokers: state.brokers, round, selected: state.selected}));
    }
    catch (e)
    {
      console.warn ('SmartPoule: sauvegarde impossible', e);
    }
  }

  // --------------------------------------------------------
  function load ()
  {
    try
    {
      const data = JSON.parse (localStorage.getItem (STORAGE_KEY));

      if (!data)
      {
        return;
      }

      // Les brokers inconnus (ex : ancien LivePoule) sont ignorés
      for (const name of Object.keys (state.brokers))
      {
        if (data.brokers && data.brokers[name])
        {
          state.brokers[name] = data.brokers[name];
        }
      }

      state.selected = data.selected || 0;

      if (data.round)
      {
        const competition = data.round.competition;

        state.round = {
          competition,
          title: data.round.title,
          bouts: data.round.bouts.map (d =>
          {
            const bout = new Bout (competition, d.stage, d.batch, d.id, d.max, d.refA, d.refB);

            bout.inTable = !!d.table;
            [bout.scoreA.value, bout.scoreA.victory] = d.a;
            [bout.scoreB.value, bout.scoreB.victory] = d.b;
            return bout;
          })
        };
      }
    }
    catch (e)
    {
      console.warn ('SmartPoule: état sauvegardé illisible', e);
    }
  }

  // --------------------------------------------------------
  // Communication avec BellePoule / PouleRepeater
  // --------------------------------------------------------
  const send_queue = {BellePoule: Promise.resolve (), PouleRepeater: Promise.resolve ()};

  function setBrokerStatus (name, ok)
  {
    const row = document.querySelector (`.broker[data-broker="${name}"]`);

    row.classList.toggle ('error', !ok);
    row.classList.toggle ('ok', ok);
    showAuthorizeLink (name);
  }

  // --------------------------------------------------------
  // Un PouleRepeater en HTTPS auto-signé n'est joignable qu'après avoir accepté son certificat
  // dans le navigateur (impossible depuis la page : il faut naviguer vers son adresse).
  function showAuthorizeLink (name)
  {
    const row    = document.querySelector (`.broker[data-broker="${name}"]`);
    const link   = row.querySelector ('.authorize');
    const broker = state.brokers[name];

    if (link)
    {
      const needed = broker && broker.url.startsWith ('https:') && !row.classList.contains ('ok');

      link.hidden = !needed;
      if (needed)
      {
        link.href = broker.url;
      }
    }
  }

  // --------------------------------------------------------
  // Version de PouleRepeater publiée par BellePoule (nom du wheel listé dans wheel.txt).
  // Elle est transmise à PouleRepeater, qui signale ainsi lui-même qu'il est périmé sans accès internet.
  let published_poulerepeater = null;

  async function publishedPouleRepeaterVersion ()
  {
    if (published_poulerepeater === null && location.protocol.startsWith ('http'))
    {
      try
      {
        const response = await fetch ('/poulerepeater/wheel.txt');
        const match    = (await response.text ()).match (/^poulerepeater-(\d+(?:\.\d+)*)-/);

        published_poulerepeater = (response.ok && match) ? match[1] : '';
      }
      catch (e)
      {
        return '';
      }
    }

    return published_poulerepeater || '';
  }

  // --------------------------------------------------------
  async function handshake (name)
  {
    const message = new Message ('SmartPoule::RefereeHandshake');

    if (name === 'PouleRepeater')
    {
      message.set ('poulerepeater-version', await publishedPouleRepeaterVersion ());
    }

    return send (name, message);
  }

  // --------------------------------------------------------
  // Au retour de l'onglet d'autorisation, relance la connexion à PouleRepeater
  function retryPouleRepeater ()
  {
    const row = document.querySelector ('.broker[data-broker="PouleRepeater"]');

    if (state.brokers.PouleRepeater && row.classList.contains ('error'))
    {
      handshake ('PouleRepeater');
    }
  }

  // --------------------------------------------------------
  // BellePoule : WebSocket (même origine que cette page, donc en wss://).
  // Trame émise  : "<ref>" (enregistrement) ou "<ref>\n<iv>\n<message chiffré>"
  // Trame reçue  : "<iv>\n<message chiffré>"
  let socket        = null;
  let socket_ref    = null;
  let socket_opened = null;

  function openSocket ()
  {
    const broker = state.brokers.BellePoule;

    if (!broker || !location.protocol.startsWith ('http'))
    {
      return null;
    }

    if (socket && (socket_ref !== broker.ref))
    {
      socket.close ();
      socket = null;
    }

    if (socket && (socket.readyState <= WebSocket.OPEN))
    {
      return socket_opened;
    }

    const web_socket = new WebSocket (`${location.protocol === 'https:' ? 'wss' : 'ws'}://${location.host}/ws`,
                                      'smartpoule');

    socket     = web_socket;
    socket_ref = broker.ref;
    socket_opened = new Promise ((resolve, reject) =>
    {
      web_socket.onopen  = () =>
      {
        web_socket.send (String (broker.ref));
        setBrokerStatus ('BellePoule', true);
        resolve (web_socket);
        refreshRound ();
      };
      web_socket.onerror = () => reject (new Error ('WebSocket'));
    });
    socket_opened.catch (() => {});

    web_socket.onmessage = async (event) =>
    {
      try
      {
        const [iv, cipher] = String (event.data).split ('\n');

        onMessage (Message.parse (await Cryptor.decrypt (broker.key, cipher, iv)));
      }
      catch (e)
      {
        console.warn ('SmartPoule: message illisible', e);
      }
    };

    web_socket.onclose = () =>
    {
      if (socket === web_socket)
      {
        socket = null;
        setBrokerStatus ('BellePoule', false);
      }
    };

    return socket_opened;
  }

  // --------------------------------------------------------
  // Les messages d'un même destinataire partent dans l'ordre
  function send (name, message)
  {
    const broker = state.brokers[name];

    if (!broker)
    {
      return Promise.resolve (false);
    }

    message.set ('address',    'websocket');
    message.set ('referee_id', broker.ref);

    send_queue[name] = send_queue[name].then (async () =>
    {
      try
      {
        const {iv, cipher} = await Cryptor.encrypt (broker.key, message.parcel);

        if (name === 'BellePoule')
        {
          const opened = openSocket ();

          if (!opened)
          {
            throw new Error ('BellePoule doit héberger cette page');
          }

          (await opened).send (`${broker.ref}\n${iv}\n${cipher}`);
          setBrokerStatus (name, true);
          return true;
        }

        const response = await fetch (`${broker.url}/sender/${broker.ref}`,
                                      {method: 'POST', headers: {IV: iv}, body: cipher});

        setBrokerStatus (name, response.ok);
        return response.ok;
      }
      catch (e)
      {
        console.warn ('SmartPoule: envoi impossible', e);
        setBrokerStatus (name, false);
        setStatus (`Erreur de transmission vers ${name}`
                   + ((name === 'PouleRepeater' && broker.url.startsWith ('https:'))
                      ? '\nTouchez « Autoriser » pour accepter le certificat de PouleRepeater, puis revenez ici.'
                      : ''));
        return false;
      }
    });

    return send_queue[name];
  }

  // --------------------------------------------------------
  // Redemande à BellePoule l'état des matches de la liste (une feuille par poule, une par match de tableau)
  let pending_refresh = 0;
  let last_refresh    = 0;

  function refreshRound ()
  {
    if (!state.round || !state.brokers.BellePoule || (Date.now () - last_refresh < 3000))
    {
      return;
    }
    last_refresh    = Date.now ();
    pending_refresh = 0;

    const requested = new Set ();

    for (const bout of state.round.bouts)
    {
      const key = bout.inTable ? `${bout.batch}/${bout.id}` : `${bout.batch}`;

      if (requested.has (key))
      {
        continue;
      }
      requested.add (key);

      const message = new Message ('SmartPoule::ScoreSheetCall');

      message.set ('competition', bout.competition.id);
      message.set ('stage',       bout.stage);
      message.set ('batch',       bout.batch);
      if (bout.inTable)
      {
        message.set ('bout', bout.id);
      }
      pending_refresh++;
      send ('BellePoule', message).then (ok => { if (!ok) { pending_refresh = Math.max (0, pending_refresh - 1); } });
    }
  }

  // --------------------------------------------------------
  // Met à jour les matches déjà connus. Retourne false si la feuille ne correspond pas à la liste.
  function mergeRound (round)
  {
    const pairs = round.bouts.map (b => [b, state.round.bouts.find (o => (o.stage === b.stage) && (o.batch === b.batch) && (o.id === b.id))]);

    if (!pairs.length || pairs.some (([, known]) => !known))
    {
      return false;
    }

    for (const [fresh, known] of pairs)
    {
      known.applyResult (fresh.sheet);
    }
    save ();
    renderBouts ();
    renderScore ();
    return true;
  }

  // --------------------------------------------------------
  function onMessage (message)
  {
    if (message.is ('BellePoule::ScoreSheet'))
    {
      const round = parseSheet (message, DOMParser);

      if (round && (pending_refresh > 0) && state.round)
      {
        pending_refresh--;
        if (mergeRound (round))
        {
          return;
        }
      }

      if (round)
      {
        state.round    = round;
        state.selected = 0;
        save ();
        showTab ('tab-bouts');
        setStatus ('Feuille de match reçue');
      }
      else
      {
        setStatus ('Feuille de match illisible');
      }
    }
  }

  // --------------------------------------------------------
  function sendScore ()
  {
    const bout        = currentBout ();
    const competition = bout.competition;

    if (competition.id)
    {
      const message = new Message ('SmartPoule::Score');

      message.set ('competition', competition.id);
      message.set ('stage',       bout.stage);
      message.set ('batch',       bout.batch);
      message.set ('bout',        bout.id);
      message.set ('xml',         bout.xml);
      send ('BellePoule', message);
    }

    {
      const message = new Message ('SmartPoule::Score');

      if (competition.id)
      {
        message.set ('competition-color', competition.color);
        message.set ('competition-name',  competitionTitle (competition));
      }
      message.set ('red-fencer',   bout.fencerA.name);
      message.set ('red-score',    bout.scoreA.value);
      message.set ('green-fencer', bout.fencerB.name);
      message.set ('green-score',  bout.scoreB.value);
      send ('PouleRepeater', message);
    }
  }

  // --------------------------------------------------------
  // Matches
  // --------------------------------------------------------
  function currentBout ()
  {
    if (state.round && state.round.bouts.length)
    {
      return state.round.bouts[Math.min (state.selected, state.round.bouts.length - 1)];
    }
    return default_bout;
  }

  // --------------------------------------------------------
  function renderBouts ()
  {
    const list   = $('bout-list');
    const round  = state.round;
    const bouts  = round ? round.bouts : [];

    $('round-header').hidden = !round;
    $('bout-empty').hidden   = bouts.length > 0;
    $('scan-bouts').hidden   = bouts.length > 0;
    $('close-round').hidden  = !round;
    list.replaceChildren ();

    if (round)
    {
      $('round-header').style.background = round.competition.color;
      $('round-competition').textContent = competitionTitle (round.competition);
      $('round-title').textContent       = round.title;
    }

    bouts.forEach ((bout, index) =>
    {
      const item = document.createElement ('li');

      for (const [cls, text] of [['status',  bout.isOver ? '✔' : (bout.isStarted ? '▶' : '')],
                                 ['fencer',  `${bout.fencerA.name} (${bout.fencerA.firstname})`],
                                 ['score',   bout.scoreA.image],
                                 ['score',   bout.scoreB.image],
                                 ['fencer',  `${bout.fencerB.name} (${bout.fencerB.firstname})`]])
      {
        const cell = document.createElement ('span');

        cell.className   = cls;
        cell.textContent = text;
        item.append (cell);
      }

      item.classList.toggle ('selected', index === state.selected);
      item.addEventListener ('click', () =>
      {
        state.selected = index;
        save ();
        renderScore ();
        showTab ('tab-score');
        sendScore ();
      });
      list.append (item);
    });
  }

  // --------------------------------------------------------
  function closeRound ()
  {
    const over = state.round.bouts.every (b => b.isOver);

    if (over || confirm ('Fermer la liste des matches ?'))
    {
      state.round    = null;
      state.selected = 0;
      save ();
      renderBouts ();
      renderScore ();
    }
  }

  // --------------------------------------------------------
  // Score
  // --------------------------------------------------------
  function renderScore ()
  {
    const bout        = currentBout ();
    const competition = bout.competition;
    const has_round   = !!competition.id;

    $('competition-title').hidden = !has_round;
    $('fencers').hidden           = !has_round;
    $('competition-title').style.background = competition.color;
    $('fencers').style.background           = competition.color;

    if (has_round)
    {
      $('competition-title').textContent = competitionTitle (competition);
    }

    $('red-name').textContent        = bout.fencerA.name;
    $('red-firstname').textContent   = bout.fencerA.firstname;
    $('green-name').textContent      = bout.fencerB.name;
    $('green-firstname').textContent = bout.fencerB.firstname;

    refreshLamps ();
  }

  // --------------------------------------------------------
  function refreshLamps ()
  {
    const bout = currentBout ();

    $('red-lamp').textContent   = bout.scoreA.image;
    $('green-lamp').textContent = bout.scoreB.image;
  }

  // --------------------------------------------------------
  function changed (modified)
  {
    if (modified)
    {
      save ();
      sendScore ();
    }
    refreshLamps ();
  }

  // --------------------------------------------------------
  function bindLamp (id, getScore)
  {
    const button = $(id);
    let   timer  = null;
    let   long   = false;

    button.addEventListener ('pointerdown', () =>
    {
      long  = false;
      timer = setTimeout (() =>
      {
        long = true;
        getScore ().reset ();
        navigator.vibrate?.(100);
        changed (true);
      }, 700);
    });

    for (const type of ['pointerup', 'pointerleave', 'pointercancel'])
    {
      button.addEventListener (type, () => clearTimeout (timer));
    }

    button.addEventListener ('click', () =>
    {
      if (!long)
      {
        changed (getScore ().increment ());
      }
    });
  }

  // --------------------------------------------------------
  // Chrono
  // --------------------------------------------------------
  const chrono = {
    duration: DEFAULT_TIME * 1000,
    left:     DEFAULT_TIME * 1000,
    end:      0,
    timer:    null,

    pad (n, size) {return String (n).padStart (size, '0');},

    display ()
    {
      const total = Math.ceil (this.left / 1000);

      setSegments ($('min-sec'), `${this.pad (Math.floor (total / 60), 2)}:${this.pad (total % 60, 2)}`);
      setSegments ($('ms'), this.pad (Math.floor (this.left % 1000), 3));
      $('progress-bar').style.width = `${100 - (100 * this.left / this.duration)}%`;
    },

    notify (value, state_name)
    {
      const message = new Message ('SmartPoule::Timer');

      message.set ('value', value);
      if (state_name)
      {
        message.set ('state', state_name);
      }
      send ('PouleRepeater', message);
    },

    setState (name)
    {
      $('duration-panel').classList.toggle ('hidden', name === 'RUNNING');
      this.notify (Math.floor (this.left / 1000), name);
    },

    toggle ()
    {
      navigator.vibrate?.(300);

      if (this.timer === null)
      {
        this.end   = Date.now () + this.left;
        this.timer = setInterval (() => this.tick (), 80);
        this.setState ('RUNNING');
      }
      else
      {
        this.stop ();
        this.setState ('STOPPED');
      }
    },

    tick ()
    {
      this.left = Math.max (0, this.end - Date.now ());
      this.display ();

      if (this.left === 0)
      {
        this.stop ();
        navigator.vibrate?.(300);
        this.setState ('OVER');
      }
    },

    stop ()
    {
      clearInterval (this.timer);
      this.timer = null;
    },

    reset (seconds)
    {
      this.stop ();
      this.duration = seconds * 1000;
      this.left     = this.duration;
      this.display ();
      this.notify (seconds);
    }
  };

  // --------------------------------------------------------
  // Onglets et cartons
  // --------------------------------------------------------
  function showTab (id)
  {
    for (const tab of document.querySelectorAll ('.tab'))
    {
      tab.classList.toggle ('active', tab.id === id);
    }
    for (const button of document.querySelectorAll ('#tabs button'))
    {
      button.classList.toggle ('active', button.dataset.tab === id);
    }

    if (id === 'tab-bouts')
    {
      renderBouts ();
      refreshRound ();
      document.querySelector ('#bout-list .selected')?.scrollIntoView ({block: 'center'});
    }
    else if (id !== 'tab-connection')
    {
      stopScanner ();
    }
  }

  // --------------------------------------------------------
  let wake_lock = null;

  async function keepAwake ()
  {
    try
    {
      if (navigator.wakeLock && !document.hidden)
      {
        wake_lock = await navigator.wakeLock.request ('screen');
      }
    }
    catch (e)
    {
      wake_lock = null;
    }
  }

  // --------------------------------------------------------
  // QR codes
  // --------------------------------------------------------
  let scan_stream = null;
  let scan_active = false;

  function setStatus (text)
  {
    $('status').textContent = text;
  }

  // --------------------------------------------------------
  function renderBrokers ()
  {
    for (const name of Object.keys (state.brokers))
    {
      const broker = state.brokers[name];
      const row    = document.querySelector (`.broker[data-broker="${name}"]`);

      row.querySelector ('.user').textContent = broker ? `${broker.name}` : 'Non connecté';
      showAuthorizeLink (name);
    }
  }

  // --------------------------------------------------------
  async function handleQrCode (contents)
  {
    const qr = parseQrCode (contents);

    if (!qr)
    {
      setStatus ('QR code non reconnu');
      return;
    }

    if (qr.kind === 'sheet')
    {
      if (!state.brokers.BellePoule)
      {
        setStatus ('Scannez d\'abord le QR code de connexion à BellePoule');
        return;
      }

      const message = new Message ('SmartPoule::ScoreSheetCall');

      message.set ('competition', qr.competition);
      message.set ('stage',       qr.stage);
      message.set ('batch',       qr.batch);
      if (qr.bout !== undefined)
      {
        message.set ('bout', qr.bout);
      }

      setStatus ('Feuille de match demandée...');
      send ('BellePoule', message);
      return;
    }

    const notes = [];

    if (qr.wifi)
    {
      notes.push (`Wi-Fi à rejoindre manuellement : ${qr.wifi.network} (mot de passe : ${qr.wifi.passphrase})`);
    }

    if (qr.user)
    {
      const {host, port, name, ref, key} = qr.user;
      const broker_name = (name === 'Piste') ? 'PouleRepeater' : 'BellePoule';

      // BellePoule héberge cette page : son adresse (éventuellement en .local) est celle de la page,
      // plus fiable que l'adresse IP encodée dans le QR code.
      const served = location.protocol.startsWith ('http') && (broker_name === 'BellePoule');
      // Une page HTTPS ne peut joindre qu'un PouleRepeater en HTTPS (contenu mixte)
      const scheme = (location.protocol === 'https:') ? 'https' : 'http';
      const url    = served ? location.origin : `${scheme}://${host}:${port}`;

      if (name === 'Administrator')
      {
        notes.push ('Les QR codes administrateur ne sont pas pris en charge.');
      }
      else
      {
        state.brokers[broker_name] = {url, ref, key, name: (name === 'Piste') ? `${name} ${ref}` : name};
        save ();
        renderBrokers ();
        notes.push (`Connecté à ${broker_name} (${url})`);
        handshake (broker_name);
      }
    }

    setStatus (notes.join ('\n'));
  }

  // --------------------------------------------------------
  function decodeImageData (image_data)
  {
    const code = jsQR (image_data.data, image_data.width, image_data.height);

    return code ? code.data : null;
  }

  // --------------------------------------------------------
  async function startScanner (expected)
  {
    if (!navigator.mediaDevices?.getUserMedia)
    {
      showTab ('tab-connection');
      setStatus ('Caméra bloquée par le navigateur sur une connexion non sécurisée.');
      return;
    }

    try
    {
      scan_stream = await navigator.mediaDevices.getUserMedia ({video: {facingMode: 'environment'}});
    }
    catch (e)
    {
      showTab ('tab-connection');
      setStatus ('Accès à la caméra refusé');
      return;
    }

    const video    = $('video');
    const canvas   = document.createElement ('canvas');
    const context  = canvas.getContext ('2d', {willReadFrequently: true});
    const detector = ('BarcodeDetector' in window) ? new BarcodeDetector ({formats: ['qr_code']}) : null;

    video.srcObject = scan_stream;
    await video.play ();
    $('scan-message').textContent = '';
    $('scanner').hidden = false;
    scan_active         = true;

    const scan = async () =>
    {
      if (!scan_active)
      {
        return;
      }

      let contents = null;

      if (video.videoWidth)
      {
        if (detector)
        {
          const codes = await detector.detect (video).catch (() => []);

          contents = codes.length ? codes[0].rawValue : null;
        }
        else
        {
          canvas.width  = video.videoWidth;
          canvas.height = video.videoHeight;
          context.drawImage (video, 0, 0);
          contents = decodeImageData (context.getImageData (0, 0, canvas.width, canvas.height));
        }
      }

      if (contents)
      {
        const qr   = parseQrCode (contents);
        const kind = qr ? qr.kind : null;

        if (kind && (kind === 'sheet') !== (expected === 'sheet'))
        {
          $('scan-message').textContent = (expected === 'sheet')
                                        ? 'Ce QR code est un QR code de connexion. Scannez une feuille de match.'
                                        : 'Ce QR code est une feuille de match. Scannez un QR code de connexion.';
          setTimeout (scan, 300);
          return;
        }
        stopScanner ();
        handleQrCode (contents);
      }
      else
      {
        setTimeout (scan, 150);
      }
    };

    scan ();
  }

  // --------------------------------------------------------
  function stopScanner ()
  {
    scan_active = false;

    if (scan_stream)
    {
      scan_stream.getTracks ().forEach (t => t.stop ());
      scan_stream = null;
    }
    $('scanner').hidden = true;
  }

  // --------------------------------------------------------
  // Initialisation
  // --------------------------------------------------------
  function init ()
  {
    load ();
    renderBrokers ();
    renderScore ();
    chrono.display ();

    bindLamp ('red-lamp',   () => currentBout ().scoreA);
    bindLamp ('green-lamp', () => currentBout ().scoreB);

    $('red-minus').addEventListener     ('click', () => changed (currentBout ().scoreA.decrement ()));
    $('green-minus').addEventListener   ('click', () => changed (currentBout ().scoreB.decrement ()));
    $('red-victory').addEventListener   ('click', () => changed (currentBout ().scoreA.toggleStatus ()));
    $('green-victory').addEventListener ('click', () => changed (currentBout ().scoreB.toggleStatus ()));

    $('chrono-time').addEventListener ('click', () => chrono.toggle ());
    $('reset1').addEventListener      ('click', () => chrono.reset (60));
    $('reset3').addEventListener      ('click', () => chrono.reset (3 * 60));

    $('close-round').addEventListener ('click', closeRound);

    for (const button of document.querySelectorAll ('#tabs button'))
    {
      button.addEventListener ('click', () => showTab (button.dataset.tab));
    }

    for (const card of document.querySelectorAll ('.card'))
    {
      card.addEventListener ('click', () =>
      {
        $('big-card').style.background = card.dataset.color;
        $('big-card').hidden           = false;
      });
    }
    $('big-card').addEventListener ('click', () => {$('big-card').hidden = true;});

    $('scan').addEventListener        ('click', () => startScanner ('connection'));
    $('scan-bouts').addEventListener  ('click', () => startScanner ('sheet'));
    $('scan-cancel').addEventListener ('click', stopScanner);

    // Barre d'espace ou touches de volume (si exposées) = chrono
    document.addEventListener ('keyup', (e) =>
    {
      if ((e.code === 'Space') && $('tab-score').classList.contains ('active'))
      {
        e.preventDefault ();
        chrono.toggle ();
      }
    });

    document.addEventListener ('visibilitychange', () => { if (!document.hidden) { refreshRound (); retryPouleRepeater (); } });
    document.addEventListener ('visibilitychange', keepAwake);
    keepAwake ();

    if (!window.isSecureContext)
    {
      setStatus ('Connexion non sécurisée : la caméra est bloquée par le navigateur.');
    }

    chrono.notify (DEFAULT_TIME);
    openSocket ();
    setInterval (() => { if (!document.hidden) { openSocket (); } }, RECONNECT_PERIOD);
  }

  init ();
})();
