#pragma once
#include <stdint.h>

// Heure des tableaux de bord (911, BMW E36, Digifiz, Pagani) : serveur NTP, decalage par rapport a UTC et regle
// de changement d'heure, choisis sur la page web et gardes en memoire flash (NVS).
// Par defaut : fr.pool.ntp.org, UTC+1 et heure d'ete europeenne (heure de Paris)
namespace Clock {

// Regles de changement d'heure proposees
enum Dst : uint8_t {
  SUMMER_NONE,           // pas d'heure d'ete
  SUMMER_EUROPE,         // dernier dimanche de mars a 1 h UTC -> dernier dimanche d'octobre a 1 h UTC
  SUMMER_NORTH_AMERICA,  // 2e dimanche de mars -> 1er dimanche de novembre, a 2 h locales
  SUMMER_AUSTRALIA,      // 1er dimanche d'octobre -> 1er dimanche d'avril (hemisphere sud)
  SUMMER_COUNT
};

static const int SERVER_SIZE = 64;  // nom du serveur, zero final compris

struct Settings {
  char server[SERVER_SIZE];
  int16_t offsetMinutes;  // decalage de l'heure d'hiver par rapport a UTC, positif a l'est
  Dst dst;
};

// Decalages proposes sur la page web, en minutes (les fuseaux existants, de UTC-12 a UTC+14)
extern const int16_t OFFSETS[];
extern const int OFFSET_COUNT;

// "europe" ... : valeurs du formulaire
const char* dstCode(Dst dst);
bool parseDst(const char* code, Dst& dst);
// Nom d'hote acceptable : lettres, chiffres, points et tirets
bool validServer(const char* server);
bool validOffset(int minutes);

// Lit les reglages enregistres ; a appeler une fois au demarrage
void load();
// Demarre la synchronisation, une fois le WiFi connecte
void begin();
const Settings& settings();
// Enregistre les reglages (s'ils changent) et les applique aussitot si la synchronisation a demarre
void set(const Settings& s);
// true si l'heure a ete recue ; text recoit alors "HH:MM" (heure locale)
bool now(char* text, int size);

}  // namespace Clock
