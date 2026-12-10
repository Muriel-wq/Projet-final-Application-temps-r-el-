/*
 * Fichier : BoutonInterruption.h
 * Auteur  : [à compléter]
 * Role    : Capteur - bouton gere par INTERRUPTION. L'ISR envoie une notification
 *           FreeRTOS a la tache cible (conflit, reinitialisation, urgence).
 */
#pragma once
#include <Arduino.h>
#include "Types.h"

class BoutonInterruption {
 public:
  // 'cible' pointe vers la variable TaskHandle_t (la tache peut etre creee plus tard)
  BoutonInterruption(uint8_t broche, TaskHandle_t* cible, uint32_t bitsNotif,
                     uint32_t antiRebondMs = 250);
  bool begin();

 private:
  static void IRAM_ATTR isr(void* arg);

  uint8_t _pin;
  TaskHandle_t* _cible;
  uint32_t _bits;
  TickType_t _antiRebond;
  volatile TickType_t _dernierTick;
  volatile bool _aRecu;
};
