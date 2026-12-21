#include <Arduino.h>
#include <Preferences.h>
#include "units.h"

namespace Units {

static const char* PREFS_NAMESPACE = "units";
static const char* PREFS_KEY = "system";

void load() {
  Preferences prefs;
  prefs.begin(PREFS_NAMESPACE, true);
  String saved = prefs.getString(PREFS_KEY, "");
  prefs.end();
  System s;
  system = parse(saved.c_str(), s) ? s : METRIC;
}

void set(System s) {
  if (s == system) return;
  system = s;
  // La flash s'use a l'ecriture : seulement quand le choix change
  Preferences prefs;
  prefs.begin(PREFS_NAMESPACE, false);
  prefs.putString(PREFS_KEY, code(s));
  prefs.end();
}

}  // namespace Units
