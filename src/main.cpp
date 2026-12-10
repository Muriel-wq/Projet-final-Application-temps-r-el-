/*
 * Fichier : main.cpp
 * Auteur  : A completer par l'equipe
 * Role    : Point d'entree. Cree les taches FreeRTOS :
 *           - tacheIntersection (coeur 1) : deroule la sequence des feux
 *           - tacheMoniteur     (coeur 0) : recoit les changements de phase
 *                                           par une file d'attente et les affiche
 */
#include <Arduino.h>
#include <esp32-hal-ledc.h>
#include "config.h"
#include "Intersection.h"
#include "pins.h"
#include "DetecteursBoutons.h"
#include "BoutonInterruption.h"
#include "ChienDeGarde.h"
#include "EtatPartage.h"
#include "InterfaceWeb.h"
#include "Types.h"

enum class TypeMessage : uint8_t {
  DEBUT_PHASE,
  FIN_PHASE,
  APPUI_BOUTON,
  REDUCTION_PIETON,
  REDUCTION_DEMANDE
};

struct MessageMoniteur {
  TypeMessage type;
  uint8_t indexPhase;
  uint8_t masqueBoutons;
  uint32_t horodatageMs;
  uint32_t dureeMs;
  uint8_t sortiesPietons;
};

enum : uint8_t {
  PH_GAUCHE_OE = 0,
  PH_TOUT_ROUGE_1,
  PH_VERT_OE,
  PH_JAUNE_OE,
  PH_TOUT_ROUGE_2,
  PH_VERT_NS,
  PH_JAUNE_NS,
  PH_TOUT_ROUGE_3
};

static Intersection intersection;
static DetecteursBoutons detecteursBoutons;
static QueueHandle_t fileMessages = nullptr;
static TaskHandle_t handleTacheIntersection = nullptr;
static TaskHandle_t handleTacheMoniteur = nullptr;
static EtatPartage etatPartage;
static ChienDeGarde chienDeGarde;
static InterfaceWeb interfaceWeb(etatPartage, &handleTacheIntersection);
static bool watchdogMaterielActif = false;
static ModeFonctionnement modeActif = ModeFonctionnement::NORMAL;
static uint8_t phaseBuzzer = UINT8_MAX;
static uint32_t debutPhaseBuzzerMs = 0;
static bool buzzerActif = false;
static bool buzzerDisponible = false;
static constexpr uint8_t CANAL_BUZZER_LEDC = 0;

static constexpr uint8_t MASQUE_PB0 = 1U << 0;
static constexpr uint8_t MASQUE_PB1 = 1U << 1;
static constexpr uint8_t MASQUE_PB2 = 1U << 2;
static constexpr uint8_t MASQUE_PB3 = 1U << 3;
static constexpr uint8_t MASQUE_PB4 = 1U << 4;
static constexpr uint8_t MASQUE_PB5 = 1U << 5;
static constexpr uint8_t MASQUE_PB6 = 1U << 6;
static constexpr uint8_t MASQUE_PB7 = 1U << 7;

static constexpr uint8_t DEMANDES_VEH_OUEST_EST = MASQUE_PB0 | MASQUE_PB2;
static constexpr uint8_t DEMANDES_VEH_NORD_SUD = MASQUE_PB1 | MASQUE_PB3;
static constexpr uint8_t DEMANDES_PIET_OUEST_EST = MASQUE_PB4 | MASQUE_PB6;
static constexpr uint8_t DEMANDES_PIET_NORD_SUD = MASQUE_PB5 | MASQUE_PB7;
static constexpr uint8_t DEMANDES_OUEST_EST =
    DEMANDES_VEH_OUEST_EST | DEMANDES_PIET_OUEST_EST;
static constexpr uint8_t DEMANDES_NORD_SUD =
    DEMANDES_VEH_NORD_SUD | DEMANDES_PIET_NORD_SUD;

static const char* const NOMS_BOUTONS[] = {
  "PB0 (vehicule Ouest)", "PB1 (vehicule Nord)",
  "PB2 (vehicule Est)", "PB3 (vehicule Sud)",
  "PB4 (pieton Ouest)", "PB5 (pieton Nord)",
  "PB6 (pieton Est)", "PB7 (pieton Sud)"
};

static void arreterBuzzer() {
  if (buzzerDisponible) {
    ledcWriteTone(CANAL_BUZZER_LEDC, 0);
  }
  buzzerActif = false;
  phaseBuzzer = UINT8_MAX;
}

static void actualiserBuzzerPieton(uint8_t indexPhase) {
  if (!buzzerDisponible) return;
  const Phase& phase = Intersection::phase(indexPhase);
  const bool marche = phase.pietonsEstOuest == EtatPieton::MARCHE ||
      phase.pietonsNordSud == EtatPieton::MARCHE;
  const bool clignotant = phase.pietonsEstOuest == EtatPieton::CLIGNOTE ||
      phase.pietonsNordSud == EtatPieton::CLIGNOTE;
  if (!marche && !clignotant) {
    arreterBuzzer();
    return;
  }

  if (phaseBuzzer != indexPhase) {
    if (buzzerActif) ledcWriteTone(CANAL_BUZZER_LEDC, 0);
    buzzerActif = false;
    phaseBuzzer = indexPhase;
    debutPhaseBuzzerMs = millis();
  }

  const uint32_t periode = marche
      ? PERIODE_BIP_PIETON_MS
      : PERIODE_BIP_PIETON_CLIGNOTANT_MS;
  const uint32_t dureeBip = marche
      ? DUREE_BIP_PIETON_MS
      : DUREE_BIP_PIETON_CLIGNOTANT_MS;
  const bool doitSonner =
      (millis() - debutPhaseBuzzerMs) % periode < dureeBip;
  if (doitSonner && !buzzerActif) {
    ledcWriteTone(CANAL_BUZZER_LEDC, FREQUENCE_BUZZER_PIETON_HZ);
    buzzerActif = true;
  } else if (!doitSonner && buzzerActif) {
    ledcWriteTone(CANAL_BUZZER_LEDC, 0);
    buzzerActif = false;
  }
}

#if defined(PIN_BOUTON_CONFLIT)
static BoutonInterruption boutonConflit(
    PIN_BOUTON_CONFLIT, &handleTacheIntersection, NOTIF_CONFLIT);
#endif
#if defined(PIN_BOUTON_URGENCE)
static BoutonInterruption boutonUrgence(
    PIN_BOUTON_URGENCE, &handleTacheIntersection, NOTIF_URGENCE);
#endif
#if defined(PIN_BOUTON_REINIT)
static BoutonInterruption boutonReinitialisation(
    PIN_BOUTON_REINIT, &handleTacheIntersection, NOTIF_REINIT);
#endif

static void envoyerMessageMoniteur(const MessageMoniteur& message) {
  if (fileMessages == nullptr ||
      xQueueSend(fileMessages, &message, 0) != pdTRUE) {
    Serial.printf("[%lu ms] ERREUR: message moniteur perdu\n",
                  (unsigned long)millis());
  }
}

static void publierEtat(uint8_t indexPhase, uint32_t resteMs,
                        uint8_t demandes) {
  const Phase& phase = Intersection::phase(indexPhase);
  EtatSysteme etat = {};
  etat.feux[0] = static_cast<uint8_t>(phase.etatA);
  etat.feux[1] = static_cast<uint8_t>(phase.etatB);
  etat.feux[2] = static_cast<uint8_t>(phase.etatC);
  etat.pietons[0] = digitalRead(PIN_PIETON_1) == HIGH;
  etat.pietons[1] = digitalRead(PIN_PIETON_2) == HIGH;
  etat.pietons[2] = digitalRead(PIN_PIETON_3) == HIGH;
  etat.pietons[3] = digitalRead(PIN_PIETON_4) == HIGH;
  etat.phase = phase.nom;
  etat.indexPhase = indexPhase;
  etat.mode = modeActif;
  etat.resteMs = resteMs;
  etat.demandes = demandes;
  detecteursBoutons.copierCompteurs(etat.compteurs);
  if (!etatPartage.publier(etat)) {
    Serial.println("[ETAT] ERREUR: publication impossible (mutex indisponible).");
  }
}

static void publierEtatSecurite(ModeFonctionnement mode, uint8_t demandes) {
  modeActif = mode;
  arreterBuzzer();
  intersection.appliquerToutRouge();

  EtatSysteme etat = {};
  etat.feux[0] = static_cast<uint8_t>(EtatFeu::ROUGE);
  etat.feux[1] = static_cast<uint8_t>(EtatFeu::ROUGE);
  etat.feux[2] = static_cast<uint8_t>(EtatFeu::ROUGE);
  etat.phase = "Tout rouge - securite";
  etat.indexPhase = PH_TOUT_ROUGE_1;
  etat.mode = mode;
  etat.demandes = demandes;
  detecteursBoutons.copierCompteurs(etat.compteurs);
  if (!etatPartage.publier(etat)) {
    Serial.println("[ETAT] ERREUR: publication de securite impossible.");
  }
}

static bool traiterNotifications(uint8_t demandes, uint32_t notifications) {
  if ((notifications & NOTIF_WATCHDOG) != 0) {
    if (!etatPartage.definirDefaut(true)) {
      Serial.println("[ETAT] ERREUR: activation du defaut watchdog impossible.");
    }
    publierEtatSecurite(ModeFonctionnement::DEFAUT_WATCHDOG, demandes);
    Serial.println("[SECURITE] Watchdog: tout rouge, attente d'une reinitialisation.");
    return true;
  }

  if ((notifications & NOTIF_CONFLIT) != 0) {
    publierEtatSecurite(ModeFonctionnement::CONFLIT, demandes);
    Serial.println("[SECURITE] Conflit detecte: tout rouge, attente d'une reinitialisation.");
    return true;
  }

  if ((notifications & NOTIF_REINIT) != 0) {
    if (!etatPartage.definirDefaut(false)) {
      Serial.println("[ETAT] ERREUR: effacement du defaut watchdog impossible.");
    }
    detecteursBoutons.reinitialiser();
    publierEtatSecurite(ModeFonctionnement::NORMAL, demandes);
    Serial.println("[SECURITE] Reinitialisation: reprise apres une phase tout rouge.");
    return true;
  }

  if ((notifications & NOTIF_URGENCE) != 0) {
    if (modeActif == ModeFonctionnement::URGENCE) {
      publierEtatSecurite(ModeFonctionnement::NORMAL, demandes);
      Serial.println("[URGENCE] Mode termine: reprise apres une phase tout rouge.");
    } else if (modeActif == ModeFonctionnement::NORMAL) {
      publierEtatSecurite(ModeFonctionnement::URGENCE, demandes);
      Serial.println("[URGENCE] Mode active: tout rouge jusqu'a la commande OFF.");
    }
    return true;
  }

  return false;
}

static bool traiterNotificationsEnAttente(uint8_t demandes) {
  uint32_t notifications = 0;
  if (xTaskNotifyWait(0, UINT32_MAX, &notifications, 0) != pdTRUE) {
    return false;
  }

  if ((notifications & NOTIF_BLOCAGE_SIM) != 0 &&
      modeActif == ModeFonctionnement::NORMAL) {
    Serial.printf("[WDT] Simulation d'un blocage pendant %lu ms.\n",
                  (unsigned long)WDT_BLOCAGE_SIM_MS);
    vTaskDelay(pdMS_TO_TICKS(WDT_BLOCAGE_SIM_MS));
    uint32_t arriveesPendantBlocage = 0;
    if (xTaskNotifyWait(0, UINT32_MAX, &arriveesPendantBlocage, 0) == pdTRUE) {
      notifications |= arriveesPendantBlocage;
    }
  }

  return traiterNotifications(demandes, notifications);
}

static void attendreModeSpecial(uint8_t& demandes) {
  while (modeActif != ModeFonctionnement::NORMAL) {
    chienDeGarde.battre();
    uint32_t notifications = 0;
    if (xTaskNotifyWait(0, UINT32_MAX, &notifications,
                        pdMS_TO_TICKS(PERIODE_SUPERVISION_MS)) == pdTRUE) {
      traiterNotifications(demandes, notifications);
    }
  }
}

static void afficherBoutons(uint8_t masque) {
  bool premier = true;
  for (uint8_t i = 0; i < sizeof(NOMS_BOUTONS) / sizeof(NOMS_BOUTONS[0]); ++i) {
    if ((masque & static_cast<uint8_t>(1U << i)) != 0) {
      Serial.printf("%s%s", premier ? "" : ", ", NOMS_BOUTONS[i]);
      premier = false;
    }
  }
  if (premier) {
    Serial.print("aucun");
  }
}

static uint8_t lireDemandesBoutons(
    uint8_t indexPhase, uint8_t& demandes,
    uint8_t& demandesPietonnesPourReduction) {
  const uint8_t nouvellesDemandes = detecteursBoutons.lire(demandes);

  if (nouvellesDemandes != 0) {
    if (indexPhase == PH_VERT_OE) {
      demandesPietonnesPourReduction |=
          nouvellesDemandes & DEMANDES_PIET_OUEST_EST;
    } else if (indexPhase == PH_VERT_NS) {
      demandesPietonnesPourReduction |=
          nouvellesDemandes & DEMANDES_PIET_NORD_SUD;
    }
    MessageMoniteur message = {
      TypeMessage::APPUI_BOUTON, indexPhase, nouvellesDemandes,
      (uint32_t)millis(), 0, 0
    };
    envoyerMessageMoniteur(message);
  }
  return nouvellesDemandes;
}

static uint8_t demandesConcurrentes(uint8_t indexPhase, uint8_t demandes) {
  switch (indexPhase) {
    case PH_GAUCHE_OE:
      return (demandes & DEMANDES_VEH_OUEST_EST) |
          (demandes & DEMANDES_VEH_NORD_SUD);
    case PH_VERT_OE:
      return demandes & DEMANDES_VEH_NORD_SUD;
    case PH_VERT_NS:
      return demandes & DEMANDES_VEH_OUEST_EST;
    default:
      return 0;
  }
}

static void marquerDemandesServies(uint8_t indexPhase, uint8_t& demandes) {
  if (indexPhase == PH_VERT_OE) {
    demandes &= static_cast<uint8_t>(~DEMANDES_OUEST_EST);
  } else if (indexPhase == PH_VERT_NS) {
    demandes &= static_cast<uint8_t>(~DEMANDES_NORD_SUD);
  }
}

static uint8_t choisirPhaseSuivante(uint8_t indexPhase, uint8_t demandes) {
  if (indexPhase == PH_TOUT_ROUGE_1 ||
      indexPhase == PH_TOUT_ROUGE_2 ||
      indexPhase == PH_TOUT_ROUGE_3) {
    if ((demandes & DEMANDES_NORD_SUD) != 0) {
      return PH_VERT_NS;
    }
    if ((demandes & DEMANDES_OUEST_EST) != 0) {
      return PH_VERT_OE;
    }
  }
  return (indexPhase + 1) % Intersection::nbPhases();
}

static uint8_t phaseApresAttente(uint8_t indexPhase, uint8_t demandes) {
  if (indexPhase == PH_GAUCHE_OE) {
    return PH_TOUT_ROUGE_1;
  }
  return choisirPhaseSuivante(indexPhase, demandes);
}

static void attendrePhase(uint8_t indexPhase, uint32_t dureeMs,
                          uint8_t& demandes,
                          uint8_t& demandesPietonnesPourReduction,
                          bool& phaseInterrompue) {
  const TickType_t debut = xTaskGetTickCount();
  TickType_t fin = debut + pdMS_TO_TICKS(dureeMs);
  TickType_t prochainClignotement = debut + pdMS_TO_TICKS(PERIODE_CLIGNOTE_MS);
  const TickType_t periodeBoutons = pdMS_TO_TICKS(PERIODE_SONDAGE_BOUTONS_MS);
  const TickType_t periodeClignotement = pdMS_TO_TICKS(PERIODE_CLIGNOTE_MS);
  bool dureeReduiteParPieton = false;
  bool dureeReduiteParVehicule = false;
  TickType_t prochainePublication = debut;

  while (static_cast<int32_t>(xTaskGetTickCount() - fin) < 0) {
    chienDeGarde.battre();
    if (traiterNotificationsEnAttente(demandes)) {
      phaseInterrompue = true;
      return;
    }
    actualiserBuzzerPieton(indexPhase);

    const uint8_t nouvellesDemandes = lireDemandesBoutons(
        indexPhase, demandes, demandesPietonnesPourReduction);
    if (nouvellesDemandes != 0) {
      const TickType_t maintenant = xTaskGetTickCount();
      const uint32_t reste = static_cast<int32_t>(maintenant - fin) >= 0
          ? 0
          : static_cast<uint32_t>((fin - maintenant) * portTICK_PERIOD_MS);
      publierEtat(indexPhase, reste, demandes);
    }

    if (!dureeReduiteParPieton && demandesPietonnesPourReduction != 0) {
      const TickType_t maintenant = xTaskGetTickCount();
      const TickType_t delaiPieton =
          pdMS_TO_TICKS(DUREE_VERT_DEMANDE_PIETON_MS);
      const TickType_t resteActuel = fin - maintenant;
      uint32_t resteApresDemandeMs =
          (uint32_t)(resteActuel * portTICK_PERIOD_MS);

      if (static_cast<int32_t>(maintenant + delaiPieton - fin) < 0) {
        fin = maintenant + delaiPieton;
        resteApresDemandeMs = DUREE_VERT_DEMANDE_PIETON_MS;
      }

      if (resteApresDemandeMs > DUREE_VERT_DEMANDE_PIETON_MS) {
        resteApresDemandeMs = DUREE_VERT_DEMANDE_PIETON_MS;
      }

      dureeReduiteParPieton = true;
      MessageMoniteur message = {
        TypeMessage::REDUCTION_PIETON, indexPhase,
        demandesPietonnesPourReduction,
        (uint32_t)millis(), resteApresDemandeMs, 0
      };
      envoyerMessageMoniteur(message);
      demandesPietonnesPourReduction = 0;
    }

    const uint8_t masqueConcurrent =
        demandesConcurrentes(indexPhase, demandes);
    if (!dureeReduiteParVehicule && masqueConcurrent != 0) {
      TickType_t nouvelleFin =
          xTaskGetTickCount() + pdMS_TO_TICKS(DELAI_REDUCTION_DEMANDE_MS);
      if (static_cast<int32_t>(nouvelleFin - fin) < 0) {
        fin = nouvelleFin;
      }
      dureeReduiteParVehicule = true;
      MessageMoniteur message = {
        TypeMessage::REDUCTION_DEMANDE, indexPhase, masqueConcurrent,
        (uint32_t)millis(), DELAI_REDUCTION_DEMANDE_MS, 0
      };
      envoyerMessageMoniteur(message);
    }

    TickType_t maintenant = xTaskGetTickCount();
    marquerDemandesServies(indexPhase, demandes);
    if (static_cast<int32_t>(maintenant - fin) >= 0) {
      break;
    }

    if (static_cast<int32_t>(maintenant - prochainClignotement) >= 0) {
      intersection.actualiserPietons();
      prochainClignotement = maintenant + periodeClignotement;
    }

    if (static_cast<int32_t>(maintenant - prochainePublication) >= 0) {
      const uint32_t reste = static_cast<uint32_t>(
          (fin - maintenant) * portTICK_PERIOD_MS);
      publierEtat(indexPhase, reste, demandes);
      prochainePublication = maintenant + pdMS_TO_TICKS(250);
    }

    TickType_t reste = fin - maintenant;
    TickType_t avantClignotement = prochainClignotement - maintenant;
    TickType_t attente = reste < periodeBoutons ? reste : periodeBoutons;
    if (avantClignotement < attente) {
      attente = avantClignotement;
    }
    if (attente == 0) {
      break;
    }
    vTaskDelay(attente);
  }
}

static void tacheIntersection(void* parametre) {
  uint8_t index = 0;
  uint8_t demandes = 0;
  uint8_t demandesPietonnesPourReduction = 0;
  if (watchdogMaterielActif && !chienDeGarde.abonnerTacheCourante()) {
    Serial.println("[WDT] ERREUR: tache intersection non abonne au watchdog materiel.");
  }
  for (;;) {
    if (traiterNotificationsEnAttente(demandes)) {
      demandesPietonnesPourReduction = 0;
      if (modeActif != ModeFonctionnement::NORMAL) {
        attendreModeSpecial(demandes);
      }
      index = PH_TOUT_ROUGE_1;
      continue;
    }

    const uint32_t dureePhaseMs = Intersection::phase(index).dureeMs;
    intersection.appliquerPhase(index);
    actualiserBuzzerPieton(index);
    publierEtat(index, dureePhaseMs, demandes);

    const uint32_t debutMs = millis();
    uint8_t sortiesPietons = 0;
    if (digitalRead(PIN_PIETON_2) == HIGH) {
      sortiesPietons |= 1U << 0;
    }
    if (digitalRead(PIN_PIETON_4) == HIGH) {
      sortiesPietons |= 1U << 1;
    }
    MessageMoniteur debut = {
      TypeMessage::DEBUT_PHASE, index, 0, debutMs,
      dureePhaseMs, sortiesPietons
    };
    envoyerMessageMoniteur(debut);

    bool phaseInterrompue = false;
    attendrePhase(index, dureePhaseMs, demandes,
                  demandesPietonnesPourReduction, phaseInterrompue);
    if (phaseInterrompue) {
      demandesPietonnesPourReduction = 0;
      if (modeActif != ModeFonctionnement::NORMAL) {
        attendreModeSpecial(demandes);
      }
      index = PH_TOUT_ROUGE_1;
      continue;
    }
    MessageMoniteur fin = {
      TypeMessage::FIN_PHASE, index, 0, (uint32_t)millis(),
      (uint32_t)(millis() - debutMs), 0
    };
    envoyerMessageMoniteur(fin);
    index = phaseApresAttente(index, demandes);
  }
}

static void tacheMoniteur(void* parametre) {
  if (watchdogMaterielActif && !chienDeGarde.abonnerSuperviseur()) {
    Serial.println("[WDT] ERREUR: tache moniteur non abonne au watchdog materiel.");
  }
  MessageMoniteur message;
  bool defautSignale = false;
  for (;;) {
    if (xQueueReceive(fileMessages, &message,
                      pdMS_TO_TICKS(PERIODE_SUPERVISION_MS)) == pdTRUE) {
      switch (message.type) {
        case TypeMessage::DEBUT_PHASE:
          Serial.printf("[%lu ms] DEBUT phase %u: %s (duree prevue %lu ms)",
                        (unsigned long)message.horodatageMs,
                        message.indexPhase,
                        Intersection::phase(message.indexPhase).nom,
                        (unsigned long)message.dureeMs);
          if (message.indexPhase == PH_VERT_NS) {
            Serial.printf(" | sorties lues: PA5/GPIO%u=%s, PA7/GPIO%u=%s",
                          PIN_PIETON_2,
                          (message.sortiesPietons & (1U << 0)) ? "HIGH" : "LOW",
                          PIN_PIETON_4,
                          (message.sortiesPietons & (1U << 1)) ? "HIGH" : "LOW");
          }
          Serial.println();
          break;

        case TypeMessage::FIN_PHASE:
          Serial.printf("[%lu ms] FIN phase %u: %s (temps reel %lu ms)\n",
                        (unsigned long)message.horodatageMs,
                        message.indexPhase,
                        Intersection::phase(message.indexPhase).nom,
                        (unsigned long)message.dureeMs);
          break;

        case TypeMessage::APPUI_BOUTON:
          Serial.printf("[%lu ms] APPUI: ", (unsigned long)message.horodatageMs);
          afficherBoutons(message.masqueBoutons);
          Serial.printf(" | phase active: %s\n",
                        Intersection::phase(message.indexPhase).nom);
          break;

        case TypeMessage::REDUCTION_PIETON:
          Serial.printf("[%lu ms] DEMANDE PIETON: ", (unsigned long)message.horodatageMs);
          afficherBoutons(message.masqueBoutons);
          Serial.printf(" | phase verte %s: reste au plus %lu ms apres l'appui\n",
                        Intersection::phase(message.indexPhase).nom,
                        (unsigned long)message.dureeMs);
          break;

        case TypeMessage::REDUCTION_DEMANDE:
          Serial.printf("[%lu ms] DEMANDE DE PASSAGE: ", (unsigned long)message.horodatageMs);
          afficherBoutons(message.masqueBoutons);
          Serial.printf(" | phase %s raccourcie (max %lu ms avant transition)\n",
                        Intersection::phase(message.indexPhase).nom,
                        (unsigned long)message.dureeMs);
          break;
      }
    }

    if (watchdogMaterielActif && !chienDeGarde.battreSuperviseur()) {
      Serial.println("[WDT] ERREUR: battement du watchdog materiel impossible.");
      watchdogMaterielActif = false;
    }

    if (chienDeGarde.enRetard() && !defautSignale) {
      defautSignale = true;
      Serial.println("[WDT] Tache intersection en retard; application du tout rouge.");
      if (!etatPartage.definirDefaut(true)) {
        Serial.println("[ETAT] ERREUR: activation du defaut watchdog impossible.");
      }
      if (buzzerDisponible) ledcWriteTone(CANAL_BUZZER_LEDC, 0);
      intersection.appliquerToutRouge();

      EtatSysteme etat = {};
      if (etatPartage.lire(etat)) {
        etat.feux[0] = static_cast<uint8_t>(EtatFeu::ROUGE);
        etat.feux[1] = static_cast<uint8_t>(EtatFeu::ROUGE);
        etat.feux[2] = static_cast<uint8_t>(EtatFeu::ROUGE);
        etat.pietons[0] = false;
        etat.pietons[1] = false;
        etat.pietons[2] = false;
        etat.pietons[3] = false;
        etat.phase = "Tout rouge - watchdog";
        etat.indexPhase = PH_TOUT_ROUGE_1;
        etat.mode = ModeFonctionnement::DEFAUT_WATCHDOG;
        etat.resteMs = 0;
        etat.defaut = true;
        if (!etatPartage.publier(etat)) {
          Serial.println("[ETAT] ERREUR: publication du defaut watchdog impossible.");
        }
      } else {
        Serial.println("[ETAT] ERREUR: lecture impossible apres defaut watchdog.");
      }

      if (handleTacheIntersection != nullptr) {
        xTaskNotify(handleTacheIntersection, NOTIF_WATCHDOG, eSetBits);
      }
    } else if (!chienDeGarde.enRetard()) {
      defautSignale = false;
    }
  }
}

void setup() {
  Serial.begin(115200);
  intersection.begin();

  detecteursBoutons.begin();
  if (ledcSetup(CANAL_BUZZER_LEDC, FREQUENCE_BUZZER_PIETON_HZ, 10) == 0) {
    Serial.println("[BUZZER] ERREUR: initialisation du canal LEDC impossible.");
  } else {
    ledcAttachPin(PIN_BUZZER_PIETON, CANAL_BUZZER_LEDC);
    ledcWriteTone(CANAL_BUZZER_LEDC, 0);
    buzzerDisponible = true;
  }

  if (!etatPartage.begin()) {
    intersection.appliquerToutRouge();
    for (;;) delay(1000);
  }

  fileMessages = xQueueCreate(TAILLE_FILE_MESSAGES, sizeof(MessageMoniteur));
  if (fileMessages == nullptr) {
    Serial.println("[INIT] ERREUR: creation de la file de messages impossible.");
    intersection.appliquerToutRouge();
    for (;;) delay(1000);
  }

  watchdogMaterielActif = chienDeGarde.begin(WDT_MATERIEL_S);
  if (!watchdogMaterielActif) {
    Serial.println("[WDT] AVERTISSEMENT: watchdog materiel indisponible; logiciel actif.");
  }
  chienDeGarde.declarer(WDT_LOGICIEL_MS);

  if (xTaskCreatePinnedToCore(tacheIntersection, "Intersection",
                              PILE_TACHE_OCTETS, nullptr,
                              PRIORITE_INTERSECTION,
                              &handleTacheIntersection,
                              COEUR_INTERSECTION) != pdPASS) {
    Serial.println("[INIT] ERREUR: creation de la tache intersection impossible.");
    intersection.appliquerToutRouge();
    for (;;) delay(1000);
  }

  if (xTaskCreatePinnedToCore(tacheMoniteur, "Moniteur", PILE_TACHE_OCTETS,
                              nullptr, PRIORITE_MONITEUR,
                              &handleTacheMoniteur, COEUR_MONITEUR) != pdPASS) {
    Serial.println("[INIT] ERREUR: creation de la tache moniteur impossible.");
    intersection.appliquerToutRouge();
    xTaskNotify(handleTacheIntersection, NOTIF_WATCHDOG, eSetBits);
    for (;;) delay(1000);
  }

  if (!interfaceWeb.begin()) {
    Serial.println("[WEB] Serveur Web inactif; les boutons materiels restent disponibles.");
  }

#if defined(PIN_BOUTON_CONFLIT)
  Serial.println(boutonConflit.begin()
      ? "[ISR] Bouton conflit pret."
      : "[ISR] ERREUR: impossible d'activer le bouton conflit.");
#else
  Serial.println("[ISR] Bouton conflit inactif: PIN_BOUTON_CONFLIT a definir selon le cablage.");
#endif
#if defined(PIN_BOUTON_URGENCE)
  Serial.println(boutonUrgence.begin()
      ? "[ISR] Bouton urgence pret."
      : "[ISR] ERREUR: impossible d'activer le bouton urgence.");
#else
  Serial.println("[ISR] Bouton urgence inactif: PIN_BOUTON_URGENCE a definir selon le cablage.");
#endif
#if defined(PIN_BOUTON_REINIT)
  Serial.println(boutonReinitialisation.begin()
      ? "[ISR] Bouton reinitialisation pret."
      : "[ISR] ERREUR: impossible d'activer le bouton reinitialisation.");
#else
  Serial.println("[ISR] Bouton reinitialisation inactif: PIN_BOUTON_REINIT a definir selon le cablage.");
#endif
}

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));   // tout le travail se fait dans les taches
}