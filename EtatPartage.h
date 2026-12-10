/*
 * Fichier : EtatPartage.h
 * Auteur  : [à compléter]
 * Role    : Etat de l'intersection partage entre la tache de l'intersection (qui ecrit)
 *           et le serveur web (qui lit). Protege par un MUTEX (protection de ressource).
 */
#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "Types.h"

struct EtatSysteme {
  uint8_t feux[3];            // EtatFeu : Ouest, Est, Nord/Sud
  bool pietons[4];            // vert allume : Ouest, Nord, Est, Sud
  const char* phase;
  uint8_t indexPhase;
  ModeFonctionnement mode;
  uint32_t resteMs;           // temps restant dans la phase (minuterie)
  uint8_t demandes;           // boutons appuyes en attente (PB0..PB7)
  uint32_t compteurs[8];      // nombre d'appuis par bouton (statistiques)
  bool defaut;                // watchdog logiciel declenche
};

class EtatPartage {
 public:
  bool begin();
  bool publier(const EtatSysteme& e);
  bool definirDefaut(bool defaut);
  bool lire(EtatSysteme& copie);

 private:
  SemaphoreHandle_t _mutex = nullptr;
  EtatSysteme _etat = {};
};
