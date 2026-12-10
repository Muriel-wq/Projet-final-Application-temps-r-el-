/*
 * Fichier : config.h
 * Auteur  : [TON NOM]
 * Role    : Constantes de duree et de configuration FreeRTOS.
 */
#pragma once
#include <stdint.h>

// ---------- Durees de la sequence (ms) ----------
constexpr uint32_t DUREE_TOUT_ROUGE_MS   = 1000;   // exige par l'enonce
constexpr uint32_t DUREE_GAUCHE_OE_MS    = 6000;   // virage a gauche protege Ouest/Est
constexpr uint32_t DUREE_VERT_OE_MS      = 15000;
constexpr uint32_t DUREE_VERT_NS_MS       = 12000;
constexpr uint32_t DUREE_JAUNE_MS        = 3000;
constexpr uint32_t PERIODE_CLIGNOTE_MS   = 250;    // clignotement vert pieton
constexpr uint32_t DELAI_REDUCTION_DEMANDE_MS = 1000;
constexpr uint32_t PERIODE_SONDAGE_BOUTONS_MS = 10;
constexpr uint32_t DUREE_VERT_DEMANDE_PIETON_MS = 1500;
constexpr uint32_t WDT_LOGICIEL_MS = 3000;
constexpr uint32_t WDT_MATERIEL_S = 15;
constexpr uint32_t WDT_BLOCAGE_SIM_MS = 5000;
constexpr uint32_t PERIODE_SUPERVISION_MS = 100;
constexpr uint32_t FREQUENCE_BUZZER_PIETON_HZ = 2200;
constexpr uint32_t PERIODE_BIP_PIETON_MS = 1000;
constexpr uint32_t DUREE_BIP_PIETON_MS = 150;
constexpr uint32_t PERIODE_BIP_PIETON_CLIGNOTANT_MS = 250;
constexpr uint32_t DUREE_BIP_PIETON_CLIGNOTANT_MS = 100;

// ---------- FreeRTOS ----------
constexpr uint8_t  TAILLE_FILE_MESSAGES  = 24;
constexpr uint32_t PILE_TACHE_OCTETS     = 4096;
constexpr uint8_t  PRIORITE_INTERSECTION = 2;
constexpr uint8_t  PRIORITE_MONITEUR     = 1;
constexpr uint8_t  COEUR_INTERSECTION    = 1;
constexpr uint8_t  COEUR_MONITEUR        = 0;