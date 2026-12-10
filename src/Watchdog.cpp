/*
 * Fichier : Watchdog.cpp
 * Auteur  : [à compléter]
 */
#include "Watchdog.h"
#include <esp_task_wdt.h>

bool Watchdog::begin(uint32_t delaiMaterielS) {
  _materielActif = esp_task_wdt_init(delaiMaterielS, true) == ESP_OK;
  return _materielActif;
}

void Watchdog::declarer(uint32_t delaiMs) {
  _delaiMs = delaiMs;
  _dernierBattement = millis();
}

bool Watchdog::abonnerTacheCourante() {
  _dernierBattement = millis();
  if (!_materielActif) return false;
  const esp_err_t resultat = esp_task_wdt_add(nullptr);
  return resultat == ESP_OK ||
      (resultat == ESP_ERR_INVALID_ARG &&
       esp_task_wdt_status(nullptr) == ESP_OK);
}

bool Watchdog::battre() {
  _dernierBattement = millis();
  if (!_materielActif) return false;
  return esp_task_wdt_reset() == ESP_OK;
}

bool Watchdog::enRetard() const {
  return (millis() - _dernierBattement) > _delaiMs;
}

bool Watchdog::abonnerSuperviseur() {
  if (!_materielActif) return false;
  const esp_err_t resultat = esp_task_wdt_add(nullptr);
  return resultat == ESP_OK ||
      (resultat == ESP_ERR_INVALID_ARG &&
       esp_task_wdt_status(nullptr) == ESP_OK);
}

bool Watchdog::battreSuperviseur() {
  if (!_materielActif) return false;
  return esp_task_wdt_reset() == ESP_OK;
}
