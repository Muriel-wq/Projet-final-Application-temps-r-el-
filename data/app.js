// Lit /api/etat toutes les 500 ms et actualise la vue de l'intersection.
// feux[] = [Ouest, Est, Nord/Sud] ; pietons[] = [Ouest, Nord, Est, Sud].
const NOMS_BOUTONS = ['Véhicule O (gauche)', 'Véhicule N', 'Véhicule E (gauche)', 'Véhicule S',
                      'Piéton O', 'Piéton N', 'Piéton E', 'Piéton S'];
const MODES = { NORMAL: 'Normal', URGENCE: "Véhicule d'urgence", CONFLIT: 'Conflit : tout rouge',
                DEFAUT_WATCHDOG: 'Défaut Watchdog' };
const CODE = { r: 1, j: 2, v: 3, f: 4 };
const DUREES = [6000, 1000, 15000, 3000, 1000, 12000, 3000, 1000];
const SEGMENTS_CHIFFRES = {
  '0': 'abcdef',
  '1': 'bc',
  '2': 'abged',
  '3': 'abgcd',
  '4': 'fgbc',
  '5': 'afgcd',
  '6': 'afgecd',
  '7': 'abc',
  '8': 'abcdefg',
  '9': 'abfgcd',
  '-': 'g'
};
const DEMO = location.protocol === 'file:' || new URLSearchParams(location.search).has('demo');
let enDemo = DEMO;
const DEBUT = Date.now();

const NS = 'http://www.w3.org/2000/svg';
function el(nom, attrs, parent) {
  const e = document.createElementNS(NS, nom);
  for (const k in attrs) e.setAttribute(k, attrs[k]);
  parent.appendChild(e);
  return e;
}

function dessinerFeu(cx, cy, axe, lampes, vertical) {
  const g = el('g', {}, document.getElementById('feux'));
  const w = vertical ? 22 : lampes.length * 18 + 4;
  const h = vertical ? lampes.length * 18 + 4 : 22;
  el('rect', { class: 'boitier', x: cx - w / 2, y: cy - h / 2, width: w, height: h, rx: 6 }, g);
  lampes.forEach((c, i) => {
    const x = vertical ? cx : cx - (lampes.length - 1) * 9 + i * 18;
    const y = vertical ? cy - (lampes.length - 1) * 9 + i * 18 : cy;
    el('circle', { class: 'lampe ' + c, 'data-axe': axe, 'data-c': c, cx: x, cy: y, r: 7 }, g);
    if (c === 'f') el('text', { class: 'fleche', x, y }, g).textContent = '↰';
  });
}

dessinerFeu(70, 266, 0, ['f', 'r', 'j', 'v'], false);
dessinerFeu(330, 134, 1, ['f', 'r', 'j', 'v'], false);
dessinerFeu(134, 80, 2, ['r', 'j', 'v'], true);
dessinerFeu(266, 320, 2, ['r', 'j', 'v'], true);

function preparerMinuterieSegments(afficheur) {
  for (let chiffre = 0; chiffre < 2; chiffre++) {
    const conteneur = document.createElement('span');
    conteneur.className = 'chiffre-segments';
    for (const segment of 'abcdefg') {
      const led = document.createElement('span');
      led.className = 'segment';
      led.dataset.segment = segment;
      conteneur.appendChild(led);
    }
    afficheur.appendChild(conteneur);
  }
}

function afficherSecondesSegments(afficheur, secondes) {
  const texte = secondes === null
    ? '--'
    : String(Math.max(0, Math.min(99, secondes))).padStart(2, '0');
  afficheur.querySelectorAll('.chiffre-segments').forEach((chiffre, index) => {
    const allumes = SEGMENTS_CHIFFRES[texte[index]];
    chiffre.querySelectorAll('.segment').forEach(segment => {
      segment.classList.toggle('allume', allumes.includes(segment.dataset.segment));
    });
  });
}

document.querySelectorAll('[data-timer]').forEach(afficheur => {
  preparerMinuterieSegments(afficheur);
  afficherSecondesSegments(afficheur, null);
});

const PH = [
  ['Gauche protégé Ouest/Est', [4, 4, 1], 0, 0],
  ['Tout rouge', [1, 1, 1], 0, 0],
  ['Vert Ouest/Est', [3, 3, 1], 1, 0],
  ['Jaune Ouest/Est', [2, 2, 1], 2, 0],
  ['Tout rouge', [1, 1, 1], 0, 0],
  ['Vert Nord/Sud', [1, 1, 3], 0, 1],
  ['Jaune Nord/Sud', [1, 1, 2], 0, 2],
  ['Tout rouge', [1, 1, 1], 0, 0]
];

function simuler() {
  let t = Date.now() % DUREES.reduce((a, b) => a + b);
  let i = 0;
  while (t >= DUREES[i]) t -= DUREES[i++];
  const [phase, feux, eo, ns] = PH[i];
  const pietonVert = mode => mode === 1 ||
    (mode === 2 && Math.floor(t / 250) % 2 === 0) ? 1 : 0;
  return {
    duree: Date.now() - DEBUT,
    mode: 'NORMAL',
    phase,
    index: i,
    reste: DUREES[i] - t,
    demandes: 0,
    feux,
    pietons: [pietonVert(eo), pietonVert(ns), pietonVert(eo), pietonVert(ns)],
    compteurs: [0, 0, 0, 0, 0, 0, 0, 0]
  };
}

function afficher(s) {
  document.querySelectorAll('[data-axe]').forEach(l =>
    l.classList.toggle('on', s.feux[l.dataset.axe] === CODE[l.dataset.c]));
  document.querySelectorAll('[data-pieton]').forEach(p => {
    const i = Number(p.dataset.pieton);
    const marche = s.pietons[i] === 1;
    p.classList.toggle('marche', marche);
    p.classList.toggle('demande', !marche && ((s.demandes >> (4 + i)) & 1) === 1);
  });

  const mode = document.getElementById('mode');
  mode.textContent = MODES[s.mode] || s.mode;
  mode.className = 'badge ' + s.mode;
  document.getElementById('phase').textContent =
    'Phase : ' + s.phase + ' · temps restant : ' + (s.reste / 1000).toFixed(1) + ' s';
  document.querySelectorAll('[data-timer]').forEach(timer => {
    const pieton = Number(timer.dataset.timer);
    const axeOuestEst = pieton === 0 || pieton === 2;
    const marche = axeOuestEst
      ? s.feux[0] === CODE.v && s.feux[1] === CODE.v
      : s.feux[2] === CODE.v;
    const finPassage = axeOuestEst
      ? s.feux[0] === CODE.j && s.feux[1] === CODE.j
      : s.feux[2] === CODE.j;
    const demandeEnAttente = ((s.demandes >> (4 + pieton)) & 1) === 1;
    const etatTimer = timer.parentElement.querySelector('.etat-timer');
    const nomTraverse = timer.parentElement.querySelector('span').textContent;
    if (marche || finPassage) {
      const secondes = Math.ceil(Math.max(0, s.reste) / 1000);
      timer.dataset.etat = marche ? 'marche' : 'fin';
      timer.setAttribute('aria-label',
        `${nomTraverse} : ${marche ? 'marche' : 'fin du passage'}, ${secondes} secondes`);
      etatTimer.textContent = marche ? 'Marche' : 'Fin du passage';
      afficherSecondesSegments(timer, secondes);
    } else {
      timer.dataset.etat = 'attente';
      timer.setAttribute('aria-label',
        `${nomTraverse} : ${demandeEnAttente ? 'demande en attente' : 'en attente'}`);
      etatTimer.textContent = demandeEnAttente ? 'Demande en attente' : 'En attente';
      afficherSecondesSegments(timer, null);
    }
  });
  const total = DUREES[s.index] || s.reste || 1;
  document.getElementById('barre').style.width =
    Math.min(100, Math.max(0, 100 - s.reste / total * 100)) + '%';
  const attente = NOMS_BOUTONS.filter((n, i) => (s.demandes >> i) & 1);
  document.getElementById('attente').textContent =
    'Boutons en attente : ' + (attente.length ? attente.join(', ') : 'aucun');
  document.getElementById('stats').innerHTML = s.compteurs.map((c, i) =>
    `<div class="stat">${NOMS_BOUTONS[i]}<strong>${c}</strong></div>`).join('');
  document.getElementById('duree').textContent =
    (enDemo ? 'Mode démo (ESP32 non joint) · ' : '') +
    'En marche depuis ' + Math.round(s.duree / 1000) + ' s';
}

async function rafraichir() {
  let etat = null;
  if (!DEMO) {
    try {
      const response = await fetch('/api/etat', { cache: 'no-store' });
      if (!response.ok) throw new Error('HTTP ' + response.status);
      etat = await response.json();
    } catch (e) {
      etat = null;
    }
  }
  enDemo = etat === null;
  afficher(etat || simuler());
}

document.querySelectorAll('button[data-api]').forEach(b =>
  b.addEventListener('click', async () => {
    const feedback = document.getElementById('commande');
    if (enDemo) {
      feedback.textContent = "Mode démo : commande non envoyée à l'ESP32.";
      return;
    }
    try {
      const response = await fetch('/api/' + b.dataset.api, { method: 'POST' });
      if (!response.ok) throw new Error('HTTP ' + response.status);
      feedback.textContent = 'Commande envoyée : ' + b.textContent.trim();
    } catch (e) {
      feedback.textContent = 'Commande non envoyée : connexion ou serveur indisponible.';
    }
  }));

rafraichir();
setInterval(rafraichir, 500);
