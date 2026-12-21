#include <Arduino.h>
#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include "wifi-ota.h"
#include "display.h"
#include "i18n.h"
#include "secrets.h"

namespace WifiOta {

static const char* HOSTNAME = "sim-racing-car-clusters";  // meme nom que upload_port dans platformio.ini
// Heure de Paris, changements d'heure compris (horloge du tableau 911)
static const char* TIME_ZONE = "CET-1CEST,M3.5.0,M10.5.0/3";

static bool otaStarted = false;

static void startOta() {
  ArduinoOTA.setHostname(HOSTNAME);
  // La boucle principale est bloquee pendant le transfert : ce message reste affiche jusqu'au redemarrage
  ArduinoOTA.onStart([]() {
    Serial.println("OTA : debut");
    showMessage(I18n::tr("Updating", "Mise a jour"), I18n::tr("in progress...", "en cours..."));
  });
  ArduinoOTA.onEnd([]() { Serial.println("OTA : terminee, redemarrage"); });
  ArduinoOTA.onError([](ota_error_t error) { Serial.printf("OTA : erreur %u\n", error); });
  ArduinoOTA.begin();  // demarre aussi mDNS sous ce nom
  MDNS.addService("http", "tcp", 80);  // interface web
  configTzTime(TIME_ZONE, "pool.ntp.org", "time.google.com");
  otaStarted = true;
  Serial.printf("WiFi connecte, IP : %s, OTA active\n", WiFi.localIP().toString().c_str());
}

bool setup(uint32_t timeoutMs) {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFi.setSleep(false);  // sinon les demandes OTA peuvent etre manquees
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < timeoutMs) delay(100);
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi indisponible, nouvelle tentative en arriere-plan");
    return false;
  }
  startOta();
  return true;
}

void loop() {
  if (otaStarted) {
    ArduinoOTA.handle();
    return;
  }
  if (WiFi.status() == WL_CONNECTED) {
    startOta();
    return;
  }
  // La reconnexion automatique abandonne apres certains echecs (reseau absent au demarrage) : on relance
  static uint32_t lastRetry = millis();
  if (millis() - lastRetry >= 30000) {
    lastRetry = millis();
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  }
}

}
