/*
 * Fichier : BoutonInterruption.cpp
 * Auteur  : [à compléter]
 */
#include "BoutonInterruption.h"

BoutonInterruption::BoutonInterruption(uint8_t broche, TaskHandle_t* cible,
                                       uint32_t bitsNotif, uint32_t antiRebondMs)
    : _pin(broche), _cible(cible), _bits(bitsNotif),
      _antiRebond(pdMS_TO_TICKS(antiRebondMs)), _dernierTick(0),
      _aRecu(false) {}

bool BoutonInterruption::begin() {
  const int interruption = digitalPinToInterrupt(_pin);
  if (interruption == NOT_AN_INTERRUPT) {
    return false;
  }
  pinMode(_pin, INPUT_PULLUP);
  attachInterruptArg(interruption, isr, this, FALLING);
  return true;
}

// Code execute lors de l'interruption : il doit etre tres court.
void IRAM_ATTR BoutonInterruption::isr(void* arg) {
  BoutonInterruption* self = static_cast<BoutonInterruption*>(arg);
  const TickType_t maintenant = xTaskGetTickCountFromISR();
  if (self->_aRecu &&
      (maintenant - self->_dernierTick) < self->_antiRebond) {
    return;
  }
  self->_aRecu = true;
  self->_dernierTick = maintenant;

  if (self->_cible == nullptr) return;
  TaskHandle_t tache = *(self->_cible);
  if (tache == nullptr) return;
  BaseType_t reveil = pdFALSE;
  xTaskNotifyFromISR(tache, self->_bits, eSetBits, &reveil);
  if (reveil) portYIELD_FROM_ISR();
}
