/*
 * Fichier : InterfaceWeb.cpp
 * Auteur  : [à compléter]
 */
#include "InterfaceWeb.h"
#include "config.h"
#include <WiFi.h>
#include <LittleFS.h>
#include <esp_system.h>

#if __has_include("wifi_secrets.h")
#include "wifi_secrets.h"
#endif

static void genererMotDePasse(char* sortie, size_t taille) {
  static const char alphabet[] =
      "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789";
  const size_t longueurAlphabet = sizeof(alphabet) - 1;
  for (size_t i = 0; i + 1 < taille; ++i) {
    sortie[i] = alphabet[esp_random() % longueurAlphabet];
  }
  if (taille != 0) sortie[taille - 1] = '\0';
}

bool InterfaceWeb::begin() {
  if (!LittleFS.begin(false)) {
    Serial.println("[WEB] LittleFS impossible; televerser l'image du systeme de fichiers.");
    return false;
  }

#if defined(WIFI_SSID_AP) && defined(WIFI_MDP_AP)
  const char* ssid = WIFI_SSID_AP;
  const char* motDePasse = WIFI_MDP_AP;
#else
  const char* ssid = "Feux-ATR";
  char motDePasseAleatoire[17];
  genererMotDePasse(motDePasseAleatoire, sizeof(motDePasseAleatoire));
  const char* motDePasse = motDePasseAleatoire;
#endif

  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(ssid, motDePasse)) {
    Serial.println("[WEB] Impossible de demarrer le point d'acces Wi-Fi.");
    return false;
  }
  Serial.printf("[WEB] Wi-Fi \"%s\" -> http://%s\n", ssid,
                WiFi.softAPIP().toString().c_str());
#if !defined(WIFI_SSID_AP) || !defined(WIFI_MDP_AP)
  Serial.printf("[WEB] Mot de passe temporaire: %s\n", motDePasse);
#endif

  const auto repondreCommande = [this](AsyncWebServerRequest* r,
                                       uint32_t notification) {
    if (notifier(notification)) {
      r->send(202, "text/plain", "ok");
    } else {
      r->send(503, "text/plain", "commande indisponible");
    }
  };

  _serveur.on("/api/etat", HTTP_GET, [this](AsyncWebServerRequest* r) {
    String json;
    if (!etatJson(json)) {
      r->send(503, "text/plain", "etat indisponible");
      return;
    }
    r->send(200, "application/json", json);
  });
  _serveur.on("/api/urgence", HTTP_POST, [repondreCommande](AsyncWebServerRequest* r) {
    repondreCommande(r, NOTIF_URGENCE);
  });
  _serveur.on("/api/conflit", HTTP_POST, [repondreCommande](AsyncWebServerRequest* r) {
    repondreCommande(r, NOTIF_CONFLIT);
  });
  _serveur.on("/api/reinit", HTTP_POST, [repondreCommande](AsyncWebServerRequest* r) {
    repondreCommande(r, NOTIF_REINIT);
  });
  _serveur.on("/api/blocage", HTTP_POST, [repondreCommande](AsyncWebServerRequest* r) {
    repondreCommande(r, NOTIF_BLOCAGE_SIM);
  });

  _serveur.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");
  _serveur.begin();
  return true;
}

// Construit le JSON lu par le JavaScript de la page
bool InterfaceWeb::notifier(uint32_t bits) {
  return _tache != nullptr && *_tache != nullptr &&
      xTaskNotify(*_tache, bits, eSetBits) == pdPASS;
}

bool InterfaceWeb::etatJson(String& j) {
  EtatSysteme e = {};
  if (!_etat.lire(e)) return false;
  j.reserve(420);
  j = "{\"duree\":"; j += millis();
  j += ",\"mode\":\""; j += (e.defaut ? "DEFAUT_WATCHDOG" : nomMode(e.mode));
  j += "\",\"phase\":\""; j += (e.phase != nullptr ? e.phase : "-");
  j += "\",\"index\":"; j += e.indexPhase;
  j += ",\"reste\":"; j += e.resteMs;
  j += ",\"demandes\":"; j += e.demandes;
  j += ",\"feux\":["; j += e.feux[0]; j += ','; j += e.feux[1]; j += ','; j += e.feux[2];
  j += "],\"pietons\":[";
  for (uint8_t i = 0; i < 4; i++) { if (i) j += ','; j += (e.pietons[i] ? '1' : '0'); }
  j += "],\"compteurs\":[";
  for (uint8_t i = 0; i < 8; i++) { if (i) j += ','; j += e.compteurs[i]; }
  j += "]}";
  return true;
}
