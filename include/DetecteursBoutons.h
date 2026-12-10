/*
 * Fichier : DetecteursBoutons.h
 * Auteur  : [à compléter]
 * Role    : Capteurs - les 8 boutons de detection de la maquette (PB0 a PB7) :
 *           4 vehicules + 4 pietons. Chaque bouton passe par une bascule 74LS279
 *           qui memorise l'appui ; il faut ensuite la remettre a zero avec PC7.
 *           Cette classe lit les boutons, evite les repetitions et compte les appuis.
 */
#pragma once
#include <Arduino.h>

class DetecteursBoutons {
 public:
  static constexpr uint8_t NB_BOUTONS = 8;

  void begin();
  // Lit les 8 boutons. Ajoute les nouveaux appuis a 'demandes' et retourne leur masque.
  uint8_t lire(uint8_t& demandes);
  void reinitialiser();                              // apres un conflit / une reinitialisation
  void copierCompteurs(uint32_t sortie[NB_BOUTONS]) const;   // statistiques (amelioration)

 private:
  static constexpr uint8_t ECHANTILLONS_RELACHE = 5;
  uint8_t _boutonsBloques = 0;
  uint8_t _compteursRelache[NB_BOUTONS] = {};
  uint32_t _nbAppuis[NB_BOUTONS] = {};
};
