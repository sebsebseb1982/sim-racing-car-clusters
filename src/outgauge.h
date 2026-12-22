#pragma once
#include <stdint.h>

// Telemetrie de BeamNG.drive : protocole OutGauge (UDP), a activer dans les options du jeu
// avec l'adresse IP de la carte et le port ci-dessous
namespace OutGauge {
static const uint16_t PORT = 4444;  // port par defaut du jeu

// Voyants (champ lights)
enum Light : uint32_t {
  LIGHT_SHIFT = 1 << 0,
  LIGHT_FULLBEAM = 1 << 1,
  LIGHT_HANDBRAKE = 1 << 2,
  LIGHT_TC = 1 << 4,
  LIGHT_SIGNAL_L = 1 << 5,
  LIGHT_SIGNAL_R = 1 << 6,
  LIGHT_OIL = 1 << 8,
  LIGHT_BATTERY = 1 << 9,
  LIGHT_ABS = 1 << 10,
  // Feux de croisement : absents du paquet de BeamNG, ajoutes par le mod de tools/beamng-mod
  LIGHT_LOWBEAM = 1 << 14,
};

// Phares allumes, croisement ou route. Sans le mod, le jeu ne signale que les feux de route
inline bool headlightsOn(uint32_t lights) { return lights & (LIGHT_LOWBEAM | LIGHT_FULLBEAM); }

struct Data {
  int gear;         // -1 = marche arriere, 0 = point mort, 1 = premiere...
  float speedKmh;
  float rpm;
  bool hasTurbo;
  float turboBar;
  float waterTemp;  // degres C
  float oilTemp;    // degres C
  float fuel;       // 0 a 1
  float throttle;   // 0 a 1
  float brake;      // 0 a 1
  uint32_t lights;  // voyants allumes (LIGHT_x)
};

// Decode un paquet brut ; false s'il n'est pas valide (data est alors inchange)
bool decode(const uint8_t* packet, int size, Data& data);

// A appeler une fois le WiFi initialise (meme s'il n'est pas encore connecte)
void begin();
// Lit les paquets en attente et garde le plus recent ; true si data a ete mis a jour
bool poll(Data& data);
}
