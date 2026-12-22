#pragma once
// Interne aux tableaux de bord : description d'un tableau et outils LVGL communs
#include <lvgl.h>
#include "../i18n.h"
#include "../outgauge.h"
#include "../units.h"

namespace Dashboard {

// Un tableau de bord. Un seul existe a la fois en memoire : build() cree ses objets sur l'ecran
// LVGL vide, et ils sont tous detruits quand on change de tableau
struct Layout {
  const char* id;    // constructeur-modele-precisions, comme le fichier. Enregistre en flash :
                     // si on le change, la carte oublie ce choix et revient au premier tableau
  I18n::Text name;   // nom affiche dans l'interface web, dans chaque langue
  void (*build)();
  void (*render)(const OutGauge::Data& data, uint32_t nowMs);
  void (*reset)();   // fin de partie : oublie le regime maximal
  bool nightMode = false;  // les couleurs changent avec Ui::night : le tableau est recree quand il change
};

extern const Layout SPORT;              // sport.cpp
extern const Layout PORSCHE_911;        // porsche-911-996.cpp
extern const Layout PORSCHE_911_SPEED;  // porsche-911-996.cpp, vitesse au centre
extern const Layout BMW;                // bmw-serie3-e46.cpp
extern const Layout BMW_E36;            // bmw-serie3-e36.cpp
extern const Layout DIGIFIZ;            // volkswagen-golf-mk2-digifiz.cpp
extern const Layout CORVETTE_C4;        // chevrolet-corvette-c4.cpp
extern const Layout FIAT_500;           // fiat-500-veglia.cpp
extern const Layout PAGANI;             // pagani-huayra.cpp
extern const Layout CLIO;               // renault-clio-2-rs.cpp
extern const Layout DELTA;              // lancia-delta-integrale.cpp
extern const Layout IS300;              // lexus-is300.cpp
extern const Layout ASTRADOME;          // chrysler-astradome.cpp
extern const Layout CITROEN_BX;         // citroen-bx.cpp

// Tous les tableaux, dans l'ordre de la page web ; le premier est affiche par defaut.
// Liste partagee par la carte (dashboard.cpp) et l'apercu sur PC (tools/preview)
inline const Layout* const LAYOUTS[] = {&SPORT, &PORSCHE_911, &PORSCHE_911_SPEED, &BMW, &BMW_E36, &DIGIFIZ, &CORVETTE_C4, &FIAT_500, &PAGANI, &CLIO, &DELTA, &IS300, &ASTRADOME, &CITROEN_BX};
inline constexpr int LAYOUT_COUNT = sizeof(LAYOUTS) / sizeof(LAYOUTS[0]);

namespace Ui {

// Polices Adafruit GFX (un bit par pixel, nettes sur des LED) ; icones : a et b clignotants,
// c frein a main, d feux de route, e thermometre, f pompe a essence, g batterie, h burette d'huile.
// fontTall : chiffres seulement, hauts et etroits (3x7)
extern const lv_font_t fontTiny, fontTall, fontIcons, fontSpeed, fontGear, fontGearSmall;

static const uint32_t WHITE = 0xFFFFFF;
static const uint32_t GREY = 0x808080;
static const uint32_t OFF = 0x202020;  // voyants eteints et fond des jauges
static const uint32_t RED = 0xFF0000;
static const uint32_t AMBER = 0xFF8000;
static const uint32_t GREEN = 0x00FF00;
static const uint32_t BLUE = 0x0050FF;
static const uint32_t CYAN = 0x00A0FF;

// Eclairage de nuit : vrai quand les phares sont allumes. A changer avant build(), jamais entre build() et
// render() : seuls les tableaux dont nightMode est vrai en tiennent compte
extern bool night;
// Couleur selon l'eclairage
inline uint32_t dayNight(uint32_t day, uint32_t dark) { return night ? dark : day; }

// OutGauge ne transmet pas le regime maximal du moteur : on part de cette valeur,
// relevee si le moteur la depasse
static const float DEFAULT_MAX_RPM = 7000;
static const float RED_ZONE = 0.9f;  // debut de la zone rouge, par rapport au regime maximal

// Les mises a jour sans effet sont ignorees : LVGL redessinerait sinon la zone pour rien
void setText(lv_obj_t* label, const char* text);
void setTextColor(lv_obj_t* label, uint32_t color);
void setFill(lv_obj_t* obj, uint32_t color);

lv_obj_t* makeText(int x, int y, int w, const lv_font_t& font, uint32_t color, lv_text_align_t align, const char* text);
lv_obj_t* makeDot(int x, int y, int size, uint32_t color);
// Disque plein de diametre size, cercle d'un liseret si border > 0
lv_obj_t* makeDisc(int x, int y, int size, uint32_t fill, int border, uint32_t borderColor);
lv_obj_t* makeLine(int width, uint32_t color);

// Fenetre LCD : rectangle plein aux coins arrondis
lv_obj_t* makeBox(int x, int y, int w, int h, uint32_t fill);

// Echelle ronde sans arc ni chiffres : graduations de couleur color, une grande tous les majorEvery,
// longues de major (grandes) et minor (petites) pixels
lv_obj_t* makeScale(int x, int y, int size, int rotation, int sweep, int ticks, int majorEvery, int major, int minor,
                    uint32_t color);
// Section coloree d'une echelle : graduations et chiffres si ticks, arc si arcWidth > 0
lv_scale_section_t* addSection(lv_obj_t* scale, uint32_t color, int arcWidth, bool ticks);

// Aiguille tournant autour de (cx, cy) ; angle en degres, 0 = 3 heures, sens horaire (comme LVGL)
struct Needle {
  lv_obj_t* line;
  int cx, cy, length;
  int angle;
  lv_point_precise_t points[2];  // LVGL garde ce pointeur : la structure ne doit pas bouger
};
void makeNeedle(Needle& needle, int cx, int cy, int length, int width, uint32_t color);
void pointNeedle(Needle& needle, int angle);

// Graduations, chiffres (en milliers) et zone rouge d'un compte-tours selon maxRpm.
// labelEvery : un chiffre toutes les n grandes graduations (petits cadrans).
// minTop : fin d'echelle minimale, en milliers de tr/min ; labelFactor : 10 pour des chiffres en centaines.
// Renvoie la fin de l'echelle en tr/min
struct TachLabels {
  char text[12][4];
  const char* list[13];
};
int configureTach(lv_obj_t* dial, lv_scale_section_t* redZone, float maxRpm, TachLabels& labels, bool labelZero,
                  int labelEvery = 1, int minTop = 8, int labelFactor = 1);

// Texte du rapport : R, N, 1, 2...
void gearText(int gear, char* text, size_t size);

// Segments d'afficheur (barregraphes, chiffres 7 segments) : rectangles pleins dessines par un seul objet
// LVGL sur tout l'ecran, car un objet par segment ne tiendrait pas en RAM. Seuls les segments qui changent
// de couleur sont redessines. Un seul jeu existe a la fois, partage par les tableaux qui s'en servent
namespace Segments {
// A appeler au debut de build(), avant les autres objets (dessines par-dessus) : oublie les anciens segments
void begin();
// Renvoie le numero du segment
int add(int x, int y, int w, int h, uint32_t color);
void set(int i, uint32_t color);
int count();  // numero du prochain segment ajoute
// Chiffre 7 segments eteint (couleur ghost) ; renvoie le numero du premier de ses 7 segments,
// dans l'ordre a (haut), b, c, d (bas), e, f, g (milieu)
int addDigit(int x, int y, int w, int h, int stroke, uint32_t ghost);
// Chiffres, '-', 'r' et 'n' ; tout autre caractere eteint le chiffre
void showDigit(int first, char c, uint32_t on, uint32_t ghost);
}  // namespace Segments

}  // namespace Ui
}  // namespace Dashboard
