#include <math.h>
#include <string.h>
#include "outgauge.h"

namespace OutGauge {

// Structure envoyee par le jeu (lua/vehicle/protocols/outgauge.lua), petit-boutiste comme l'ESP32
struct __attribute__((packed)) Packet {
  uint32_t time;         // toujours 0
  char car[4];           // "beam"
  uint16_t flags;
  uint8_t gear;          // 0 = marche arriere, 1 = point mort, 2 = premiere...
  uint8_t playerId;
  float speed;           // m/s
  float rpm;
  float turbo;           // bar
  float waterTemp;
  float fuel;
  float oilPressure;     // toujours 0
  float oilTemp;
  uint32_t dashLights;   // voyants presents sur le vehicule
  uint32_t showLights;   // voyants allumes
  float throttle;
  float brake;
  float clutch;
  char display1[16];
  char display2[16];
  // suivi d'un int id facultatif
};
static_assert(sizeof(Packet) == 92, "taille du paquet OutGauge");

static const uint16_t FLAG_TURBO = 8192;

// Borne aussi NaN (ramene a lo)
static float clean(float v, float lo, float hi) {
  if (!(v >= lo)) return lo;
  return v > hi ? hi : v;
}

bool decode(const uint8_t* packet, int size, Data& data) {
  if (size < (int)sizeof(Packet)) return false;
  Packet p;
  memcpy(&p, packet, sizeof(p));
  // Le jeu envoie un paquet rempli de zeros tant que le vehicule n'est pas initialise
  if (memcmp(p.car, "beam", 4) != 0) return false;

  int gear = (int8_t)p.gear - 1;
  data.gear = gear < -1 ? -1 : gear;  // certaines boites ont plusieurs marches arriere
  data.speedKmh = clean(fabsf(p.speed) * 3.6f, 0, 999);
  data.rpm = clean(p.rpm, 0, 30000);
  data.hasTurbo = p.flags & FLAG_TURBO;
  data.turboBar = clean(p.turbo, -1, 9.9f);
  data.waterTemp = clean(p.waterTemp, 0, 999);
  data.oilTemp = clean(p.oilTemp, 0, 999);
  data.fuel = clean(p.fuel, 0, 1);
  data.throttle = clean(p.throttle, 0, 1);
  data.brake = clean(p.brake, 0, 1);
  data.lights = p.showLights;
  return true;
}

}
