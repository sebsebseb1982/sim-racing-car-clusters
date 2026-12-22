#include <math.h>
#include <stdio.h>
#include <string.h>
#include "ui.h"

// Tableau "AstraDome" inspire du combine en bulle des Chrysler de 1960 a 1962, eclaire de nuit : tout est
// turquoise sur fond noir (eclairage electroluminescent), avec de petits index clairs.
//   en haut : le compteur en grand arc, chiffres hauts et etroits au-dessus des graduations ; sous son sommet,
//             le totaliseur (distance parcourue depuis le debut de la partie) entre les clignotants
//   a gauche : ampere-metre et essence ; a droite : huile et eau. Quatre petits arcs qui suivent le compteur
//   au centre : le rapport engage ; dans les coins du bas, les voyants
// Le jeu ne transmet ni le courant ni la pression d'huile : l'ampere-metre suit le voyant de batterie
// (cote - s'il est allume) et la jauge d'huile montre la temperature.
// Pas de compte-tours, comme sur la voiture : le rapport clignote quand il faut passer le suivant.
namespace Dashboard {
namespace AstraDome {
using namespace Ui;

static const uint32_t TEAL = 0x10F0D0;
static const uint32_t TEAL_DIM = 0x0A9080;    // petites graduations et arcs des jauges
static const uint32_t POINTER = 0xFF6050;     // index, rose orange comme sur la voiture
static const uint32_t DRUM = 0x102420;        // fond du totaliseur

// Geometrie : tous les arcs ont le meme centre, sous l'ecran. Rayons en pixels ; angles en degres depuis la
// verticale, sens horaire (LVGL : 0 = 3 heures, d'ou TOP)
static const int CX = 64, CY = 72;
static const int TOP = 270;
static const int SPEED_R = 62, SPEED_HALF = 56;  // l'echelle va de -56 a +56 degres
static const int UPPER_R = 50, LOWER_R = 32;     // jauges du haut (AMP, OIL) et du bas (FUEL, TEMP)
static const int DIGIT_W = 3, DIGIT_H = 7;       // chiffres de fontTall

static const float WATER_MIN = 50, WATER_MAX = 130;
static const float OIL_MIN = 50, OIL_MAX = 150;
static const float WATER_HOT = 110;
static const float OIL_HOT = 130;
static const float FUEL_LOW = 0.1f;
static const float AMP_CHARGE = 0.6f, AMP_DISCHARGE = 0.1f;  // positions de l'index de l'ampere-metre

static int speedMax;  // km/h ou mph, selon les unites

// Index : trait court le long d'un rayon, entre les rayons inner et outer (Ui::Needle part du pivot, ici
// hors de l'ecran). Comme elle, l'objet n'occupe que le rectangle du trait
struct Pointer {
  lv_obj_t* line;
  int inner, outer;
  int x1, y1, x2, y2;
  lv_point_precise_t points[2];  // LVGL garde ce pointeur : la structure ne doit pas bouger
};

struct Gauge {
  Pointer pointer;
  lv_obj_t* name;
  int from, sweep;  // degres depuis la verticale
};

static Pointer speedPointer;
static Gauge amp, fuel, oil, water;
static float tripKm = 0;
static uint32_t lastMs = 0;
static lv_obj_t *odoText, *gearLabel, *signalLeft, *signalRight;
static lv_obj_t *fullBeam, *handbrake, *lampAbs, *lampTc, *lampBattery, *lampOil;

static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

static int polarX(float radius, float degrees) { return (int)lroundf(CX + radius * sinf(degrees * 0.0174533f)); }
static int polarY(float radius, float degrees) { return (int)lroundf(CY - radius * cosf(degrees * 0.0174533f)); }

static void makePointer(Pointer& p, int inner, int outer, int width) {
  p.line = makeLine(width, POINTER);
  p.inner = inner;
  p.outer = outer;
  p.x1 = p.y1 = p.x2 = p.y2 = -1;  // le premier movePointer() place l'index
}

static void movePointer(Pointer& p, float degrees) {
  int x1 = polarX(p.inner, degrees), y1 = polarY(p.inner, degrees);
  int x2 = polarX(p.outer, degrees), y2 = polarY(p.outer, degrees);
  if (x1 == p.x1 && y1 == p.y1 && x2 == p.x2 && y2 == p.y2) return;
  p.x1 = x1, p.y1 = y1, p.x2 = x2, p.y2 = y2;
  int x = LV_MIN(x1, x2), y = LV_MIN(y1, y2);
  lv_obj_set_pos(p.line, x, y);
  lv_obj_set_size(p.line, LV_ABS(x2 - x1) + 1, LV_ABS(y2 - y1) + 1);
  p.points[0] = {x1 - x, y1 - y};
  p.points[1] = {x2 - x, y2 - y};
  lv_line_set_points(p.line, p.points, 2);
}

static float speedAngle(float value) { return -SPEED_HALF + 2 * SPEED_HALF * clamp01(value / speedMax); }

// Graduation d'un pixel de large, sans lissage : les traits obliques d'une echelle LVGL, si courts et si
// serres, se fondraient en une bande floue
static void addTick(float degrees, int inner, int outer, uint32_t color) {
  for (int r = inner; r <= outer; r++) Segments::add(polarX(r, degrees), polarY(r, degrees), 1, 1, color);
}

static void makeSpeedometer() {
  // Tous les chiffres de la voiture en mph (0 a 120) ; en km/h, un tous les 20, jusqu'a 200
  bool mph = Units::imperial();
  speedMax = mph ? 120 : 200;
  const int step = mph ? 10 : 20;
  const int count = speedMax / step;
  for (int i = 0; i <= count * 4; i++) {
    bool major = i % 4 == 0;
    addTick(speedAngle(i * step / 4.0f), SPEED_R - (major ? 4 : 2), SPEED_R, major ? TEAL : TEAL_DIM);
  }
  for (int i = 0; i <= count; i++) {
    char text[4];
    snprintf(text, sizeof(text), "%d", i * step);
    int w = (int)strlen(text) * (DIGIT_W + 1) - 1;
    // Chiffres droits : plus ils sont sur le cote, plus leur largeur les eloigne de l'arc
    float a = speedAngle(i * step), rad = a * 0.0174533f;
    float r = SPEED_R + 2 + w / 2.0f * fabsf(sinf(rad)) + DIGIT_H / 2.0f * cosf(rad);
    makeText((int)lroundf(CX + r * sinf(rad) - w / 2.0f), (int)lroundf(CY - r * cosf(rad) - DIGIT_H / 2.0f), w + 1,
             fontTall, TEAL, LV_TEXT_ALIGN_LEFT, text);
  }
  makePointer(speedPointer, SPEED_R - 8, SPEED_R, 2);
}

// Petite jauge : arc gradue, nom dessous, une lettre a chaque bout
static void makeGauge(Gauge& g, int radius, int from, int sweep, const char* name, const char* low, const char* high) {
  g.from = from;
  g.sweep = sweep;
  lv_obj_t* s = makeScale(CX - radius, CY - radius, 2 * radius, TOP + from, sweep, 5, 2, 4, 2, TEAL_DIM);
  lv_obj_set_style_arc_width(s, 1, LV_PART_MAIN);
  lv_obj_set_style_arc_color(s, lv_color_hex(TEAL_DIM), LV_PART_MAIN);
  int w = (int)strlen(name) * 4;
  int middle = from + sweep / 2;
  g.name = makeText(polarX(radius - 10, middle) - w / 2, polarY(radius - 10, middle) - 2, w, fontTiny, TEAL,
                    LV_TEXT_ALIGN_LEFT, name);
  const float gap = 5 * 57.3f / radius;  // les lettres sont a 5 pixels des bouts de l'arc
  makeText(polarX(radius - 2, from - gap) - 1, polarY(radius - 2, from - gap) - 2, 4, fontTiny, TEAL, LV_TEXT_ALIGN_LEFT, low);
  makeText(polarX(radius - 2, from + sweep + gap) - 1, polarY(radius - 2, from + sweep + gap) - 2, 4, fontTiny, TEAL,
           LV_TEXT_ALIGN_LEFT, high);
  makePointer(g.pointer, radius - 5, radius + 1, 2);
}

static void showGauge(Gauge& g, float value) { movePointer(g.pointer, g.from + g.sweep * clamp01(value)); }

static void build() {
  Segments::begin();
  makeSpeedometer();

  makeGauge(amp, UPPER_R, -56, 26, "AMP", "-", "+");
  makeGauge(fuel, LOWER_R, -60, 31, I18n::tr("FUEL", "ESS"), "E", "F");
  makeGauge(oil, UPPER_R, 30, 26, I18n::tr("OIL", "HUI"), "L", "H");
  makeGauge(water, LOWER_R, 29, 31, I18n::tr("TEMP", "EAU"), "C", "H");

  // Totaliseur sous le sommet de l'arc, entre les clignotants
  makeBox(CX - 11, 18, 23, 7, DRUM);
  odoText = makeText(CX - 9, 19, 20, fontTiny, TEAL, LV_TEXT_ALIGN_LEFT, "00000");
  signalLeft = makeText(CX - 20, 18, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "a");
  signalRight = makeText(CX + 14, 18, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "b");
  makeText(CX - 8, 27, 17, fontTiny, TEAL_DIM, LV_TEXT_ALIGN_CENTER, Units::speedUnit(true));

  gearLabel = makeText(CX - 10, 35, 19, fontGear, TEAL, LV_TEXT_ALIGN_CENTER, "N");

  // Voyants dans les coins du bas
  handbrake = makeText(3, 47, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "c");
  lampBattery = makeText(3, 56, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "g");
  lampOil = makeText(15, 56, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "h");
  lampAbs = makeText(103, 57, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "ABS");
  lampTc = makeText(118, 57, 8, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "TC");
  fullBeam = makeText(117, 47, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "d");
}

static void reset() {
  tripKm = 0;
  lastMs = 0;
}

static void render(const OutGauge::Data& d, uint32_t nowMs) {
  char text[12];

  movePointer(speedPointer, speedAngle(Units::speed(d.speedKmh)));  // bute en fin d'echelle

  bool battery = d.lights & OutGauge::LIGHT_BATTERY;
  bool oilHot = d.oilTemp >= OIL_HOT;
  showGauge(amp, battery ? AMP_DISCHARGE : AMP_CHARGE);
  showGauge(fuel, d.fuel);
  showGauge(oil, (d.oilTemp - OIL_MIN) / (OIL_MAX - OIL_MIN));
  showGauge(water, (d.waterTemp - WATER_MIN) / (WATER_MAX - WATER_MIN));
  setTextColor(amp.name, battery ? RED : TEAL);
  setTextColor(fuel.name, d.fuel < FUEL_LOW ? RED : TEAL);
  setTextColor(oil.name, oilHot ? RED : TEAL);
  setTextColor(water.name, d.waterTemp >= WATER_HOT ? RED : TEAL);

  // Totaliseur sans dixiemes, comme sur la voiture
  if (lastMs != 0 && nowMs - lastMs < 1000) tripKm += d.speedKmh * (nowMs - lastMs) / 3600000.0f;
  lastMs = nowMs;
  snprintf(text, sizeof(text), "%05d", (int)Units::distance(tripKm) % 100000);
  setText(odoText, text);

  // Rapport (rouge en marche arriere) ; clignote en rouge quand le jeu demande de passer le rapport superieur
  Ui::gearText(d.gear, text, sizeof(text));
  if (strlen(text) > 1) strcpy(text, "+");  // camions : pas la place pour deux chiffres
  setText(gearLabel, text);
  bool shift = (d.lights & OutGauge::LIGHT_SHIFT) && (nowMs / 100) % 2;
  setTextColor(gearLabel, shift || d.gear < 0 ? RED : TEAL);

  setTextColor(signalLeft, d.lights & OutGauge::LIGHT_SIGNAL_L ? GREEN : OFF);
  setTextColor(signalRight, d.lights & OutGauge::LIGHT_SIGNAL_R ? GREEN : OFF);
  setTextColor(fullBeam, d.lights & OutGauge::LIGHT_FULLBEAM ? BLUE : OFF);
  setTextColor(handbrake, d.lights & OutGauge::LIGHT_HANDBRAKE ? RED : OFF);
  setTextColor(lampAbs, d.lights & OutGauge::LIGHT_ABS ? AMBER : OFF);
  setTextColor(lampTc, d.lights & OutGauge::LIGHT_TC ? AMBER : OFF);
  setTextColor(lampBattery, battery ? RED : OFF);
  setTextColor(lampOil, (d.lights & OutGauge::LIGHT_OIL) || oilHot ? RED : OFF);
}

}  // namespace AstraDome

const Layout ASTRADOME = {"chrysler-astradome", {"Chrysler AstraDome", "Chrysler AstraDome"}, AstraDome::build, AstraDome::render, AstraDome::reset};

}  // namespace Dashboard
