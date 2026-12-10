/*
 * Fichier : FeuPieton.cpp
 */
#include "FeuPieton.h"

FeuPieton::FeuPieton(uint8_t pin)
    : _pin(pin), _etat(EtatPieton::ARRET), _vertAllume(false) {}

void FeuPieton::begin() {
  pinMode(_pin, OUTPUT);
  digitalWrite(_pin, LOW);
  _etat = EtatPieton::ARRET;
  _vertAllume = false;
}

void FeuPieton::setEtat(EtatPieton etat) {
  _etat = etat;

  switch (etat) {
    case EtatPieton::MARCHE:
      _vertAllume = true;
      digitalWrite(_pin, HIGH);
      break;

    case EtatPieton::CLIGNOTE:
      if (!_vertAllume) {
        _vertAllume = true;
        digitalWrite(_pin, HIGH);
      }
      break;

    case EtatPieton::ARRET:
    default:
      _vertAllume = false;
      digitalWrite(_pin, LOW);
      break;
  }
}

EtatPieton FeuPieton::getEtat() const {
  return _etat;
}

void FeuPieton::actualiser() {
  if (_etat == EtatPieton::CLIGNOTE) {
    _vertAllume = !_vertAllume;
    digitalWrite(_pin, _vertAllume ? HIGH : LOW);
  }
}