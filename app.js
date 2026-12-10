// Page de demonstration - lit /api/etat toutes les 500 ms
// Etats des feux envoyes par l'ESP32 : 0 = eteint, 1 = rouge, 2 = jaune, 3 = vert, 4 = fleche verte (rouge eteint)
const NOMS_PIETONS = ['Piéton ouest', 'Piéton nord', 'Piéton est', 'Piéton sud'];
const NOMS_BOUTONS = ['Véhicule O (gauche)', 'Véhicule N', 'Véhicule E (gauche)', 'Véhicule S',
                      'Piéton O', 'Piéton N', 'Piéton E', 'Piéton S'];
const MODES = { NORMAL: 'Normal', URGENCE: "Véhicule d'urgence", CONFLIT: 'Conflit : tout rouge',
                DEFAUT_WATCHDOG: 'Défaut watchdog' };

const led = (couleur, allume) => `<span class="led ${couleur} ${allume ? 'on' : ''}"></span>`;

function axe(titre, etat, avecFleche) {
  const fleche = avecFleche ? led('v', etat === 4) : '';
  return `<div class="axe"><b>${titre}</b><div class="leds">${fleche}${led('r', etat === 1)}${led('j', etat === 2)}${led('v', etat === 3)}</div></div>`;
}

async function rafraichir() {
  try {
    const s = await (await fetch('/api/etat', { cache: 'no-store' })).json();

    document.getElementById('axes').innerHTML =
      axe('Ouest', s.feux[0], true) + axe('Est', s.feux[1], true) + axe('Nord / Sud', s.feux[2], false);
    document.getElementById('pietons').innerHTML =
      s.pietons.map((v, i) => `<span>${NOMS_PIETONS[i]} ${led('v', v === 1)}</span>`).join('');

    const mode = document.getElementById('mode');
    mode.textContent = MODES[s.mode] || s.mode;
    mode.className = 'badge ' + s.mode;

    document.getElementById('phase').textContent =
      'Phase : ' + s.phase + ' · temps restant : ' + (s.reste / 1000).toFixed(1) + ' s';   // minuterie
    const attente = NOMS_BOUTONS.filter((n, i) => (s.demandes >> i) & 1);
    document.getElementById('attente').textContent =
      'Boutons en attente : ' + (attente.length ? attente.join(', ') : 'aucun');

    document.getElementById('stats').innerHTML = s.compteurs.map((c, i) =>
      `<div class="stat">${NOMS_BOUTONS[i]}<strong>${c}</strong></div>`).join('');
    document.getElementById('duree').textContent = 'En marche depuis ' + Math.round(s.duree / 1000) + ' s';
  } catch (e) {
    document.getElementById('duree').textContent = 'Connexion perdue…';
  }
}

document.querySelectorAll('button[data-api]').forEach(b =>
  b.addEventListener('click', async () => {
    const feedback = document.getElementById('commande');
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
