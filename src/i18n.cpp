#include <Arduino.h>
#include <Preferences.h>
#include "i18n.h"

namespace I18n {

static const char* PREFS_NAMESPACE = "i18n";
static const char* PREFS_KEY = "lang";

void load() {
  Preferences prefs;
  prefs.begin(PREFS_NAMESPACE, true);
  String saved = prefs.getString(PREFS_KEY, "");
  prefs.end();
  Language lang;
  language = parse(saved.c_str(), lang) ? lang : EN;
}

void set(Language lang) {
  if (lang == language) return;
  language = lang;
  // La flash s'use a l'ecriture : seulement quand le choix change
  Preferences prefs;
  prefs.begin(PREFS_NAMESPACE, false);
  prefs.putString(PREFS_KEY, code(lang));
  prefs.end();
}

}  // namespace I18n
