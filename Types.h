/*
 * Fichier : types.h
 * Auteur  : [TON NOM]
 * Role    : Types communs (etats des feux).
 */
#pragma once
#include <stdint.h>

enum class EtatFeu : uint8_t {
  ETEINT,
  ROUGE,
  JAUNE,
  VERT,
  ROUGE_FLECHE    // fleche verte de virage a gauche, feu rouge eteint
};

enum class EtatPieton : uint8_t {
  ARRET,          // rouge
  MARCHE,         // vert fixe
  CLIGNOTE        // vert clignotant (fin de traversee)
};

enum class ModeFonctionnement : uint8_t {
  NORMAL,
  URGENCE,
  CONFLIT,
  DEFAUT_WATCHDOG
};

inline const char* nomMode(ModeFonctionnement mode) {
  switch (mode) {
    case ModeFonctionnement::NORMAL: return "NORMAL";
    case ModeFonctionnement::URGENCE: return "URGENCE";
    case ModeFonctionnement::CONFLIT: return "CONFLIT";
    default: return "DEFAUT_WATCHDOG";
  }
}

constexpr uint32_t NOTIF_CONFLIT = 1U << 0;
constexpr uint32_t NOTIF_REINIT = 1U << 1;
constexpr uint32_t NOTIF_URGENCE = 1U << 2;
constexpr uint32_t NOTIF_BLOCAGE_SIM = 1U << 3;
constexpr uint32_t NOTIF_WATCHDOG = 1U << 4;