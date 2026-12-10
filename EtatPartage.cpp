/*
 * Fichier : EtatPartage.cpp
 * Auteur  : [à compléter]
 */
#include "EtatPartage.h"

bool EtatPartage::begin() {
  _mutex = xSemaphoreCreateMutex();
  if (_mutex == nullptr) {
    Serial.println("[ETAT] ERREUR: creation du mutex impossible.");
    return false;
  }
  _etat = {};
  _etat.phase = "-";
  _etat.mode = ModeFonctionnement::NORMAL;
  return true;
}

bool EtatPartage::publier(const EtatSysteme& e) {
  if (_mutex == nullptr ||
      xSemaphoreTake(_mutex, pdMS_TO_TICKS(20)) != pdTRUE) {
    return false;
  }
  const bool defaut = _etat.defaut || e.defaut;
  _etat = e;
  _etat.defaut = defaut;
  xSemaphoreGive(_mutex);
  return true;
}

bool EtatPartage::definirDefaut(bool defaut) {
  if (_mutex == nullptr ||
      xSemaphoreTake(_mutex, pdMS_TO_TICKS(20)) != pdTRUE) {
    return false;
  }
  _etat.defaut = defaut;
  if (defaut) {
    _etat.mode = ModeFonctionnement::DEFAUT_WATCHDOG;
  } else if (_etat.mode == ModeFonctionnement::DEFAUT_WATCHDOG) {
    _etat.mode = ModeFonctionnement::NORMAL;
  }
  xSemaphoreGive(_mutex);
  return true;
}

bool EtatPartage::lire(EtatSysteme& copie) {
  if (_mutex == nullptr ||
      xSemaphoreTake(_mutex, pdMS_TO_TICKS(50)) != pdTRUE) {
    return false;
  }
  copie = _etat;
  xSemaphoreGive(_mutex);
  return true;
}
