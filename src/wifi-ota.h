#pragma once
#include <stdint.h>

// WiFi + mises a jour par le reseau (ArduinoOTA, port 3232, sans mot de passe)
namespace WifiOta {
// Tente la connexion pendant timeoutMs au plus ; renvoie true si connecte.
// En cas d'echec la connexion continue en arriere-plan et l'OTA demarre des qu'elle aboutit
bool setup(uint32_t timeoutMs);
// A appeler a chaque tour de boucle : traite les demandes de mise a jour
void loop();
}
