#include <stdio.h>
#include <string.h>
#include "ui.h"

// Tableau "Clio" inspire du combine de la Renault Clio 2 RS : deux cadrans noirs cercles d'un epais anneau
// argent, aiguilles rouges, compte-tours a gauche (en centaines, jusqu'a 8 000 tr/min) et compteur a droite.
// Au centre, en haut, un panneau sombre avec l'essence (aiguille a gauche, echelle a droite) et la
// temperature d'eau (l'inverse), face a face ; dessous, sur une plaque argent, le pave noir des voyants,
// dont le STOP rouge des alertes graves. Le petit LCD du bas du compteur montre le rapport engage.
namespace Dashboard {
namespace Clio {
using namespace Ui;

static const uint32_t NEEDLE = 0xFF1800;
static const uint32_t HUB = 0x000000;
static const uint32_t LCD_BG = 0x1C1000;
static const uint32_t LCD_TEXT = 0xFFA000;

// Couleurs de jour et de nuit : la nuit, chiffres eclaires en orange, l'argent et le gris s'assombrissent
static uint32_t marks() { return dayNight(WHITE, 0xFF8000); }  // graduations et chiffres
static uint32_t faint() { return dayNight(GREY, 0x804000); }  // unites
static uint32_t face() { return dayNight(0x080808, 0x000000); }
static uint32_t silver() { return dayNight(0x909090, 0x282420); }
static uint32_t plate() { return dayNight(0x505048, 0x181614); }  // plaque argent autour du pave de voyants, moins lumineuse que les anneaux
static uint32_t panelColor() { return dayNight(0x181818, 0x080808); }  // panneau sombre de l'essence et de l'eau
static uint32_t hubRing() { return dayNight(0x404040, 0x282420); }

// Geometrie (pixels) ; angles en degres, 0 = 3 heures, sens horaire
static const int DIAL_SIZE = 50, DIAL_Y = 7, RING = 3;
static const int TACH_X = 0, SPEEDO_X = 78;  // centres (25, 32) et (103, 32)
static const int DIAL_START = 120, DIAL_SWEEP = 270;  // de 7 heures a 4 heures
static const int GAUGE_RADIUS = 13, GAUGE_Y = 12;
static const int FUEL_X = 44, WATER_X = 83;  // pivots des aiguilles
static const int FUEL_EMPTY = 45, FUEL_SWEEP = 105;   // echelle a droite : vide en bas, plein en haut
static const int WATER_COLD = 135, WATER_SWEEP = 105;  // echelle a gauche : froid en bas, chaud en haut
static const int LAMPS_X = 51, LAMPS_Y = 25, LAMPS_W = 26, LAMPS_H = 38;  // pave des voyants

static int speedMax;  // km/h ou mph, selon les unites : fin de l'echelle du compteur
static const float WATER_MIN = 50, WATER_MAX = 130;
static const float WATER_HOT = 110;
static const float OIL_HOT = 130;
static const float FUEL_LOW = 0.1f;

static float maxRpm = DEFAULT_MAX_RPM;
static int tachTop;
static TachLabels tachLabels;
static lv_obj_t* tach;
static lv_scale_section_t* redZone;
static Needle rpmNeedle, speedNeedle, fuelNeedle, waterNeedle;
static lv_obj_t *gearText, *waterIcon;
static lv_obj_t *lampStop, *signalLeft, *signalRight, *lampFuel, *fullBeam, *lampTc, *lampAbs, *lampBattery, *lampOil,
    *handbrake;

static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

static void makeHub(int cx, int cy, int size) { makeDisc(cx - size / 2, cy - size / 2, size, HUB, 1, hubRing()); }

// Cadran noir dans son anneau argent ; renvoie l'echelle, posee a l'interieur de l'anneau.
// labelPad : ecart des chiffres (pad_radial LVGL), plus negatif = plus pres des graduations
static lv_obj_t* makeDial(int x, int ticks, int majorEvery, int labelPad) {
  makeDisc(x, DIAL_Y, DIAL_SIZE, face(), RING, silver());
  const int size = DIAL_SIZE - 2 * RING;
  lv_obj_t* s = makeScale(x + RING, DIAL_Y + RING, size, DIAL_START, DIAL_SWEEP, ticks, majorEvery, 4, 2, marks());
  lv_obj_set_style_pad_radial(s, labelPad, LV_PART_INDICATOR);
  lv_scale_set_label_show(s, true);
  return s;
}

// En centaines de tr/min comme sur la voiture, mais 20, 40, 60 et 80 seulement : tous se toucheraient
static void configure() { tachTop = configureTach(tach, redZone, maxRpm, tachLabels, false, 2, 8, 10); }

static void makeTach() {
  const int cx = TACH_X + DIAL_SIZE / 2, cy = DIAL_Y + DIAL_SIZE / 2;
  tach = makeDial(TACH_X, 17, 2, -12);
  redZone = addSection(tach, RED, 0, true);  // graduations et chiffres rouges, sans arc
  configure();
  makeText(cx - 9, cy - 9, 16, fontTiny, faint(), LV_TEXT_ALIGN_CENTER, "x100");
  makeNeedle(rpmNeedle, cx, cy, 19, 2, NEEDLE);
  makeHub(cx, cy, 7);
}

static void makeSpeedometer() {
  // Pas de 0, comme sur la voiture ; un chiffre tous les 60 km/h ou 40 mph (aux memes angles) :
  // davantage de nombres a trois chiffres ne tiendraient pas
  static const char* LABELS[] = {"", "60", "120", "180", "240", nullptr};
  static const char* LABELS_MPH[] = {"", "40", "80", "120", "160", nullptr};
  const int cx = SPEEDO_X + DIAL_SIZE / 2, cy = DIAL_Y + DIAL_SIZE / 2;
  bool mph = Units::imperial();
  speedMax = mph ? 160 : 240;
  // Une graduation tous les 10 km/h ou 10 mph
  lv_obj_t* s = makeDial(SPEEDO_X, speedMax / 10 + 1, mph ? 4 : 6, -10);
  lv_scale_set_range(s, 0, speedMax);
  lv_scale_set_text_src(s, mph ? LABELS_MPH : LABELS);
  makeText(cx - 11, cy + 5, 16, fontTiny, faint(), LV_TEXT_ALIGN_CENTER, Units::speedUnit());

  // LCD du bas du cadran : le rapport. Cree avant l'aiguille, qui passe au-dessus
  makeBox(cx - 6, cy + 11, 12, 10, LCD_BG);
  gearText = makeText(cx - 6, cy + 12, 12, lv_font_unscii_8, LCD_TEXT, LV_TEXT_ALIGN_CENTER, "N");

  makeNeedle(speedNeedle, cx, cy, 19, 2, NEEDLE);
  makeHub(cx, cy, 7);
}

// Essence et eau : deux quarts de cadran face a face sur le panneau sombre, leurs icones entre les deux
static void makeGauges() {
  makeBox(36, 0, 56, 23, panelColor());
  const int size = 2 * GAUGE_RADIUS + 1;

  // Echelle tracee de haut en bas (sens horaire) : la reserve est a la fin
  lv_obj_t* fuel = makeScale(FUEL_X - GAUGE_RADIUS, GAUGE_Y - GAUGE_RADIUS, size, FUEL_EMPTY - FUEL_SWEEP + 360, FUEL_SWEEP,
                             5, 2, 4, 2, marks());
  lv_scale_set_range(fuel, 0, 100);
  lv_scale_set_section_range(fuel, addSection(fuel, RED, 0, true), 100 - (int)(FUEL_LOW * 100), 100);
  makeText(58, GAUGE_Y + 3, 8, fontIcons, marks(), LV_TEXT_ALIGN_LEFT, "f");

  lv_obj_t* water = makeScale(WATER_X - GAUGE_RADIUS, GAUGE_Y - GAUGE_RADIUS, size, WATER_COLD, WATER_SWEEP, 5, 2, 4, 2,
                              marks());
  lv_scale_set_range(water, (int)WATER_MIN, (int)WATER_MAX);
  lv_scale_set_section_range(water, addSection(water, RED, 0, true), (int)WATER_HOT, (int)WATER_MAX);
  waterIcon = makeText(65, GAUGE_Y + 3, 8, fontIcons, marks(), LV_TEXT_ALIGN_LEFT, "e");

  makeNeedle(fuelNeedle, FUEL_X, GAUGE_Y, GAUGE_RADIUS - 2, 1, NEEDLE);
  makeNeedle(waterNeedle, WATER_X, GAUGE_Y, GAUGE_RADIUS - 2, 1, NEEDLE);
  makeHub(FUEL_X, GAUGE_Y, 5);
  makeHub(WATER_X, GAUGE_Y, 5);
}

// Pave noir des voyants, rangee par rangee comme sur la voiture
static void makeLamps() {
  makeBox(LAMPS_X, LAMPS_Y, LAMPS_W, LAMPS_H, HUB);
  const int x0 = LAMPS_X, x1 = LAMPS_X + 9, x2 = LAMPS_X + 18;  // trois icones de 8 pixels
  lampStop = makeText(LAMPS_X + 1, LAMPS_Y + 3, 16, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "STOP");
  fullBeam = makeText(x2, LAMPS_Y + 2, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "d");
  signalLeft = makeText(x0, LAMPS_Y + 11, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "a");
  lampFuel = makeText(x1, LAMPS_Y + 11, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "f");
  signalRight = makeText(x2, LAMPS_Y + 11, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "b");
  lampTc = makeText(LAMPS_X + 2, LAMPS_Y + 21, 8, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "TC");
  lampAbs = makeText(LAMPS_X + 12, LAMPS_Y + 21, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "ABS");
  lampBattery = makeText(x0, LAMPS_Y + 29, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "g");
  lampOil = makeText(x1, LAMPS_Y + 29, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "h");
  handbrake = makeText(x2, LAMPS_Y + 29, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "c");
}

static void build() {
  // La plaque argent et le panneau sombre d'abord : les anneaux des cadrans passent devant
  makeBox(30, 23, 68, 41, plate());
  makeGauges();
  makeTach();
  makeSpeedometer();
  makeLamps();
}

static void reset() {
  maxRpm = DEFAULT_MAX_RPM;
  configure();
}

static void render(const OutGauge::Data& d, uint32_t nowMs) {
  char text[12];

  if (d.rpm > maxRpm) {
    maxRpm = d.rpm;
    configure();
  }
  pointNeedle(rpmNeedle, DIAL_START + (int)(DIAL_SWEEP * clamp01(d.rpm / tachTop)));
  float speed = Units::speed(d.speedKmh);
  pointNeedle(speedNeedle, DIAL_START + (int)(DIAL_SWEEP * clamp01(speed / speedMax)));
  pointNeedle(fuelNeedle, FUEL_EMPTY - (int)(FUEL_SWEEP * clamp01(d.fuel)));
  pointNeedle(waterNeedle, WATER_COLD + (int)(WATER_SWEEP * clamp01((d.waterTemp - WATER_MIN) / (WATER_MAX - WATER_MIN))));

  // Rapport (rouge en marche arriere) ; clignote en rouge quand le jeu demande de passer le rapport superieur
  Ui::gearText(d.gear, text, sizeof(text));
  if (strlen(text) > 1) strcpy(text, "+");  // camions : pas la place pour deux chiffres
  setText(gearText, text);
  bool shift = (d.lights & OutGauge::LIGHT_SHIFT) && (nowMs / 100) % 2;
  setTextColor(gearText, shift || d.gear < 0 ? RED : LCD_TEXT);

  bool waterHot = d.waterTemp >= WATER_HOT, oilHot = d.oilTemp >= OIL_HOT;
  setTextColor(waterIcon, waterHot ? RED : marks());
  setTextColor(lampStop, waterHot || oilHot ? RED : OFF);
  setTextColor(lampFuel, d.fuel < FUEL_LOW ? AMBER : OFF);
  setTextColor(signalLeft, d.lights & OutGauge::LIGHT_SIGNAL_L ? GREEN : OFF);
  setTextColor(signalRight, d.lights & OutGauge::LIGHT_SIGNAL_R ? GREEN : OFF);
  setTextColor(fullBeam, d.lights & OutGauge::LIGHT_FULLBEAM ? BLUE : OFF);
  setTextColor(handbrake, d.lights & OutGauge::LIGHT_HANDBRAKE ? RED : OFF);
  setTextColor(lampAbs, d.lights & OutGauge::LIGHT_ABS ? AMBER : OFF);
  setTextColor(lampTc, d.lights & OutGauge::LIGHT_TC ? AMBER : OFF);
  setTextColor(lampBattery, d.lights & OutGauge::LIGHT_BATTERY ? RED : OFF);
  setTextColor(lampOil, (d.lights & OutGauge::LIGHT_OIL) || oilHot ? RED : OFF);
}

}  // namespace Clio

const Layout CLIO = {"renault-clio-2-rs", {"Renault Clio 2 RS", "Renault Clio 2 RS"}, Clio::build, Clio::render, Clio::reset, true};

}  // namespace Dashboard
