#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "ui.h"

// Tableau inspire du combine de la Pagani Huayra : deux cadrans ronds cercles de chrome, chiffres et
// graduations vert d'eau lumineux, aiguilles chromees a pointe rouge, au repos a 6 heures. Le compte-tours
// (a gauche) tourne dans le sens horaire, le compteur (a droite) dans l'autre sens, comme sur la voiture.
// Au centre, l'ecran couleur cercle de bleu : heure, vitesse, rapport, temperature d'huile, trajet.
// Voyants dans les bandes libres au-dessus des cadrans ; en dessous, eau (gauche) et essence (droite)
// en barregraphes (Ui::Segments).
namespace Dashboard {
namespace Pagani {
using namespace Ui;

static const uint32_t GLOW = 0x30FFC0;        // chiffres et graduations
static const uint32_t GLOW_GHOST = 0x062018;
static const uint32_t FACE = 0x14181C;
static const uint32_t CHROME = 0xA8A8A8;
static const uint32_t NEEDLE = 0xE0E0E0, NEEDLE_TIP = 0xFF2020;
static const uint32_t SCREEN_BG = 0x000C20, SCREEN_FRAME = 0x40A0FF, SCREEN_BAR = 0x1050B0;
static const uint32_t SCREEN_DIM = 0x80A0C0;

// Cadrans : diametre 48, centres (24, 32) et (104, 32) ; aiguilles au repos a 6 heures (90 degres)
static const int DIAL = 48, BEZEL = 2;
static const int TACH_X = 0, SPEEDO_X = 80, DIAL_Y = 8;
static const int REST = 90, SWEEP = 300;
static int speedMax;  // km/h ou mph, selon les unites
static const int NEEDLE_LENGTH = 18, TIP = 6;  // longueur totale, dont la pointe rouge

static const float WATER_MIN = 50, WATER_MAX = 130;
static const float WATER_HOT = 110;
static const float OIL_HOT = 130;
static const float FUEL_LOW = 0.1f;
static const int BAR_SEGMENTS = 12;

struct Pointer {
  Needle tip, body;  // la tige chromee couvre l'aiguille rouge, sauf sa pointe
};

static float maxRpm = DEFAULT_MAX_RPM;
static int tachTop;
static TachLabels tachLabels;
static lv_obj_t* tach;
static lv_scale_section_t* redZone;
static Pointer rpmPointer, speedPointer;
static int waterFirst, fuelFirst;
static float tripKm = 0;
static uint32_t lastMs = 0;
static lv_obj_t *clockText, *speedText, *gearText, *oilText, *tripText;
static lv_obj_t *signalLeft, *signalRight, *handbrake, *fullBeam, *lampAbs, *lampTc, *lampBattery, *lampOil, *fuelIcon;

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

static int addBar(int x) {
  int first = Segments::count();
  for (int i = 0; i < BAR_SEGMENTS; i++) Segments::add(x + 3 * i, 58, 2, 5, GLOW_GHOST);
  return first;
}

static void showBar(int first, float fraction, uint32_t on) {
  int lit = (int)lroundf(BAR_SEGMENTS * clamp01(fraction));
  for (int i = 0; i < BAR_SEGMENTS; i++) Segments::set(first + i, i < lit ? on : GLOW_GHOST);
}

static lv_obj_t* screenText(int y, const lv_font_t& font, uint32_t color, const char* text) {
  return makeText(49, y, 30, font, color, LV_TEXT_ALIGN_CENTER, text);
}

static void build() {
  Segments::begin();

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

  // Voyants, au-dessus des cadrans
  signalLeft = makeText(0, 0, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "a");
  handbrake = makeText(10, 0, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "c");
  lampAbs = makeText(20, 1, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "ABS");
  lampBattery = makeText(34, 1, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "BAT");
  lampTc = makeText(83, 1, 8, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "TC");
  lampOil = makeText(93, 1, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "OIL");
  fullBeam = makeText(108, 0, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "d");
  signalRight = makeText(120, 0, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "b");

  // Eau et essence, sous les cadrans
  makeText(0, 57, 8, fontIcons, GLOW, LV_TEXT_ALIGN_LEFT, "e");
  waterFirst = addBar(11);
  fuelIcon = makeText(81, 57, 8, fontIcons, GLOW, LV_TEXT_ALIGN_LEFT, "f");
  fuelFirst = addBar(92);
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

  showBar(waterFirst, (d.waterTemp - WATER_MIN) / (WATER_MAX - WATER_MIN), d.waterTemp >= WATER_HOT ? RED : GLOW);
  // Au moins une barre tant qu'il reste de l'essence ; l'icone garde l'alerte reservoir vide
  uint32_t fuelColor = d.fuel < FUEL_LOW ? AMBER : GLOW;
  showBar(fuelFirst, d.fuel > 0 ? LV_MAX(d.fuel, 1.0f / BAR_SEGMENTS) : 0, fuelColor);
  setTextColor(fuelIcon, fuelColor);

  setTextColor(signalLeft, d.lights & OutGauge::LIGHT_SIGNAL_L ? GREEN : OFF);
  setTextColor(signalRight, d.lights & OutGauge::LIGHT_SIGNAL_R ? GREEN : OFF);
  setTextColor(handbrake, d.lights & OutGauge::LIGHT_HANDBRAKE ? RED : OFF);
  setTextColor(fullBeam, d.lights & OutGauge::LIGHT_FULLBEAM ? BLUE : OFF);
  setTextColor(lampAbs, d.lights & OutGauge::LIGHT_ABS ? AMBER : OFF);
  setTextColor(lampTc, d.lights & OutGauge::LIGHT_TC ? AMBER : OFF);
  setTextColor(lampBattery, d.lights & OutGauge::LIGHT_BATTERY ? RED : OFF);
  setTextColor(lampOil, d.lights & OutGauge::LIGHT_OIL ? RED : OFF);
}

}  // namespace Pagani

const Layout PAGANI = {"pagani-huayra", {"Pagani Huayra", "Pagani Huayra"}, Pagani::build, Pagani::render, Pagani::reset};

}  // namespace Dashboard
