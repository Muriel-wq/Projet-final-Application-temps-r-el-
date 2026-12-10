/*
 * Fichier : ChienDeGarde.h
 * Auteur  : [à compléter]
 * Role    : Watchdog (chien de garde) a deux niveaux :
 *   1) logiciel : la tache de l'intersection "bat" regulierement ; la tache moniteur
 *      detecte un retard de plus de WDT_LOGICIEL_MS et passe en mode securite ;
 *   2) materiel : TWDT de l'ESP32 -> redemarrage si la tache reste bloquee.
 */
#pragma once
#include <Arduino.h>

class ChienDeGarde {
 public:
  bool begin(uint32_t delaiMaterielS);
  void declarer(uint32_t delaiMs);        // a appeler avant de creer la tache surveillee
  bool abonnerTacheCourante();            // appele PAR la tache surveillee
  bool battre();                          // "je suis vivante"
  bool enRetard() const;
  bool abonnerSuperviseur();              // appele par la tache moniteur
  bool battreSuperviseur();

 private:
  volatile uint32_t _dernierBattement = 0;
  uint32_t _delaiMs = 0;
  bool _materielActif = false;
};
