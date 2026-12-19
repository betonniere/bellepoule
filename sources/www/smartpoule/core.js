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

// Logique métier sans dépendance au DOM (portage de Score, Bout, Message, Cryptor...)
const SmartPouleCore = (() =>
{
  const WEAPONS    = {S: 'Sabre', E: 'Epée', F: 'Fleuret', X: 'Educ'};
  const GENDERS    = {M: 'Masculin', F: 'Féminin', FM: 'Mixte'};
  const CATEGORIES = {S: 'Senior', VET: 'Vétéran', V1: 'Vétéran 1', V2: 'Vétéran 2',
                      V3: 'Vétéran 3', V4: 'Vétéran 4', V34: 'Vétéran 3+4'};

  // --------------------------------------------------------
  class Score
  {
    constructor (max_value)
    {
      this.max      = max_value;
      this.value    = 0;
      this.victory  = false;
      this.concurent = null;
    }

    setConcurent (other)
    {
      this.concurent       = other;
      other.concurent      = this;
    }

    toggleStatus ()
    {
      if (this.value < this.max)
      {
        if (!this.victory)
        {
          if ((this.concurent.value < this.max) && (this.concurent.value <= this.value))
          {
            this.victory           = true;
            this.concurent.victory = false;
            return true;
          }
        }
        else
        {
          this.victory = false;
          return true;
        }
      }
      return false;
    }

    increment ()
    {
      if (this.value < this.max)
      {
        if ((this.value < this.max - 1) || (this.concurent.value < this.max))
        {
          this.value++;

          if (this.value === this.max)
          {
            this.victory           = true;
            this.concurent.victory = false;
          }
          else
          {
            this.victory = false;
            if (this.concurent.value <= this.value)
            {
              this.concurent.victory = false;
            }
          }
          return true;
        }
      }
      return false;
    }

    decrement ()
    {
      if (this.value > 0)
      {
        this.value--;
        this.victory = false;
        return true;
      }
      return false;
    }

    reset ()
    {
      this.value   = 0;
      this.victory = false;
    }

    get status () {return this.victory ? 'V' : 'D';}
    get image  () {return (this.victory ? 'V' : '') + this.value;}
  }

  // --------------------------------------------------------
  class Bout
  {
    constructor (competition, stage, batch, id, max_score, ref_a, ref_b)
    {
      this.competition = competition;
      this.stage       = stage;
      this.batch       = batch;
      this.id          = id;
      this.refA        = ref_a;
      this.refB        = ref_b;
      this.scoreA      = new Score (max_score);
      this.scoreB      = new Score (max_score);
      this.inTable     = false;
      this.sheet       = null;

      this.scoreB.setConcurent (this.scoreA);
    }

    get fencerA () {return this.competition.fencers[this.refA] || NULL_FENCER;}
    get fencerB () {return this.competition.fencers[this.refB] || NULL_FENCER;}

    get isOver ()
    {
      return this.scoreA.victory !== this.scoreB.victory;
    }

    get isStarted ()
    {
      return (this.scoreA.value > 0) || (this.scoreB.value > 0);
    }

    // Résultat d'une feuille BellePoule ({a, b} avec {score, status}).
    // BellePoule ne publie un score que pour un match terminé (statut V ou D) :
    // sans résultat, un match terminé localement est remis à zéro, un match en cours est conservé.
    applyResult (sheet)
    {
      if (!sheet)
      {
        return;
      }

      const was_over = this.isOver;
      const finished = ['a', 'b'].some (side => ['V', 'D'].includes (sheet[side].status));

      for (const [side, score] of [['a', this.scoreA], ['b', this.scoreB]])
      {
        if (finished)
        {
          score.value   = sheet[side].score;
          score.victory = (sheet[side].status === 'V');
        }
        else if (was_over)
        {
          score.value   = 0;
          score.victory = false;
        }
      }
    }

    get xml ()
    {
      return '<?xml version="1.0" encoding="UTF-8"?>'
           + '<Match>'
           + `<Tireur REF="${this.refA}" Score="${this.scoreA.value}" Statut="${this.scoreA.status}"/>`
           + `<Tireur REF="${this.refB}" Score="${this.scoreB.value}" Statut="${this.scoreB.status}"/>`
           + '</Match>';
    }
  }

  const NULL_FENCER = {name: '', firstname: ''};

  // --------------------------------------------------------
  function competitionTitle (competition)
  {
    return [WEAPONS[competition.weapon]       || competition.weapon,
            GENDERS[competition.gender]       || competition.gender,
            CATEGORIES[competition.category]  || competition.category].join (' ');
  }

  // --------------------------------------------------------
  // Construit un tour (poules ou tableaux) à partir du XML d'une feuille de match.
  // `Parser` est DOMParser dans un navigateur.
  function parseSheet (message, Parser)
  {
    const xml = message.get ('xml');

    if (!xml)
    {
      return null;
    }

    const doc = new Parser ().parseFromString (xml.replace (/\\[ntr]/g, ''), 'application/xml');
    const root = doc.documentElement;

    if (!root || (root.nodeName !== 'CompetitionIndividuelle') || doc.getElementsByTagName ('parsererror').length)
    {
      return null;
    }

    const competition = {
      id:       message.get ('competition'),
      color:    root.getAttribute ('Couleur')   || '#83A67F',
      gender:   root.getAttribute ('Sexe')      || 'M',
      category: root.getAttribute ('Categorie') || 'M',
      weapon:   root.getAttribute ('Arme')      || 'S',
      fencers:  {}
    };

    for (const fencer of root.querySelectorAll ('Tireurs > Tireur'))
    {
      const id   = fencer.getAttribute ('ID');
      const name = fencer.getAttribute ('Nom');

      if (id && name)
      {
        competition.fencers[id] = {name: name, firstname: fencer.getAttribute ('Prenom') || ''};
      }
    }

    const round_node = root.querySelector ('TourDePoules, PhaseDeTableaux');

    if (!round_node)
    {
      return null;
    }

    const max_score = parseInt (round_node.getAttribute ('ScoreMax') || '45', 10);
    const bouts     = [];
    let   title     = '';

    const readRefs = (match) =>
    {
      const refs = [];

      for (const child of match.children)
      {
        if (child.nodeName === 'Tireur')
        {
          refs.push (child.getAttribute ('REF'));
        }
      }
      return refs;
    };

    const readSheet = (match) =>
    {
      const results = [];

      for (const child of match.children)
      {
        if (child.nodeName === 'Tireur')
        {
          results.push ({score:  parseInt (child.getAttribute ('Score'), 10) || 0,
                         status: child.getAttribute ('Statut') || ''});
        }
      }
      return results.length === 2 ? {a: results[0], b: results[1]} : null;
    };

    const makeBout = (batch, id, match, in_table) =>
    {
      const refs = readRefs (match);
      const bout = new Bout (competition, message.get ('stage'), batch, id, max_score, refs[0], refs[1]);

      bout.inTable = in_table;
      bout.sheet   = readSheet (match);
      bout.applyResult (bout.sheet);
      return bout;
    };

    for (const pool of round_node.querySelectorAll ('Poule'))
    {
      const pool_id = pool.getAttribute ('ID');

      title += 'Poule' + (pool_id ? ' ' + pool_id : '');

      if (pool_id)
      {
        for (const match of pool.querySelectorAll ('Match'))
        {
          bouts.push (makeBout (pool_id, match.getAttribute ('ID') || '', match, false));
        }
      }
    }

    for (const suite of round_node.querySelectorAll ('SuiteDeTableaux'))
    {
      const suite_id    = suite.getAttribute ('ID');
      const table_count = parseInt (suite.getAttribute ('NbDeTableaux'), 10);

      title = suite.getAttribute ('Titre') || '';

      for (const table of suite.querySelectorAll ('Tableau'))
      {
        const size = parseInt (table.getAttribute ('Taille'), 10);
        let prefix = '';

        title += ' ' + (table.getAttribute ('Titre') || '');

        for (let id = 0, current = 1 << table_count; id < table_count; id++, current >>= 1)
        {
          if (current === size)
          {
            prefix = id + ':';
            break;
          }
        }

        if (suite_id)
        {
          for (const match of table.querySelectorAll ('Match'))
          {
            const id = prefix + (parseInt (match.getAttribute ('ID'), 10) - 1);

            bouts.push (makeBout (suite_id, id, match, true));
          }
        }
      }
    }

    return {competition, title: title.trim (), bouts};
  }

  // --------------------------------------------------------
  // Format "[Header]\nk=v...\n\n[Body]\nk=v..." partagé avec BellePoule
  class Message
  {
    constructor (name)
    {
      this.header = {};
      this.body   = {};

      if (name)
      {
        this.header.name    = name;
        this.header.netid   = String (Math.floor (Math.random () * 4294967296) - 2147483648);
        this.header.fitness = '1';
      }
    }

    static parse (text)
    {
      const message = new Message ();
      let   section = null;

      for (const line of text.split ('\n'))
      {
        if (line.length === 0)
        {
          continue;
        }

        if (line.startsWith ('[Header]'))
        {
          section = message.header;
        }
        else if (line.startsWith ('[Body]'))
        {
          section = message.body;
        }
        else if (section)
        {
          const sep = line.indexOf ('=');

          if (sep > 0)
          {
            section[line.substring (0, sep)] = line.substring (sep + 1);
          }
        }
      }

      return message;
    }

    is  (name)       {return this.header.name === name;}
    get (key)        {return this.body[key];}
    set (key, value) {this.body[key] = String (value);}

    get parcel ()
    {
      const lines = ['[Header]'];

      for (const [k, v] of Object.entries (this.header))
      {
        lines.push (`${k}=${v}`);
      }

      lines.push ('', '[Body]');

      for (const [k, v] of Object.entries (this.body))
      {
        lines.push (`${k}=${v}`);
      }

      return lines.join ('\n');
    }
  }

  // --------------------------------------------------------
  // AES-256-CBC / PKCS7 / base64, compatible avec Net::Cryptor de BellePoule
  // WebCrypto n'existe que dans un contexte sécurisé : servie en http par BellePoule,
  // la page se rabat sur aes-js.
  const Cryptor =
  {
    async encrypt (key_text, text)
    {
      const iv    = crypto.getRandomValues (new Uint8Array (16));
      const bytes = new TextEncoder ().encode (text);
      let   cipher;

      if (globalThis.crypto.subtle)
      {
        const key = await this.importKey (key_text);

        cipher = new Uint8Array (await crypto.subtle.encrypt ({name: 'AES-CBC', iv}, key, bytes));
      }
      else
      {
        const cbc = new aesjs.ModeOfOperation.cbc (new TextEncoder ().encode (key_text), iv);

        cipher = cbc.encrypt (aesjs.padding.pkcs7.pad (bytes));
      }

      return {iv: toBase64 (iv), cipher: toBase64 (cipher)};
    },

    async decrypt (key_text, cipher_b64, iv_b64)
    {
      const iv     = fromBase64 (iv_b64);
      const cipher = fromBase64 (cipher_b64);
      let   plain;

      if (globalThis.crypto.subtle)
      {
        const key = await this.importKey (key_text);

        plain = new Uint8Array (await crypto.subtle.decrypt ({name: 'AES-CBC', iv}, key, cipher));
      }
      else
      {
        const cbc = new aesjs.ModeOfOperation.cbc (new TextEncoder ().encode (key_text), iv);

        plain = aesjs.padding.pkcs7.strip (cbc.decrypt (cipher));
      }

      // BellePoule chiffre aussi le zéro terminal
      return new TextDecoder ().decode (plain).replace (/\0+$/, '').trim ();
    },

    importKey (key_text)
    {
      return crypto.subtle.importKey ('raw',
                                      new TextEncoder ().encode (key_text),
                                      'AES-CBC',
                                      false,
                                      ['encrypt', 'decrypt']);
    }
  };

  // --------------------------------------------------------
  function toBase64 (bytes)
  {
    let binary = '';

    for (const b of bytes)
    {
      binary += String.fromCharCode (b);
    }
    return btoa (binary);
  }

  // --------------------------------------------------------
  function fromBase64 (text)
  {
    return Uint8Array.from (atob (text.trim ()), c => c.charCodeAt (0));
  }

  // --------------------------------------------------------
  // Décode le contenu d'un QR code. Retourne {kind: ...} ou null.
  function parseQrCode (contents)
  {
    // Feuille de match papier: #<compétition hex>/<étape hex>.<lot>[.<match>]
    if (contents.startsWith ('#'))
    {
      const path = contents.substring (1).split (/[/.]/);

      if (path.length >= 3)
      {
        return {kind:        'sheet',
                competition: parseInt (path[0], 16),
                stage:       parseInt (path[1], 16),
                batch:       path[2],
                bout:        path[3]};
      }
      return null;
    }

    // [ssid-chiffrement-mot de passe]hôte:port-nom-ref-clé (le bloc Wi-Fi est facultatif).
    // L'hôte peut être une adresse IP ou un nom (ex: mon-pc.local).
    const match = contents.match (/^(?:\[(.*)\])?([^:\s\]]+):(\d+)-(.*)-(\d+)-([^-]+)$/);

    if (!match)
    {
      return null;
    }

    const [, wifi, host, port, name, ref, key] = match;
    const result = {kind: 'connection', user: {host, port: parseInt (port, 10), name, ref, key}};

    if (wifi)
    {
      const [network, encryption, ...rest] = wifi.split ('-');

      result.wifi = {network, encryption, passphrase: rest[rest.length - 1]};
    }

    return result;
  }

  return {Score, Bout, Message, Cryptor, parseSheet, parseQrCode, competitionTitle};
})();

if (typeof module !== 'undefined')
{
  module.exports = SmartPouleCore;
}
