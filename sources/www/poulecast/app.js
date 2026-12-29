'use strict';

const REFRESH_MS    = 5000;
const TV_SCROLL_PX  = 1;
const TV_PAUSE_MS   = 6000;
const WEAPONS       = { E: 'Épée', F: 'Fleuret', S: 'Sabre' };
const GENDERS       = { M: 'Hommes', F: 'Dames' };
const metaCache     = new Map();

const el = {
  title:   document.getElementById('title'),
  tabs:    document.getElementById('tabs'),
  content: document.getElementById('content'),
  filter:  document.getElementById('filter'),
  tv:      document.getElementById('tv'),
  theme:   document.getElementById('theme'),
};

let route      = { file: null, view: null };
let lastRaw    = null;
let model      = null;
let tvTimer    = null;
let tvPausedAt = 0;

// ---------------------------------------------------------------- utilitaires
function h(tag, attrs, ...children) {
  const node = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs || {})) {
    if (v === null || v === undefined || v === false) continue;
    if (k === 'class')      node.className = v;
    else if (k === 'text')  node.textContent = v;
    else if (k.startsWith('on')) node.addEventListener(k.slice(2), v);
    else                    node.setAttribute(k, v === true ? '' : v);
  }
  for (const c of children.flat(Infinity)) {
    if (c === null || c === undefined || c === false) continue;
    node.append(c.nodeType ? c : document.createTextNode(String(c)));
  }
  return node;
}

const clean = s => (s || '').replace(/\u00a0/g, ' ').trim();
const num   = (s, d = 0) => { const n = parseInt(s, 10); return Number.isNaN(n) ? d : n; };
const kids  = (node, tag) => Array.from(node.children).filter(c => c.tagName === tag);

function timeOf(node) {
  const heure = node.getAttribute('Heure');
  if (heure) return heure;
  const m = /\d{1,2}:\d{2}/.exec(node.getAttribute('Date') || '');
  return m ? m[0] : '';
}

function flag(nation) {
  if (!nation) return null;
  const img = h('img', { class: 'flag', src: `flags/${encodeURIComponent(nation)}.svg`, alt: nation, title: nation, loading: 'lazy' });
  img.addEventListener('error', () => img.remove());
  return img;
}

function titleOf(root) {
  return clean(root.getAttribute('TitreLong')) || 'Compétition';
}

function describe(root) {
  return [WEAPONS[root.getAttribute('Arme')], GENDERS[root.getAttribute('Sexe')], root.getAttribute('Categorie')]
    .filter(Boolean);
}

async function fetchText(url) {
  const r = await fetch(url, { cache: 'no-store' });
  if (!r.ok) throw new Error(`${url}: HTTP ${r.status}`);
  return r.text();
}

const cotcotUrl = file => 'cotcot/' + file.split('/').map(encodeURIComponent).join('/');

// ---------------------------------------------------------------- modèle
function parseCotcot(text) {
  const doc = new DOMParser().parseFromString(text, 'application/xml');
  const root = doc.documentElement;
  if (!root || root.tagName === 'parsererror' || doc.querySelector('parsererror')) {
    throw new Error('Fichier cotcot invalide');
  }

  const fencers = new Map();
  for (const t of root.querySelectorAll(':scope > Tireurs > Tireur')) {
    fencers.set(t.getAttribute('ID'), {
      id:         t.getAttribute('ID'),
      nom:        clean(t.getAttribute('Nom')),
      prenom:     clean(t.getAttribute('Prenom')),
      club:       clean(t.getAttribute('Club')),
      ligue:      clean(t.getAttribute('Ligue')),
      nation:     clean(t.getAttribute('Nation')),
      ranking:    num(t.getAttribute('Ranking'), 0),
      classement: num(t.getAttribute('Classement'), 0),
      statut:     t.getAttribute('Statut') || '',
    });
  }

  const phases = root.querySelector(':scope > Phases');
  const list   = phases ? Array.from(phases.children) : [];
  const views  = [{ key: 'inscrits', label: 'Inscrits' }];

  for (const p of list) {
    const id = p.getAttribute('PhaseID');
    if (p.tagName === 'TourDePoules') {
      views.push({ key: `poules-${id}`,  label: 'Poules',            phase: p, kind: 'poules' });
      views.push({ key: `clapou-${id}`,  label: 'Classement poules', phase: p, kind: 'clapou' });
    } else if (p.tagName === 'PhaseDeTableaux') {
      views.push({ key: `tableau-${id}`, label: 'Tableau',           phase: p, kind: 'tableau' });
    } else if (p.tagName === 'ClassementGeneral') {
      views.push({ key: `classement-${id}`, label: 'Classement final', phase: p, kind: 'classement' });
    }
  }

  const current = phases ? phases.getAttribute('PhaseEnCours') : null;
  const active  = views.find(v => v.phase && v.phase.getAttribute('PhaseID') === current && v.kind !== 'clapou');
  return { root, fencers, views, defaultView: (active || views[0]).key };
}

function fencerName(f) {
  return f ? h('span', { class: 'nom' }, f.nom, ' ', h('span', { style: 'font-weight:400' }, f.prenom)) : '—';
}

// ---------------------------------------------------------------- vues
function viewInscrits(m) {
  const rows = Array.from(m.fencers.values())
    .sort((a, b) => a.nom.localeCompare(b.nom) || a.prenom.localeCompare(b.prenom));
  const present = rows.filter(f => f.statut !== 'F').length;

  return [
    h('div', { class: 'toolbar' }, `${present} présents sur ${rows.length} inscrits`),
    h('div', { class: 'card scroll' }, h('table', {},
      h('thead', {}, h('tr', {}, ['Nom', 'Club', 'Ligue', 'Nation'].map(t => h('th', { text: t })), h('th', { class: 'num', text: 'Class.' }))),
      h('tbody', {}, rows.map(f =>
        h('tr', { class: f.statut === 'F' ? 'out' : '', 'data-q': searchKey(f) },
          h('td', {}, fencerName(f)),
          h('td', { text: f.club }),
          h('td', { text: f.ligue }),
          h('td', {}, flag(f.nation), f.nation),
          h('td', { class: 'num', text: f.ranking || '' })))))),
  ];
}

const searchKey = f => `${f.nom} ${f.prenom} ${f.club} ${f.ligue} ${f.nation}`.toLowerCase();

function scoreCell(entry) {
  if (!entry) return '';
  const { score, statut } = entry;
  if (statut === 'V') return h('span', { class: 'win',  text: 'V' + (score === null ? '' : score) });
  if (statut === 'D') return h('span', { class: 'lose', text: score === null ? 'D' : score });
  if (statut === 'A' || statut === 'E') return h('span', { class: 'lose', text: statut });
  return score === null ? '' : String(score);
}

function viewPoules(m, view) {
  const poules = kids(view.phase, 'Poule');
  if (!poules.length) return h('div', { class: 'empty', text: 'Les poules ne sont pas encore constituées.' });

  return h('div', { class: 'poules' }, poules.map(poule => {
    const members = kids(poule, 'Tireur').sort((a, b) => num(a.getAttribute('NoDansLaPoule')) - num(b.getAttribute('NoDansLaPoule')));
    const results = new Map();
    for (const match of kids(poule, 'Match')) {
      const sides = kids(match, 'Tireur');
      if (sides.length !== 2) continue;
      const data = sides.map(s => ({
        ref:    s.getAttribute('REF'),
        score:  s.hasAttribute('Score') ? num(s.getAttribute('Score')) : null,
        statut: s.getAttribute('Statut'),
      }));
      results.set(`${data[0].ref}|${data[1].ref}`, data[0]);
      results.set(`${data[1].ref}|${data[0].ref}`, data[1]);
    }

    const referees = refereeNames(m, poule);

    const piste = poule.getAttribute('Piste');
    const heure = timeOf(poule);

    return h('div', { class: 'card poule' },
      h('h3', {}, `Poule ${poule.getAttribute('ID')}`,
        h('small', {}, [piste && `Piste ${piste}`, heure].filter(Boolean).join(' · '))),
      h('div', { class: 'scroll' }, h('table', {},
        h('thead', {}, h('tr', {},
          h('th', { class: 'num', text: '#' }), h('th', { text: 'Tireur' }),
          members.map(t => h('th', { class: 'num', text: t.getAttribute('NoDansLaPoule') })),
          ['V/M', 'Ind', 'TD', 'Rg'].map(t => h('th', { class: 'num', text: t }))),),
        h('tbody', {}, members.map(t => {
          const ref = t.getAttribute('REF');
          const v = num(t.getAttribute('NbVictoires'));
          const td = num(t.getAttribute('TD'));
          const tr = num(t.getAttribute('TR'));
          const played = Array.from(results.keys()).filter(k => k.startsWith(ref + '|')).length;
          return h('tr', {},
            h('td', { class: 'num', text: t.getAttribute('NoDansLaPoule') }),
            h('td', {}, flag(m.fencers.get(ref)?.nation), fencerName(m.fencers.get(ref))),
            members.map(o => {
              const oref = o.getAttribute('REF');
              return oref === ref
                ? h('td', { class: 'cell self' })
                : h('td', { class: 'cell' }, scoreCell(results.get(`${ref}|${oref}`)));
            }),
            h('td', { class: 'num', text: played ? `${v}/${played}` : '' }),
            h('td', { class: 'num', text: played ? td - tr : '' }),
            h('td', { class: 'num', text: played ? td : '' }),
            h('td', { class: 'num rank', text: played ? t.getAttribute('RangPoule') : '' }));
        })))),
      referees.length ? h('div', { class: 'ref' }, 'Arbitre : ', referees.join(', ')) : null);
  }));
}

function poulesStandings(m, phase) {
  const rows = [];
  for (const poule of kids(phase, 'Poule')) {
    for (const t of kids(poule, 'Tireur')) {
      const matches = num(t.getAttribute('NbMatches'));
      const results = kids(poule, 'Match').filter(x => kids(x, 'Tireur').some(s => s.getAttribute('REF') === t.getAttribute('REF') && s.hasAttribute('Score'))).length;
      const v  = num(t.getAttribute('NbVictoires'));
      const td = num(t.getAttribute('TD'));
      const tr = num(t.getAttribute('TR'));
      rows.push({
        ref: t.getAttribute('REF'), poule: poule.getAttribute('ID'),
        v, played: results, matches, td, indice: td - tr,
        ratio: results ? v / results : 0,
      });
    }
  }
  const initial = new Map(kids(phase, 'Tireur').map(t => [t.getAttribute('REF'), num(t.getAttribute('RangInitial'), 99999)]));
  const statut  = new Map(kids(phase, 'Tireur').map(t => [t.getAttribute('REF'), t.getAttribute('Statut')]));

  rows.sort((a, b) => b.ratio - a.ratio || b.indice - a.indice || b.td - a.td || (initial.get(a.ref) - initial.get(b.ref)));
  rows.forEach((r, i) => {
    const prev = rows[i - 1];
    const tie  = prev && prev.ratio === r.ratio && prev.indice === r.indice && prev.td === r.td;
    r.rank   = tie ? prev.rank : i + 1;
    r.statut = statut.get(r.ref);
  });
  return rows;
}

function viewClapou(m, view) {
  const rows = poulesStandings(m, view.phase);
  if (!rows.length) return h('div', { class: 'empty', text: 'Pas encore de classement.' });

  return h('div', { class: 'card scroll' }, h('table', {},
    h('thead', {}, h('tr', {},
      h('th', { class: 'num', text: 'Rang' }), h('th', { text: 'Tireur' }), h('th', { text: 'Club' }),
      h('th', { class: 'num', text: 'Poule' }), h('th', { class: 'num', text: 'V/M' }),
      h('th', { class: 'num', text: 'Ind' }), h('th', { class: 'num', text: 'TD' }))),
    h('tbody', {}, rows.map(r => {
      const f = m.fencers.get(r.ref);
      const out = r.statut === 'A' || r.statut === 'E';
      return h('tr', { class: out ? 'out' : '', 'data-q': f ? searchKey(f) : '' },
        h('td', { class: 'num rank', text: r.rank }),
        h('td', {}, flag(f?.nation), fencerName(f), out ? h('span', { class: 'badge', text: r.statut }) : null),
        h('td', { text: f?.club || '' }),
        h('td', { class: 'num', text: r.poule }),
        h('td', { class: 'num', text: r.played ? `${(r.ratio).toFixed(2)}` : '' }),
        h('td', { class: 'num', text: r.played ? (r.indice > 0 ? '+' + r.indice : r.indice) : '' }),
        h('td', { class: 'num', text: r.played ? r.td : '' }));
    }))));
}

function refereeNames(m, node) {
  return kids(node, 'Arbitre').map(a => {
    const r = m.root.querySelector(`:scope > Arbitres > Arbitre[ID="${CSS.escape(a.getAttribute('REF'))}"]`);
    return r ? `${clean(r.getAttribute('Nom'))} ${clean(r.getAttribute('Prenom'))}` : null;
  }).filter(Boolean);
}

function matchNode(m, match) {
  const sides   = kids(match, 'Tireur');
  const scored  = sides.some(s => s.hasAttribute('Score'));
  const winner  = sides.find(s => s.getAttribute('Statut') === 'V');
  const slot = s => {
    if (!s) return h('div', { class: 'side tbd' }, h('span', { text: 'À déterminer' }));
    const f = m.fencers.get(s.getAttribute('REF'));
    const isWinner = winner === s;
    return h('div', { class: 'side' + (isWinner ? ' winner' : '') },
      h('span', {}, flag(f?.nation), f ? `${f.nom} ${f.prenom}` : '?'),
      h('span', { class: 'score', text: scored && sides.length === 2 && s.hasAttribute('Score') ? s.getAttribute('Score') : '' }));
  };
  const info = [match.getAttribute('Piste') && `Piste ${match.getAttribute('Piste')}`, timeOf(match)].filter(Boolean).join(' · ');
  const referees = refereeNames(m, match);
  return h('div', { class: 'match' }, slot(sides[0]), slot(sides[1]),
    info ? h('div', { class: 'info', text: info }) : null,
    referees.length ? h('div', { class: 'info', text: `Arbitre : ${referees.join(', ')}` }) : null);
}

function viewTableau(m, view) {
  const suites = kids(view.phase, 'SuiteDeTableaux');
  if (!suites.length) return h('div', { class: 'empty', text: 'Le tableau n\'est pas encore constitué.' });

  const sizes = Array.from(new Set(suites.flatMap(s => kids(s, 'Tableau').map(t => num(t.getAttribute('Taille')))))).sort((a, b) => b - a);
  const hasFencers = t => kids(t, 'Match').some(x => kids(x, 'Tireur').length);
  const firstFilled = sizes.find(size => suites.some(s => kids(s, 'Tableau').some(t => num(t.getAttribute('Taille')) === size && hasFencers(t))));
  const from = num(new URLSearchParams(location.hash.split('?')[1] || '').get('from'), firstFilled || sizes[0]);

  const select = h('select', { onchange: e => setParam('from', e.target.value) },
    sizes.map(s => h('option', { value: s, selected: s === from, text: s === 2 ? 'Finale' : `Tableau de ${s}` })));

  return [
    h('div', { class: 'toolbar' }, 'Afficher à partir du : ', select),
    suites.map(suite => h('section', { class: 'suite' },
      suites.length > 1 ? h('h3', { text: clean(suite.getAttribute('Titre')) }) : null,
      h('div', { class: 'bracket' }, kids(suite, 'Tableau')
        .filter(t => num(t.getAttribute('Taille')) <= from)
        .map(t => h('div', { class: 'round' },
          h('h4', { text: clean(t.getAttribute('Titre')) }),
          h('div', { class: 'matches' }, kids(t, 'Match').map(x => matchNode(m, x)))))))),
  ];
}

function viewClassement(m) {
  const rows = Array.from(m.fencers.values()).filter(f => f.classement > 0)
    .sort((a, b) => a.classement - b.classement || a.nom.localeCompare(b.nom));
  if (!rows.length) return h('div', { class: 'empty', text: 'Le classement final n\'est pas encore établi.' });

  return h('div', { class: 'card scroll' }, h('table', {},
    h('thead', {}, h('tr', {}, h('th', { class: 'num', text: 'Rang' }), ['Tireur', 'Club', 'Ligue'].map(t => h('th', { text: t })))),
    h('tbody', {}, rows.map(f => h('tr', { 'data-q': searchKey(f) },
      h('td', { class: `num rank r${f.classement}`, text: f.classement }),
      h('td', {}, flag(f.nation), fencerName(f)),
      h('td', { text: f.club }),
      h('td', { text: f.ligue }))))));
}

const RENDERERS = {
  inscrits: viewInscrits, poules: viewPoules, clapou: viewClapou,
  tableau: viewTableau, classement: viewClassement,
};

// ---------------------------------------------------------------- liste des compétitions
async function competitionMeta(entry) {
  const key = `${entry.file}|${entry.mtime}`;
  if (!metaCache.has(key)) {
    metaCache.set(key, fetchText(cotcotUrl(entry.file)).then(text => {
      const m = parseCotcot(text);
      return {
        title: titleOf(m.root),
        tags:  describe(m.root),
        date:  m.root.getAttribute('Date') || '',
        place: clean(m.root.getAttribute('Lieu')),
        color: m.root.getAttribute('Couleur'),
        fencers: m.fencers.size,
        step:  (m.views.find(v => v.key === m.defaultView) || {}).label,
      };
    }).catch(() => ({ title: entry.file, tags: [], date: '', place: '', fencers: 0 })));
  }
  return metaCache.get(key);
}

async function renderList(raw) {
  const list = JSON.parse(raw).sort((a, b) => b.mtime - a.mtime);
  el.title.textContent = '';
  el.tabs.replaceChildren();
  el.filter.hidden = true;
  applyCompetitionColor(null);

  if (!list.length) {
    el.content.replaceChildren(h('div', { class: 'empty', text: 'Aucune compétition disponible pour le moment.' }));
    return;
  }

  const metas = await Promise.all(list.map(competitionMeta));
  el.content.replaceChildren(h('div', { class: 'grid' }, list.map((entry, i) => {
    const meta = metas[i];
    return h('a', { class: 'comp', href: `#/c/${encodeURIComponent(entry.file)}`, style: meta.color ? `border-left-color:${meta.color}` : null },
      h('h3', { text: meta.title }),
      h('div', {}, meta.tags.map(t => h('span', { class: 'badge', text: t }))),
      h('div', { class: 'meta', text: [meta.date, meta.place, meta.fencers && `${meta.fencers} tireurs`, meta.step].filter(Boolean).join(' · ') }));
  })));
}

// ---------------------------------------------------------------- compétition
function applyCompetitionColor(color) {
  const root = document.documentElement.style;
  const m = /^#([0-9a-f]{6})$/i.exec(color || '');
  if (!m) {
    root.removeProperty('--accent');
    root.removeProperty('--accent-text');
    return;
  }
  const [r, g, b] = [0, 2, 4].map(i => parseInt(m[1].substr(i, 2), 16));
  const luminance = (0.299 * r + 0.587 * g + 0.114 * b) / 255;
  root.setProperty('--accent', color);
  root.setProperty('--accent-text', luminance > 0.6 ? '#000000' : '#ffffff');
}

function renderCompetition(raw) {
  model = parseCotcot(raw);
  applyCompetitionColor(model.root.getAttribute('Couleur'));
  const view = model.views.find(v => v.key === route.view) || model.views.find(v => v.key === model.defaultView);

  el.title.textContent = `${titleOf(model.root)} — ${describe(model.root).join(' · ')}`;
  const query = location.hash.includes('?') ? '?' + location.hash.split('?')[1] : '';
  el.tabs.replaceChildren(...model.views.map(v =>
    h('a', { href: `#/c/${encodeURIComponent(route.file)}/${v.key}${query}`, class: v === view ? 'active' : '', text: v.label })));

  const kind = view.kind || 'inscrits';
  const body = RENDERERS[kind](model, view);
  el.filter.hidden = !['inscrits', 'clapou', 'classement'].includes(kind);
  el.content.replaceChildren(...[body].flat(Infinity));
  applyFilter();
  route.resolvedView = view.key;
}

function applyFilter() {
  const q = el.filter.value.trim().toLowerCase();
  for (const tr of el.content.querySelectorAll('tr[data-q]')) {
    tr.hidden = q !== '' && !tr.dataset.q.includes(q);
  }
}

// ---------------------------------------------------------------- routage
function parseHash() {
  const [path, query] = location.hash.replace(/^#/, '').split('?');
  const parts = path.split('/').filter(Boolean);
  const params = new URLSearchParams(query || '');
  return { file: parts[0] === 'c' && parts[1] ? decodeURIComponent(parts[1]) : null, view: parts[2] || null, params };
}

function setParam(key, value) {
  const [path, query] = location.hash.split('?');
  const params = new URLSearchParams(query || '');
  params.set(key, value);
  location.hash = `${path}?${params}`;
}

async function refresh(force) {
  try {
    const url = route.file ? cotcotUrl(route.file) : 'api/competitions';
    const raw = await fetchText(url);
    if (!force && raw === lastRaw) return;
    lastRaw = raw;

    const y = window.scrollY;
    if (route.file) renderCompetition(raw); else await renderList(raw);
    window.scrollTo(0, y);
  } catch (e) {
    el.content.replaceChildren(h('div', { class: 'error', text: e.message }));
    lastRaw = null;
  }
}

function onRoute() {
  const { file, view, params } = parseHash();
  const fileChanged = file !== route.file;
  route = { file, view };
  document.body.classList.toggle('tv', params.get('tv') === '1');
  el.tv.classList.toggle('on', params.get('tv') === '1');
  if (fileChanged) el.filter.value = '';
  startTv(params.get('tv') === '1');
  refresh(true);
}

// ---------------------------------------------------------------- mode grand écran
function startTv(on) {
  clearInterval(tvTimer);
  tvTimer = null;
  if (!on) return;

  let direction = 1;
  tvPausedAt = Date.now();
  tvTimer = setInterval(() => {
    if (Date.now() - tvPausedAt < TV_PAUSE_MS) return;

    const max = document.documentElement.scrollHeight - window.innerHeight;
    const y   = window.scrollY + direction * TV_SCROLL_PX;
    window.scrollTo(0, y);

    if (direction > 0 && window.scrollY >= max - 1) {
      direction = -1;
      tvPausedAt = Date.now();
    } else if (direction < 0 && window.scrollY <= 0) {
      direction = 1;
      tvPausedAt = Date.now();
    }
  }, 30);
}

// ---------------------------------------------------------------- initialisation
function applyTheme(theme) {
  document.documentElement.dataset.theme = theme;
  localStorage.setItem('theme', theme);
}

applyTheme(localStorage.getItem('theme') ||
  (matchMedia('(prefers-color-scheme: dark)').matches ? 'dark' : 'light'));

el.theme.addEventListener('click', () =>
  applyTheme(document.documentElement.dataset.theme === 'dark' ? 'light' : 'dark'));
el.tv.addEventListener('click', () => {
  const [path, query] = location.hash.split('?');
  const params = new URLSearchParams(query || '');
  if (params.get('tv') === '1') params.delete('tv'); else params.set('tv', '1');
  location.hash = `${path || '#/'}${params.toString() ? '?' + params : ''}`;
});
el.filter.addEventListener('input', applyFilter);

window.addEventListener('hashchange', onRoute);
setInterval(() => refresh(false), REFRESH_MS);
onRoute();
