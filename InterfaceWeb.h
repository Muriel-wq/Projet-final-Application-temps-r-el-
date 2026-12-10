/*
 * Fichier : InterfaceWeb.h
 * Auteur  : [à compléter]
 * Role    : Serveur web (point d'acces Wi-Fi). Le HTML, le CSS et le JavaScript sont
 *           dans le dossier data/ (LittleFS). Le JavaScript lit /api/etat toutes les 500 ms.
 */
#pragma once
#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include "EtatPartage.h"

class InterfaceWeb {
 public:
  InterfaceWeb(EtatPartage& etat, TaskHandle_t* tacheIntersection)
      : _serveur(80), _etat(etat), _tache(tacheIntersection) {}
  bool begin();

 private:
  bool etatJson(String& json);
  bool notifier(uint32_t bits);

  AsyncWebServer _serveur;
  EtatPartage& _etat;
  TaskHandle_t* _tache;
};
