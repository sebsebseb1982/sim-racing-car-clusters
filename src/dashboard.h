#pragma once
#include "outgauge.h"

// Tableaux de bord (LVGL) sur les deux dalles ; chacun est dans src/dashboards/.
// Un seul existe a la fois en memoire ; le choix est garde en memoire flash (NVS)
namespace Dashboard {
// Cree le tableau enregistre (le premier sinon) ; a appeler une fois, apres le WiFi
void begin();
// Dessine directement sur les dalles ; seules les zones modifiees sont reecrites
void render(const OutGauge::Data& data, uint32_t nowMs);
// A appeler avant render() si autre chose a ete dessine entre-temps : tout sera reecrit
void invalidate();
// Oublie l'echelle du compte-tours (fin de partie)
void reset();

int count();
const char* id(int index);    // identifiant stable, enregistre en flash
const char* name(int index);  // nom affiche, dans la langue choisie
int current();
// Remplace le tableau affiche et enregistre le choix ; rien n'est dessine avant le prochain render()
void select(int index);
// Recree le tableau affiche, apres un changement de langue ; rien n'est dessine avant le prochain render()
void rebuild();
}
