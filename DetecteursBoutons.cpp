/*
 * Fichier : DetecteursBoutons.cpp
 * Auteur  : [à compléter]
 */
#include "DetecteursBoutons.h"
#include "pins.h"

static const uint8_t BROCHES[DetecteursBoutons::NB_BOUTONS] = {
  PIN_BOUTON_VEH_OUEST, PIN_BOUTON_VEH_NORD,
  PIN_BOUTON_VEH_EST, PIN_BOUTON_VEH_SUD,
  PIN_BOUTON_PIET_OUEST, PIN_BOUTON_PIET_NORD,
  PIN_BOUTON_PIET_EST, PIN_BOUTON_PIET_SUD
};

void DetecteursBoutons::begin() {
  for (uint8_t i = 0; i < NB_BOUTONS; ++i) {
    pinMode(BROCHES[i], INPUT_PULLDOWN);
  }
  pinMode(PIN_RESET_BASCULE, OUTPUT);
  digitalWrite(PIN_RESET_BASCULE, HIGH);
}

uint8_t DetecteursBoutons::lire(uint8_t& demandes) {
  uint8_t etatsCourants = 0;
  for (uint8_t i = 0; i < NB_BOUTONS; ++i) {
    if (digitalRead(BROCHES[i]) == HIGH) {
      etatsCourants |= static_cast<uint8_t>(1U << i);
    }
  }

  // Un appui n'est compte qu'une fois, tant que le bouton n'est pas relache
  const uint8_t nouveaux = etatsCourants & static_cast<uint8_t>(~_boutonsBloques);
  if (nouveaux != 0) {
    demandes |= nouveaux;
    _boutonsBloques |= nouveaux;
    for (uint8_t i = 0; i < NB_BOUTONS; ++i) {
      if (nouveaux & (1U << i)) ++_nbAppuis[i];
    }
  }

  bool entreeActive = false;
  for (uint8_t i = 0; i < NB_BOUTONS; ++i) {
    const uint8_t masque = static_cast<uint8_t>(1U << i);
    if ((etatsCourants & masque) != 0) {
      entreeActive = true;
      _compteursRelache[i] = 0;
    } else if ((_boutonsBloques & masque) != 0) {
      if (_compteursRelache[i] < ECHANTILLONS_RELACHE) ++_compteursRelache[i];
      if (_compteursRelache[i] >= ECHANTILLONS_RELACHE) {
        _boutonsBloques &= static_cast<uint8_t>(~masque);
        _compteursRelache[i] = 0;
      }
    }
  }

  if (entreeActive) {                       // remise a zero des bascules 74LS279 (actif bas)
    digitalWrite(PIN_RESET_BASCULE, LOW);
    delayMicroseconds(1000);
    digitalWrite(PIN_RESET_BASCULE, HIGH);
  }
  return nouveaux;
}

void DetecteursBoutons::reinitialiser() {
  _boutonsBloques = 0;
  for (uint8_t i = 0; i < NB_BOUTONS; ++i) _compteursRelache[i] = 0;
}

void DetecteursBoutons::copierCompteurs(uint32_t sortie[NB_BOUTONS]) const {
  for (uint8_t i = 0; i < NB_BOUTONS; ++i) sortie[i] = _nbAppuis[i];
}
