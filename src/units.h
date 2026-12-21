#pragma once
// Unites affichees par les tableaux de bord : metriques par defaut (km/h, km, degres C, bar), ou imperiales
// (mph, miles, degres F, psi). Le jeu envoie toujours des unites metriques (OutGauge::Data) : les tableaux
// les convertissent au moment de les afficher. Le choix est garde en memoire flash (NVS).
// Partage avec l'apercu sur PC (tools/preview) : rien d'Arduino dans ce fichier
namespace Units {

enum System { METRIC, IMPERIAL };

inline System system = METRIC;

inline bool imperial() { return system == IMPERIAL; }

inline float speed(float kmh) { return imperial() ? kmh * 0.621371f : kmh; }
inline float distance(float km) { return imperial() ? km * 0.621371f : km; }
inline float temperature(float celsius) { return imperial() ? celsius * 1.8f + 32 : celsius; }
inline float pressure(float bar) { return imperial() ? bar * 14.5038f : bar; }

// Libelles : "km/h" ou "mph" ; en capitales pour les afficheurs qui n'ont qu'elles
inline const char* speedUnit(bool caps = false) { return imperial() ? (caps ? "MPH" : "mph") : (caps ? "KM/H" : "km/h"); }
inline const char* distanceUnit() { return imperial() ? "MI" : "KM"; }
inline const char* pressureUnit() { return imperial() ? "PSI" : "BAR"; }

// "metric", "imperial" : valeurs du formulaire et de la flash
inline const char* code(System s) { return s == IMPERIAL ? "imperial" : "metric"; }
// false si le code est inconnu
inline bool parse(const char* text, System& s) {
  const char* names[] = {"metric", "imperial"};
  for (int i = 0; i < 2; i++) {
    const char* a = names[i];
    const char* b = text;
    while (*a && *a == *b) a++, b++;
    if (*a == 0 && *b == 0) {
      s = (System)i;
      return true;
    }
  }
  return false;
}

// Carte seulement (units.cpp) : lit le choix enregistre ; a appeler avant de creer le premier tableau
void load();
// Change les unites et les enregistre si elles changent. Le tableau de bord affiche doit etre recree
void set(System s);

}  // namespace Units
