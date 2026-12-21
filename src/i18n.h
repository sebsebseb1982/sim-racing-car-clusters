#pragma once
// Langue des textes : messages a l'ecran, page web, noms et libelles des tableaux de bord.
// Anglais par defaut, francais en option ; le choix est garde en memoire flash (NVS).
// Partage avec l'apercu sur PC (tools/preview) : rien d'Arduino dans ce fichier
namespace I18n {

enum Language { EN, FR };

inline Language language = EN;

// Un texte dans chaque langue
struct Text {
  const char* en;
  const char* fr;
};

inline const char* tr(const char* en, const char* fr) { return language == FR ? fr : en; }
inline const char* tr(const Text& text) { return tr(text.en, text.fr); }

// "en", "fr" : attribut lang de la page web, valeurs du formulaire
inline const char* code(Language lang) { return lang == FR ? "fr" : "en"; }
// false si le code est inconnu
inline bool parse(const char* code, Language& lang) {
  if (code[0] == 'e' && code[1] == 'n' && code[2] == 0) lang = EN;
  else if (code[0] == 'f' && code[1] == 'r' && code[2] == 0) lang = FR;
  else return false;
  return true;
}

// Carte seulement (i18n.cpp) : lit la langue enregistree ; a appeler avant le premier message
void load();
// Change la langue et l'enregistre si elle change. Le tableau de bord affiche doit etre recree
void set(Language lang);

}  // namespace I18n
