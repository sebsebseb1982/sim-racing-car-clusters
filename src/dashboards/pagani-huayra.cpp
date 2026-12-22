#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "ui.h"

// Tableau inspire du combine de la Pagani Huayra : deux grands cadrans ronds cercles de chrome, chiffres et
// graduations vert d'eau lumineux, aiguilles chromees a pointe rouge, au repos a 6 heures. Le compte-tours
// (a gauche) tourne dans le sens horaire, le compteur (a droite) dans l'autre sens, comme sur la voiture.
// Au centre, l'ecran couleur cercle de bleu : heure, vitesse, rapport, temperature d'huile, trajet.
// Dans les coins du bas, deux petits cadrans : eau (gauche) et essence (droite). Comme sur la voiture, des
// voyants occupent le quart sans echelle de chaque grand cadran ; les autres sont sous les cadrans.
namespace Dashboard {
namespace Pagani {
using namespace Ui;

static const uint32_t GLOW = 0x30FFC0;        // chiffres et graduations
static const uint32_t GLOW_DIM = 0x189070;    // graduations et icones des petits cadrans
static const uint32_t FACE = 0x101C1C;
static const uint32_t LAMP_OFF = 0x000000;    // voyants eteints dans les cadrans : trous noirs
static const uint32_t CHROME = 0xA8A8A8;
static const uint32_t NEEDLE = 0xE0E0E0, NEEDLE_TIP = 0xFF2020;
static const uint32_t SCREEN_BG = 0x000C20, SCREEN_FRAME = 0x40A0FF, SCREEN_BAR = 0x1050B0;
static const uint32_t SCREEN_DIM = 0x80A0C0;

// Cadrans : diametre 48, centres (24, 24) et (104, 24) ; aiguilles au repos a 6 heures (90 degres)
static const int DIAL = 48, BEZEL = 2;
static const int TACH_X = 0, SPEEDO_X = 80, DIAL_Y = 0;
static const int REST = 90, SWEEP = 280;
static int speedMax;  // km/h ou mph, selon les unites
static const int NEEDLE_LENGTH = 18, TIP = 6;  // longueur totale, dont la pointe rouge
// Petits cadrans : centres (10, 53) et (117, 53), devant les grands
static const int SMALL = 21, SMALL_Y = 43, WATER_X = 0, FUEL_X = 107;
static const int SMALL_START = 200, SMALL_SWEEP = 140;  // arc en haut, de gauche a droite

static const float WATER_MIN = 50, WATER_MAX = 130;
static const float WATER_HOT = 110;
static const float OIL_HOT = 130;
static const float FUEL_LOW = 0.1f;

struct Pointer {
  Needle tip, body;  // la tige chromee couvre l'aiguille rouge, sauf sa pointe
};

static float maxRpm = DEFAULT_MAX_RPM;
static int tachTop;
static TachLabels tachLabels;
static lv_obj_t* tach;
static lv_scale_section_t* redZone;
static Pointer rpmPointer, speedPointer;
static Needle waterNeedle, fuelNeedle;
static float tripKm = 0;
static uint32_t lastMs = 0;
static lv_obj_t *clockText, *speedText, *gearText, *oilText, *tripText;
static lv_obj_t *signalLeft, *signalRight, *handbrake, *fullBeam, *lampAbs, *lampTc, *lampBattery, *lampOil, *fuelIcon, *waterIcon;

static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

// Fond, cerclage chrome et echelle (graduations vertes, chiffres a l'interieur)
static lv_obj_t* makeDial(int x, int rotation, int ticks) {
  makeDisc(x, DIAL_Y, DIAL, FACE, BEZEL, CHROME);
  lv_obj_t* s = makeScale(x + BEZEL, DIAL_Y + BEZEL, DIAL - 2 * BEZEL, rotation, SWEEP, ticks, 2, 3, 1, GLOW);
  lv_obj_set_style_pad_radial(s, -11, LV_PART_INDICATOR);  // chiffres a 15 px du centre
  lv_scale_set_label_show(s, true);
  return s;
}

static void makePointer(Pointer& p, int x) {
  const int cx = x + DIAL / 2, cy = DIAL_Y + DIAL / 2;
  makeNeedle(p.tip, cx, cy, NEEDLE_LENGTH, 2, NEEDLE_TIP);
  makeNeedle(p.body, cx, cy, NEEDLE_LENGTH - TIP, 2, NEEDLE);
  makeDisc(cx - 3, cy - 3, 7, CHROME, 0, 0);
}

static void point(Pointer& p, int angle) {
  pointNeedle(p.tip, angle);
  pointNeedle(p.body, angle);
}

// Petit cadran : arc en haut, aiguille depuis le centre, icone dessous
static lv_obj_t* makeSmallDial(int x, Needle& needle, lv_obj_t*& icon, const char* symbol) {
  const int cx = x + SMALL / 2, cy = SMALL_Y + SMALL / 2;
  makeDisc(x, SMALL_Y, SMALL, FACE, 1, CHROME);
  lv_obj_t* s = makeScale(x + 1, SMALL_Y + 1, SMALL - 2, SMALL_START, SMALL_SWEEP, 7, 3, 3, 2, GLOW);
  lv_obj_set_style_line_color(s, lv_color_hex(GLOW_DIM), LV_PART_ITEMS);
  icon = makeText(cx - 2, cy + 2, 8, fontIcons, GLOW_DIM, LV_TEXT_ALIGN_LEFT, symbol);
  makeNeedle(needle, cx, cy, 8, 1, NEEDLE);
  makeDisc(cx - 1, cy - 1, 3, CHROME, 0, 0);
  return s;
}

static lv_obj_t* screenText(int y, const lv_font_t& font, uint32_t color, const char* text) {
  return makeText(49, y, 30, font, color, LV_TEXT_ALIGN_CENTER, text);
}

static void build() {
  // Compte-tours : sens horaire depuis 6 heures, chiffres en milliers
  tach = makeDial(TACH_X, REST, 17);
  redZone = addSection(tach, RED, 0, true);
  tachTop = configureTach(tach, redZone, maxRpm, tachLabels, false);
  makePointer(rpmPointer, TACH_X);

  // Compteur : sens inverse depuis 6 heures, donc echelle tracee a l'envers, de 360 a 0 km/h
  // (ou de 240 a 0 mph) ; une graduation tous les 30 km/h ou 20 mph
  static const char* SPEED_LABELS[] = {"360", "300", "240", "180", "120", "60", "", nullptr};
  static const char* SPEED_LABELS_MPH[] = {"240", "200", "160", "120", "80", "40", "", nullptr};
  speedMax = Units::imperial() ? 240 : 360;
  lv_obj_t* speedo = makeDial(SPEEDO_X, REST - SWEEP + 360, 13);
  lv_scale_set_range(speedo, 0, speedMax);
  lv_scale_set_text_src(speedo, Units::imperial() ? SPEED_LABELS_MPH : SPEED_LABELS);
  makePointer(speedPointer, SPEEDO_X);

  // Ecran central
  makeBox(48, 0, 32, 64, SCREEN_FRAME);
  makeBox(49, 1, 30, 62, SCREEN_BG);
  makeBox(49, 2, 30, 8, SCREEN_BAR);
  clockText = screenText(3, fontTiny, WHITE, "--:--");
  speedText = screenText(13, lv_font_unscii_8, WHITE, "0");
  screenText(23, fontTiny, SCREEN_DIM, Units::speedUnit());
  gearText = screenText(31, fontGear, WHITE, "N");
  oilText = screenText(51, fontTiny, SCREEN_DIM, I18n::tr("OIL --", "HUI --"));
  tripText = screenText(57, fontTiny, SCREEN_DIM, "");

  // Voyants : dans le quart sans echelle des grands cadrans, en bas a droite puis en bas a gauche
  lampBattery = makeText(29, 28, 8, fontIcons, LAMP_OFF, LV_TEXT_ALIGN_LEFT, "g");
  lampOil = makeText(27, 37, 8, fontIcons, LAMP_OFF, LV_TEXT_ALIGN_LEFT, "h");
  lampAbs = makeText(90, 31, 12, fontTiny, LAMP_OFF, LV_TEXT_ALIGN_LEFT, "ABS");
  lampTc = makeText(94, 38, 8, fontTiny, LAMP_OFF, LV_TEXT_ALIGN_LEFT, "TC");
  // et sous les cadrans
  signalLeft = makeText(25, 55, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "a");
  handbrake = makeText(37, 55, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "c");
  fullBeam = makeText(83, 55, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "d");
  signalRight = makeText(95, 55, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "b");

  lv_obj_t* water = makeSmallDial(WATER_X, waterNeedle, waterIcon, "e");
  lv_scale_set_range(water, (int)WATER_MIN, (int)WATER_MAX);
  lv_scale_set_section_range(water, addSection(water, RED, 0, true), (int)WATER_HOT, (int)WATER_MAX);
  lv_obj_t* fuel = makeSmallDial(FUEL_X, fuelNeedle, fuelIcon, "f");
  lv_scale_set_range(fuel, 0, 100);
  lv_scale_set_section_range(fuel, addSection(fuel, RED, 0, true), 0, (int)(FUEL_LOW * 100));
}

static void reset() {
  maxRpm = DEFAULT_MAX_RPM;
  tachTop = configureTach(tach, redZone, maxRpm, tachLabels, false);
  tripKm = 0;
  lastMs = 0;
}

static void render(const OutGauge::Data& d, uint32_t nowMs) {
  char text[12];

  if (d.rpm > maxRpm) {
    maxRpm = d.rpm;
    tachTop = configureTach(tach, redZone, maxRpm, tachLabels, false);
  }
  point(rpmPointer, REST + (int)(SWEEP * clamp01(d.rpm / tachTop)));
  float speed = Units::speed(d.speedKmh);
  point(speedPointer, REST - (int)(SWEEP * clamp01(speed / speedMax)));

  time_t now = time(nullptr);
  if (now < 1600000000) {  // heure pas encore recue par NTP
    strcpy(text, "--:--");
  } else {
    struct tm local;
    localtime_r(&now, &local);
    snprintf(text, sizeof(text), "%d:%02d", local.tm_hour, local.tm_min);
  }
  setText(clockText, text);

  snprintf(text, sizeof(text), "%d", (int)lroundf(speed));
  setText(speedText, text);

  // Rapport ; clignote en rouge quand le jeu demande de passer le rapport superieur
  Ui::gearText(d.gear, text, sizeof(text));
  setText(gearText, text);
  bool shift = (d.lights & OutGauge::LIGHT_SHIFT) && (nowMs / 100) % 2;
  setTextColor(gearText, shift || d.gear < 0 ? RED : WHITE);

  snprintf(text, sizeof(text), "%s %d", I18n::tr("OIL", "HUI"), (int)lroundf(Units::temperature(d.oilTemp)));
  setText(oilText, text);
  setTextColor(oilText, d.oilTemp >= OIL_HOT ? RED : SCREEN_DIM);

  // Trajet : distance parcourue depuis le debut de la partie
  if (lastMs != 0 && nowMs - lastMs < 1000) tripKm += d.speedKmh * (nowMs - lastMs) / 3600000.0f;
  lastMs = nowMs;
  float trip = Units::distance(tripKm);
  if (trip < 1000) snprintf(text, sizeof(text), "%.1f%s", trip, Units::distanceUnit());
  else snprintf(text, sizeof(text), "%d%s", (int)trip % 100000, Units::distanceUnit());
  setText(tripText, text);

  pointNeedle(waterNeedle, SMALL_START + (int)(SMALL_SWEEP * clamp01((d.waterTemp - WATER_MIN) / (WATER_MAX - WATER_MIN))));
  setTextColor(waterIcon, d.waterTemp >= WATER_HOT ? RED : GLOW_DIM);
  pointNeedle(fuelNeedle, SMALL_START + (int)(SMALL_SWEEP * clamp01(d.fuel)));
  setTextColor(fuelIcon, d.fuel < FUEL_LOW ? AMBER : GLOW_DIM);

  setTextColor(signalLeft, d.lights & OutGauge::LIGHT_SIGNAL_L ? GREEN : OFF);
  setTextColor(signalRight, d.lights & OutGauge::LIGHT_SIGNAL_R ? GREEN : OFF);
  setTextColor(handbrake, d.lights & OutGauge::LIGHT_HANDBRAKE ? RED : OFF);
  setTextColor(fullBeam, d.lights & OutGauge::LIGHT_FULLBEAM ? BLUE : OFF);
  setTextColor(lampAbs, d.lights & OutGauge::LIGHT_ABS ? AMBER : LAMP_OFF);
  setTextColor(lampTc, d.lights & OutGauge::LIGHT_TC ? AMBER : LAMP_OFF);
  setTextColor(lampBattery, d.lights & OutGauge::LIGHT_BATTERY ? RED : LAMP_OFF);
  setTextColor(lampOil, d.lights & OutGauge::LIGHT_OIL ? RED : LAMP_OFF);
}

}  // namespace Pagani

const Layout PAGANI = {"pagani-huayra", {"Pagani Huayra", "Pagani Huayra"}, Pagani::build, Pagani::render, Pagani::reset};

}  // namespace Dashboard
