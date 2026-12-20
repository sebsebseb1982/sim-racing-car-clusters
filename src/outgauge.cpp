#include <Arduino.h>
#include <WiFiUdp.h>
#include "outgauge.h"

namespace OutGauge {

static const uint32_t RETRY_MS = 2000;

static WiFiUDP udp;
static bool opened = false;
static uint32_t lastTry = 0;

void begin() {
  lastTry = millis();
  opened = udp.begin(PORT);
  if (!opened) Serial.println("OutGauge : ouverture du port UDP impossible");
}

bool poll(Data& data) {
  if (!opened) {
    if (millis() - lastTry >= RETRY_MS) begin();
    return false;
  }
  uint8_t buffer[128];
  bool updated = false;
  // Nombre de paquets borne pour ne jamais bloquer la boucle principale (OTA)
  for (int i = 0; i < 16 && udp.parsePacket() > 0; i++) {
    int size = udp.read(buffer, sizeof(buffer));
    udp.clear();  // reste d'un paquet trop long
    if (decode(buffer, size, data)) updated = true;
  }
  return updated;
}

}
