#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "ui.h"

// Tableau "Digifiz" inspire des combines numeriques VDO des annees 80 (Golf 2 GTI) : afficheur vert,
// segments eteints encore visibles en fantome.
//   compte-tours en barregraphe : une courbe qui part du bas a gauche, puis s'aplatit en haut ; chiffres
//   dessous, zone rouge
//   dans le coin au-dessus de la courbe, a la place du logo : le rapport
//   sous la courbe : vitesse en gros chiffres 7 segments ; a droite, eau en barregraphe
//   en bas : voyants sous un filet gris, puis quatre petites fenetres : trajet, heure, huile, essence (R rouge en reserve)
// Les ~90 segments sont dessines par Ui::Segments (un seul objet LVGL pour tous).
namespace Dashboard {
namespace Digifiz {
using namespace Ui;

static const uint32_t VFD = 0x40FF80;        // vert de l'afficheur
static const uint32_t VFD_GHOST = 0x002810;  // segment eteint
static const uint32_t RED_ON = 0xFF2020, RED_GHOST = 0x280000;
static const uint32_t YELLOW_ON = 0xFFD000;
static const uint32_t BOX_BG = 0x001A0A;
static const uint32_t VFD_DIM = 0x208040;    // marque VDO
static const uint32_t RULE = 0x303030;       // filet gris au-dessus des voyants

// ---- Chiffres 7 segments ----

static const int DIGIT_W = 12, DIGIT_H = 22, STROKE = 2;  // vitesse
static const int GEAR_W = 9, GEAR_H = 16;                 // rapport

static int addSegment(int x, int y, int w, int h, uint32_t color) { return Segments::add(x, y, w, h, color); }
static void setSegment(int i, uint32_t color) { Segments::set(i, color); }
static void showDigit(int first, char c, uint32_t on) { Segments::showDigit(first, c, on, VFD_GHOST); }

// ---- Geometrie ----

// Compte-tours : barres de 2 px qui montent en courbe depuis le bas des chiffres de la vitesse, a plat aux
// trois quarts de l'echelle
static const int BARS = 32;
static int barX(int i) { return 2 + 3 * i; }
static int barBottom(int i) {
  float u = 1 - (float)i / (0.75f * (BARS - 1));
  return 7 + (u > 0 ? (int)lroundf(39 * powf(u, 1.5f)) : 0);
}
static const int BAR_H = 7;

static const int WATER_SEGMENTS = 10;  // de bas en haut : 8 verts, 2 rouges ; le filet a leur droite a un bas jaune (froid)
static const float WATER_MIN = 50, WATER_MAX = 130;
static const float WATER_HOT = 110;
static const float OIL_HOT = 130;
static const float FUEL_LOW = 0.1f;
static const int MAX_LABELS = 10;
static const int SPEED_DIGITS = 3, GEAR_DIGITS = 2;

static float maxRpm = DEFAULT_MAX_RPM;
static int topK;  // fin de l'echelle, en milliers de tr/min
static float tripKm = 0;
static uint32_t lastMs = 0;
static int firstBar, firstWater, firstSpeed, firstGear;
static lv_obj_t* labels[MAX_LABELS];
static lv_obj_t *tripText, *clockText, *oilText, *fuelText, *fuelIcon, *reserve, *waterIcon;
static lv_obj_t *signalLeft, *signalRight, *handbrake, *fullBeam, *lampAbs, *lampTc, *lampBattery, *lampOil;

// Chiffres sous les barres, selon l'echelle
static void rescale() {
  topK = (int)((maxRpm + 999) / 1000);
  if (topK < 7) topK = 7;
  int step = topK > MAX_LABELS ? 2 : 1;
  for (int k = 0; k < MAX_LABELS; k++) {
    int value = (k + 1) * step;
    if (value > topK) {
      lv_label_set_text(labels[k], "");
      continue;
    }
    int i = value * BARS / topK - 1;
    lv_label_set_text_fmt(labels[k], "%d", value);
    lv_obj_set_pos(labels[k], barX(i) + 1, barBottom(i) + 2);
  }
}

static lv_obj_t* makeBoxText(int x, int w, lv_text_align_t align, const char* text) {
  makeBox(x, 57, w, 7, BOX_BG);
  return makeText(x + 1, 58, w - 2, fontTiny, VFD, align, text);
}

static void build() {
  Segments::begin();

  firstBar = Segments::count();
  for (int i = 0; i < BARS; i++) {
    addSegment(barX(i), barBottom(i) - BAR_H + 1, 2, BAR_H, VFD_GHOST);
  }
  for (int k = 0; k < MAX_LABELS; k++) labels[k] = makeText(0, 0, 8, fontTiny, VFD, LV_TEXT_ALIGN_LEFT, "");
  makeText(18, 42, 20, fontTiny, VFD, LV_TEXT_ALIGN_LEFT, "x1000");
  makeText(105, 2, 12, fontTiny, VFD_DIM, LV_TEXT_ALIGN_LEFT, "VDO");

  firstGear = Segments::count();
  for (int i = 0; i < GEAR_DIGITS; i++) Segments::addDigit(i * 11, 1, GEAR_W, GEAR_H, STROKE, VFD_GHOST);
  addSegment(45, 21, 48, 26, BOX_BG);  // fenetre de la vitesse, sous ses chiffres
  firstSpeed = Segments::count();
  for (int i = 0; i < SPEED_DIGITS; i++) {
    Segments::addDigit(47 + i * 16, 23, DIGIT_W, DIGIT_H, STROKE, VFD_GHOST);
  }
  makeText(95, 41, 16, fontTiny, VFD, LV_TEXT_ALIGN_LEFT, Units::speedUnit(true));
  addSegment(0, 48, 128, 1, RULE);

  firstWater = Segments::count();
  for (int j = 0; j < WATER_SEGMENTS; j++) {
    addSegment(119, 44 - 4 * j, 6, 3, j >= WATER_SEGMENTS - 2 ? RED_GHOST : VFD_GHOST);
  }
  // Filet fixe a droite des barres : froid, normal, chaud
  addSegment(126, 39, 2, 8, YELLOW_ON);
  addSegment(126, 16, 2, 22, VFD);
  addSegment(126, 8, 2, 7, RED_ON);
  waterIcon = makeText(113, 39, 8, fontIcons, VFD, LV_TEXT_ALIGN_LEFT, "e");

  signalLeft = makeText(0, 50, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "a");
  fullBeam = makeText(10, 50, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "d");
  handbrake = makeText(20, 50, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "c");
  lampAbs = makeText(31, 51, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "ABS");
  lampTc = makeText(45, 51, 8, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "TC");
  lampBattery = makeText(55, 51, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "BAT");
  lampOil = makeText(69, 51, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "OIL");
  signalRight = makeText(120, 50, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "b");

  tripText = makeBoxText(0, 30, LV_TEXT_ALIGN_RIGHT, "");
  clockText = makeBoxText(33, 24, LV_TEXT_ALIGN_CENTER, "--:--");
  oilText = makeBoxText(60, 30, LV_TEXT_ALIGN_CENTER, I18n::tr("OIL --", "HUI --"));
  makeBox(93, 57, 35, 7, BOX_BG);
  fuelIcon = makeText(94, 57, 8, fontIcons, VFD, LV_TEXT_ALIGN_LEFT, "f");
  fuelText = makeText(102, 58, 16, fontTiny, VFD, LV_TEXT_ALIGN_RIGHT, "");
  reserve = makeText(121, 58, 4, fontTiny, BOX_BG, LV_TEXT_ALIGN_LEFT, "R");

  rescale();
}

static void reset() {
  maxRpm = DEFAULT_MAX_RPM;
  tripKm = 0;
  lastMs = 0;
  rescale();
}

static void render(const OutGauge::Data& d, uint32_t nowMs) {
  char text[12];

  if (d.rpm > maxRpm) {
    maxRpm = d.rpm;
    rescale();
  }
  float redStart = maxRpm * RED_ZONE;
  for (int i = 0; i < BARS; i++) {
    float value = (float)i * topK * 1000 / BARS;
    bool red = value + 1000.0f * topK / BARS > redStart;
    bool on = d.rpm > value;
    setSegment(firstBar + i, red ? (on ? RED_ON : RED_GHOST) : (on ? VFD : VFD_GHOST));
  }

  int speed = (int)(Units::speed(d.speedKmh) + 0.5f);
  if (speed > 999) speed = 999;
  snprintf(text, sizeof(text), "%*d", SPEED_DIGITS, speed);
  for (int i = 0; i < SPEED_DIGITS; i++) showDigit(firstSpeed + 7 * i, text[i], VFD);

  // Rapport sur deux chiffres, cadre a droite : r (marche arriere, en rouge), n, 1, 2...
  if (d.gear < 0) strcpy(text, " r");
  else if (d.gear == 0) strcpy(text, " n");
  else snprintf(text, sizeof(text), "%2d", d.gear % 100);
  bool shift = (d.lights & OutGauge::LIGHT_SHIFT) && (nowMs / 100) % 2;
  uint32_t gearColor = d.gear < 0 ? RED_ON : shift ? YELLOW_ON : VFD;
  for (int i = 0; i < GEAR_DIGITS; i++) showDigit(firstGear + 7 * i, text[i], gearColor);

  // En surchauffe, toutes les barres allumees passent au rouge : celles du haut ne s'allument que plus tard
  bool waterHot = d.waterTemp >= WATER_HOT;
  int lit = (int)lroundf(WATER_SEGMENTS * (d.waterTemp - WATER_MIN) / (WATER_MAX - WATER_MIN));
  for (int j = 0; j < WATER_SEGMENTS; j++) {
    bool on = j < lit;
    uint32_t color = on && waterHot ? RED_ON
                     : j >= WATER_SEGMENTS - 2 ? (on ? RED_ON : RED_GHOST)
                                               : (on ? VFD : VFD_GHOST);
    setSegment(firstWater + j, color);
  }
  setTextColor(waterIcon, waterHot ? RED_ON : VFD);

  // Trajet : distance parcourue depuis le debut de la partie
  if (lastMs != 0 && nowMs - lastMs < 1000) tripKm += d.speedKmh * (nowMs - lastMs) / 3600000.0f;
  lastMs = nowMs;
  float trip = Units::distance(tripKm);
  if (trip < 1000) snprintf(text, sizeof(text), "%.1f%s", trip, Units::distanceUnit());
  else snprintf(text, sizeof(text), "%d%s", (int)trip % 100000, Units::distanceUnit());
  setText(tripText, text);

  time_t now = time(nullptr);
  if (now < 1600000000) {  // heure pas encore recue par NTP
    strcpy(text, "--:--");
  } else {
    struct tm local;
    localtime_r(&now, &local);
    snprintf(text, sizeof(text), "%d:%02d", local.tm_hour, local.tm_min);
  }
  setText(clockText, text);

  snprintf(text, sizeof(text), "%s %d", I18n::tr("OIL", "HUI"), (int)lroundf(Units::temperature(d.oilTemp)));
  setText(oilText, text);
  setTextColor(oilText, d.oilTemp >= OIL_HOT ? RED_ON : VFD);

  snprintf(text, sizeof(text), "%d%%", (int)(d.fuel * 100 + 0.5f));
  setText(fuelText, text);
  setTextColor(reserve, d.fuel < FUEL_LOW ? RED_ON : BOX_BG);

  setTextColor(signalLeft, d.lights & OutGauge::LIGHT_SIGNAL_L ? GREEN : OFF);
  setTextColor(signalRight, d.lights & OutGauge::LIGHT_SIGNAL_R ? GREEN : OFF);
  setTextColor(handbrake, d.lights & OutGauge::LIGHT_HANDBRAKE ? RED : OFF);
  setTextColor(fullBeam, d.lights & OutGauge::LIGHT_FULLBEAM ? BLUE : OFF);
  setTextColor(lampAbs, d.lights & OutGauge::LIGHT_ABS ? AMBER : OFF);
  setTextColor(lampTc, d.lights & OutGauge::LIGHT_TC ? AMBER : OFF);
  setTextColor(lampBattery, d.lights & OutGauge::LIGHT_BATTERY ? RED : OFF);
  setTextColor(lampOil, d.lights & OutGauge::LIGHT_OIL ? RED : OFF);
}

}  // namespace Digifiz

const Layout DIGIFIZ = {"volkswagen-golf-mk2-digifiz", {"Volkswagen Golf MK2 (Digifiz)", "Volkswagen Golf MK2 (Digifiz)"}, Digifiz::build, Digifiz::render, Digifiz::reset};

}  // namespace Dashboard
