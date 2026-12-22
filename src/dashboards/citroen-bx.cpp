#include <stdio.h>
#include <string.h>
#include "ui.h"

// Tableau "BX" inspire du combine Veglia de la Citroen BX : des panneaux noirs juxtaposes, traverses par de fins
// reperes en croix, graduations et chiffres blancs, aiguilles orange sur de gros moyeux.
//   a gauche : huile en haut, essence en bas, avec leur zone rouge
//   puis     : le compteur jusqu'a 220, avec son totaliseur a tambours sous le moyeu (distance parcourue depuis
//              le debut de la partie, dixiemes sur fond rouge)
//   au centre : la colonne des sept voyants, chacun dans son cadre arrondi
//   puis     : le compte-tours en centaines de tr/min, avec sa bande rouge et le rapport engage sous le moyeu
//   a droite : les voyants ABS, TC et eau, dans les memes cadres. Comme sur la voiture, l'eau n'a pas de jauge
// Le jeu ne transmet pas le niveau d'huile, que montre la jauge de la voiture : elle indique sa temperature.
namespace Dashboard {
namespace Bx {
using namespace Ui;

static const uint32_t NEEDLE = 0xFF6800;
static const uint32_t DRUM = 0x282828, DRUM_TENTH = 0xA01818;

// Couleurs de jour et de nuit : la nuit, graduations, chiffres et reperes eclaires en vert
static uint32_t marks() { return dayNight(WHITE, 0x40FF60); }  // graduations et chiffres
static uint32_t faint() { return dayNight(GREY, 0x186828); }  // unites
static uint32_t minor() { return dayNight(0x909090, 0x20A038); }  // petites graduations
static uint32_t seam() { return dayNight(0x383838, 0x101010); }  // joints entre les panneaux
static uint32_t cross() { return dayNight(0x404040, 0x103818); }  // reperes en croix
static uint32_t frame() { return dayNight(0x404040, 0x103818); }  // cadres des voyants
static uint32_t hub() { return dayNight(0x303030, 0x181818); }

// Geometrie (pixels) ; angles en degres, 0 = 3 heures, sens horaire
static const int CY = 32;
static const int DIAL_R = 21;                           // cadrans de 43 pixels
static const int SPEEDO_CX = 37, TACH_CX = 90;
static const int SPEEDO_START = 106, SPEEDO_SWEEP = 304;  // 0 presque en bas, 120 en haut, 220 a 5 heures
static const int TACH_START = 150, TACH_SWEEP = 243;
static const int SEAM_LEFT = 15, SEAM_RIGHT = 112;
static const int LAMPS_X = 59, LAMP_W = 10, LAMP_H = 9;  // sept cadres empiles sur toute la hauteur
static const int RIGHT_X = 113, RIGHT_W = 15;
static const int GAUGE_CX = 7, GAUGE_R = 11, OIL_CY = 24, FUEL_CY = 48;
static const int GAUGE_START = 230, GAUGE_SWEEP = 80;

static int speedMax;  // km/h ou mph, selon les unites
static const int TACH_MIN_TOP = 7;  // 7000 tr/min
static const float OIL_MIN = 50, OIL_MAX = 150;
static const float WATER_HOT = 110;
static const float OIL_HOT = 130;
static const float FUEL_LOW = 0.1f;

static float maxRpm = DEFAULT_MAX_RPM;
static int tachTop;
static TachLabels tachLabels;
static lv_obj_t* tach;
static lv_scale_section_t* redZone;
static float tripKm = 0;
static uint32_t lastMs = 0;
static Needle speedNeedle, rpmNeedle, oilNeedle, fuelNeedle;
static lv_obj_t *odoText, *odoTenth, *gearLabel, *oilIcon, *fuelIcon;
static lv_obj_t *signalLeft, *signalRight, *fullBeam, *handbrake, *lampBattery, *lampOil, *lampFuel;
static lv_obj_t *lampAbs, *lampTc, *lampWater;

static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

static void makeHub(int cx, int cy, int size) { makeDisc(cx - size / 2, cy - size / 2, size, hub(), 0, 0); }

// Cadre d'un pixel aux coins coupes
static void addFrame(int x, int y, int w, int h) {
  Segments::add(x + 1, y, w - 2, 1, frame());
  Segments::add(x + 1, y + h - 1, w - 2, 1, frame());
  Segments::add(x, y + 1, 1, h - 2, frame());
  Segments::add(x + w - 1, y + 1, 1, h - 2, frame());
}

// Joints et reperes en croix : des segments, bien plus legers en RAM que des objets LVGL
static void addPanels() {
  Segments::begin();
  Segments::add(SEAM_LEFT, 0, 1, 64, seam());
  Segments::add(SEAM_RIGHT, 0, 1, 64, seam());
  static const int DIALS[] = {SPEEDO_CX, TACH_CX};
  for (int cx : DIALS) {
    Segments::add(cx, 1, 1, CY - DIAL_R - 3, cross());
    Segments::add(cx - 9, CY, 19, 1, cross());
  }
  Segments::add(1, 31, 13, 1, cross());
  Segments::add(RIGHT_X + 1, 31, 13, 1, cross());
  Segments::add(RIGHT_X + 7, 25, 1, 13, cross());
}

static lv_obj_t* makeDial(int cx, int start, int sweep, int ticks, int labelPad) {
  lv_obj_t* s = makeScale(cx - DIAL_R, CY - DIAL_R, 2 * DIAL_R + 1, start, sweep, ticks, 2, 4, 2, marks());
  lv_obj_set_style_line_color(s, lv_color_hex(minor()), LV_PART_ITEMS);
  lv_obj_set_style_pad_radial(s, labelPad, LV_PART_INDICATOR);
  lv_scale_set_label_show(s, true);
  return s;
}

static void makeSpeedometer() {
  // Une grande graduation tous les 20 comme sur la voiture, mais un chiffre sur deux : les autres ne tiendraient pas
  static const char* LABELS[] = {"", "", "40", "", "80", "", "120", "", "160", "", "200", "", nullptr};
  static const char* LABELS_MPH[] = {"", "", "40", "", "80", "", "120", "", nullptr};
  bool mph = Units::imperial();
  speedMax = mph ? 140 : 220;
  lv_obj_t* s = makeDial(SPEEDO_CX, SPEEDO_START, SPEEDO_SWEEP, speedMax / 10 + 1, -10);
  lv_scale_set_range(s, 0, speedMax);
  lv_scale_set_text_src(s, mph ? LABELS_MPH : LABELS);
  makeText(SPEEDO_CX - 7, 57, 16, fontTiny, faint(), LV_TEXT_ALIGN_CENTER, Units::speedUnit());

  // Totaliseur a tambours, a la place du compteur journalier de la voiture
  makeBox(SPEEDO_CX - 11, CY + 9, 17, 7, DRUM);
  makeBox(SPEEDO_CX + 6, CY + 9, 5, 7, DRUM_TENTH);
  odoText = makeText(SPEEDO_CX - 10, CY + 10, 16, fontTiny, marks(), LV_TEXT_ALIGN_LEFT, "0000");
  odoTenth = makeText(SPEEDO_CX + 7, CY + 10, 4, fontTiny, marks(), LV_TEXT_ALIGN_LEFT, "0");

  makeNeedle(speedNeedle, SPEEDO_CX, CY, 19, 2, NEEDLE);
  makeHub(SPEEDO_CX, CY, 9);
}

static void configure() {
  // 0, 20, 40 et 60 seulement : avec tous ceux de la voiture, les chiffres se toucheraient
  tachTop = configureTach(tach, redZone, maxRpm, tachLabels, true, 2, TACH_MIN_TOP, 10);
}

static void makeTach() {
  tach = makeDial(TACH_CX, TACH_START, TACH_SWEEP, 15, -10);
  redZone = addSection(tach, RED, 3, false);  // bande rouge, sous les graduations blanches
  configure();
  gearLabel = makeText(TACH_CX - 8, CY + 9, 17, fontGearSmall, marks(), LV_TEXT_ALIGN_CENTER, "N");
  makeText(TACH_CX - 15, 57, 32, fontTiny, faint(), LV_TEXT_ALIGN_CENTER, I18n::tr("rpmx100", "trx100"));
  makeNeedle(rpmNeedle, TACH_CX, CY, 19, 2, NEEDLE);
  makeHub(TACH_CX, CY, 9);
}

// Petite jauge : arc au-dessus du pivot
static lv_obj_t* makeGauge(int cy, Needle& needle) {
  lv_obj_t* s = makeScale(GAUGE_CX - GAUGE_R, cy - GAUGE_R, 2 * GAUGE_R + 1, GAUGE_START, GAUGE_SWEEP, 5, 2, 4, 2, marks());
  lv_obj_set_style_arc_width(s, 1, LV_PART_MAIN);
  lv_obj_set_style_arc_color(s, lv_color_hex(minor()), LV_PART_MAIN);
  makeNeedle(needle, GAUGE_CX, cy, 9, 1, NEEDLE);
  makeHub(GAUGE_CX, cy, 5);
  return s;
}

static void makeGauges() {
  oilIcon = makeText(GAUGE_CX - 4, 3, 8, fontIcons, marks(), LV_TEXT_ALIGN_LEFT, "h");
  lv_obj_t* oil = makeGauge(OIL_CY, oilNeedle);
  lv_scale_set_range(oil, (int)OIL_MIN, (int)OIL_MAX);
  lv_scale_set_section_range(oil, addSection(oil, RED, 3, true), (int)OIL_HOT, (int)OIL_MAX);
  lv_obj_t* fuel = makeGauge(FUEL_CY, fuelNeedle);
  lv_scale_set_range(fuel, 0, 100);
  lv_scale_set_section_range(fuel, addSection(fuel, RED, 3, true), 0, (int)(FUEL_LOW * 100));
  fuelIcon = makeText(GAUGE_CX - 2, 54, 8, fontIcons, marks(), LV_TEXT_ALIGN_LEFT, "f");
}

static lv_obj_t* makeColumnLamp(int row, const char* symbol) {
  addFrame(LAMPS_X, row * LAMP_H, LAMP_W, LAMP_H);
  return makeText(LAMPS_X + 1, row * LAMP_H + 1, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, symbol);
}

static void makeLamps() {
  signalLeft = makeColumnLamp(0, "a");
  signalRight = makeColumnLamp(1, "b");
  fullBeam = makeColumnLamp(2, "d");
  handbrake = makeColumnLamp(3, "c");
  lampBattery = makeColumnLamp(4, "g");
  lampOil = makeColumnLamp(5, "h");
  lampFuel = makeColumnLamp(6, "f");

  addFrame(RIGHT_X, 4, RIGHT_W, 9);
  lampAbs = makeText(RIGHT_X + 2, 6, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "ABS");
  addFrame(RIGHT_X, 15, RIGHT_W, 9);
  lampTc = makeText(RIGHT_X + 4, 17, 8, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "TC");
  addFrame(RIGHT_X, 41, RIGHT_W, 11);
  lampWater = makeText(RIGHT_X + 6, 43, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "e");
}

static void build() {
  addPanels();
  makeSpeedometer();
  makeTach();
  makeGauges();
  makeLamps();
}

static void reset() {
  maxRpm = DEFAULT_MAX_RPM;
  configure();
  tripKm = 0;
  lastMs = 0;
}

static void render(const OutGauge::Data& d, uint32_t nowMs) {
  char text[12];

  if (d.rpm > maxRpm) {
    maxRpm = d.rpm;
    configure();
  }
  pointNeedle(speedNeedle, SPEEDO_START + (int)(SPEEDO_SWEEP * clamp01(Units::speed(d.speedKmh) / speedMax)));
  pointNeedle(rpmNeedle, TACH_START + (int)(TACH_SWEEP * clamp01(d.rpm / tachTop)));
  pointNeedle(oilNeedle, GAUGE_START + (int)(GAUGE_SWEEP * clamp01((d.oilTemp - OIL_MIN) / (OIL_MAX - OIL_MIN))));
  pointNeedle(fuelNeedle, GAUGE_START + (int)(GAUGE_SWEEP * clamp01(d.fuel)));

  if (lastMs != 0 && nowMs - lastMs < 1000) tripKm += d.speedKmh * (nowMs - lastMs) / 3600000.0f;
  lastMs = nowMs;
  int tenths = (int)(Units::distance(tripKm) * 10) % 100000;
  snprintf(text, sizeof(text), "%04d", tenths / 10);
  setText(odoText, text);
  snprintf(text, sizeof(text), "%d", tenths % 10);
  setText(odoTenth, text);

  // Rapport (rouge en marche arriere) ; clignote en rouge quand le jeu demande de passer le rapport superieur
  Ui::gearText(d.gear, text, sizeof(text));
  if (strlen(text) > 1) strcpy(text, "+");  // camions : pas la place pour deux chiffres
  setText(gearLabel, text);
  bool shift = (d.lights & OutGauge::LIGHT_SHIFT) && (nowMs / 100) % 2;
  setTextColor(gearLabel, shift || d.gear < 0 ? RED : marks());

  bool oilHot = d.oilTemp >= OIL_HOT, fuelLow = d.fuel < FUEL_LOW;
  setTextColor(oilIcon, oilHot ? RED : marks());
  setTextColor(fuelIcon, fuelLow ? RED : marks());

  setTextColor(signalLeft, d.lights & OutGauge::LIGHT_SIGNAL_L ? GREEN : OFF);
  setTextColor(signalRight, d.lights & OutGauge::LIGHT_SIGNAL_R ? GREEN : OFF);
  setTextColor(fullBeam, d.lights & OutGauge::LIGHT_FULLBEAM ? BLUE : OFF);
  setTextColor(handbrake, d.lights & OutGauge::LIGHT_HANDBRAKE ? RED : OFF);
  setTextColor(lampBattery, d.lights & OutGauge::LIGHT_BATTERY ? RED : OFF);
  setTextColor(lampOil, (d.lights & OutGauge::LIGHT_OIL) || oilHot ? RED : OFF);
  setTextColor(lampFuel, fuelLow ? AMBER : OFF);
  setTextColor(lampAbs, d.lights & OutGauge::LIGHT_ABS ? AMBER : OFF);
  setTextColor(lampTc, d.lights & OutGauge::LIGHT_TC ? AMBER : OFF);
  setTextColor(lampWater, d.waterTemp >= WATER_HOT ? RED : OFF);
}

}  // namespace Bx

const Layout CITROEN_BX = {"citroen-bx", {"Citroën BX", "Citroën BX"}, Bx::build, Bx::render, Bx::reset, true};

}  // namespace Dashboard
