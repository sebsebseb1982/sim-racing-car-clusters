#include <stdio.h>
#include <string.h>
#include <time.h>
#include "ui.h"

// Tableau "BMW E36" inspire du combine des E36 de base (316i, 318i) : une horloge a aiguilles a la place du
// compte-tours. Sur une planche grise, deux grands cadrans noirs (vitesse a gauche, horloge a droite), deux petits plus bas dans
// les coins (essence a gauche, eau a droite), graduations, chiffres et aiguilles blancs.
// Dans le bas du compteur, le LCD du totaliseur : distance parcourue depuis le debut de la partie.
// Entre les deux cadrans, le petit carre de l'indicateur de boite auto : rapport engage.
// En bas, la bande des voyants en trois fenetres ; les clignotants de part et d'autre des cadrans.
namespace Dashboard {
namespace E36 {
using namespace Ui;

static const uint32_t FACE = 0x000000;
static const uint32_t HUB = 0x000000;
static const uint32_t STRIP = 0x000000;  // fenetres des voyants
static const uint32_t LCD_BG = 0x140800;
static const uint32_t LCD_TEXT = 0xFF6000;

// Couleurs de jour et de nuit : la nuit, l'eclairage orange de BMW traverse graduations et chiffres
static uint32_t marks() { return dayNight(WHITE, 0xFF6000); }  // graduations et chiffres
static uint32_t faint() { return dayNight(GREY, 0x803000); }  // unites et icones
static uint32_t panelColor() { return dayNight(0x202020, 0x080604); }  // planche grise
static uint32_t ring() { return dayNight(0x606060, 0x281810); }
static uint32_t needleColor() { return dayNight(0xFFFFFF, 0xFFA040); }
static uint32_t hubRing() { return dayNight(0x505050, 0x281810); }

// Geometrie (pixels) ; angles en degres, 0 = 3 heures, sens horaire
static const int BIG_SIZE = 54, BIG_Y = 0;
static const int SPEEDO_X = 10, CLOCK_X = 64;  // centres (37, 27) et (91, 27)
static const int SPEEDO_START = 135, SPEEDO_SWEEP = 250;  // 120 presque en haut, 220 a 4 heures
static const int CLOCK_START = 270;  // 12 heures en haut
static const int SMALL_SIZE = 20, SMALL_Y = 43;
static const int FUEL_X = 0, WATER_X = 108;           // centres (10, 53) et (118, 53)
static const int SMALL_START = 200, SMALL_SWEEP = 140;  // arc en haut, de gauche a droite
static const int STRIP_Y = 55, STRIP_H = 9;            // bande des voyants, sous les grands cadrans

static int speedMax;  // km/h ou mph, selon les unites : fin de l'echelle du compteur
static const float WATER_MIN = 50, WATER_MAX = 130;
static const float WATER_HOT = 110;
static const float OIL_HOT = 130;
static const float FUEL_LOW = 0.1f;

static float tripKm = 0;
static uint32_t lastMs = 0;
static Needle speedNeedle, hourHand, minuteHand, fuelNeedle, waterNeedle;
static lv_obj_t *gearText, *odoText, *fuelIcon, *waterIcon;
static lv_obj_t *signalLeft, *signalRight, *fullBeam, *handbrake, *lampAbs, *lampTc, *lampBattery, *lampOil;

static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

static void makeHub(int cx, int cy, int size) { makeDisc(cx - size / 2, cy - size / 2, size, HUB, 1, hubRing()); }

static void makeSpeedometer() {
  // Une grande graduation tous les 20 km/h ou 20 mph, un chiffre sur deux : 20, 60, 100... comme sur la
  // voiture le premier chiffre est 20 et non 0 ; les autres ne tiendraient pas
  static const char* LABELS[] = {"", "20", "", "60", "", "100", "", "140", "", "180", "", "220", nullptr};
  static const char* LABELS_MPH[] = {"", "20", "", "60", "", "100", "", "140", nullptr};
  const int cx = SPEEDO_X + BIG_SIZE / 2, cy = BIG_Y + BIG_SIZE / 2;
  bool mph = Units::imperial();
  speedMax = mph ? 140 : 220;
  makeDisc(SPEEDO_X, BIG_Y, BIG_SIZE, FACE, 1, ring());
  lv_obj_t* s =
      makeScale(SPEEDO_X, BIG_Y, BIG_SIZE, SPEEDO_START, SPEEDO_SWEEP, speedMax / 10 + 1, 2, 4, 2, marks());
  lv_scale_set_range(s, 0, speedMax);
  lv_scale_set_text_src(s, mph ? LABELS_MPH : LABELS);
  lv_scale_set_label_show(s, true);
  lv_obj_set_style_pad_radial(s, -9, LV_PART_INDICATOR);
  makeText(cx - 8, cy - 11, 16, fontTiny, faint(), LV_TEXT_ALIGN_CENTER, Units::speedUnit());

  // Totaliseur dans le bas du cadran
  makeBox(cx - 12, 43, 24, 8, LCD_BG);
  odoText = makeText(cx - 12, 44, 23, fontTiny, LCD_TEXT, LV_TEXT_ALIGN_RIGHT, "0.0");

  makeNeedle(speedNeedle, cx, cy, 22, 2, needleColor());
  makeHub(cx, cy, 9);
}

static void makeClock() {
  static const char* LABELS[] = {"12", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", nullptr};
  const int cx = CLOCK_X + BIG_SIZE / 2, cy = BIG_Y + BIG_SIZE / 2;
  makeDisc(CLOCK_X, BIG_Y, BIG_SIZE, FACE, 1, ring());
  // Douze graduations sur 330 degres : la treizieme retomberait sur 12 heures
  lv_obj_t* s = makeScale(CLOCK_X, BIG_Y, BIG_SIZE, CLOCK_START, 330, 12, 1, 4, 4, marks());
  lv_scale_set_range(s, 0, 11);
  lv_scale_set_text_src(s, LABELS);
  lv_scale_set_label_show(s, true);
  lv_obj_set_style_pad_radial(s, -9, LV_PART_INDICATOR);
  makeNeedle(hourHand, cx, cy, 13, 2, needleColor());
  makeNeedle(minuteHand, cx, cy, 21, 2, needleColor());
  makeHub(cx, cy, 9);
}

// Petit cadran : arc en haut, aiguille depuis le centre
static lv_obj_t* makeSmallDial(int x, int ticks, Needle& needle) {
  makeDisc(x, SMALL_Y, SMALL_SIZE, FACE, 1, ring());
  lv_obj_t* s = makeScale(x, SMALL_Y, SMALL_SIZE, SMALL_START, SMALL_SWEEP, ticks, 1, 3, 3, marks());
  makeNeedle(needle, x + SMALL_SIZE / 2, SMALL_Y + SMALL_SIZE / 2, 8, 1, needleColor());
  return s;
}

static void makeFuel() {
  // Graduations 0, 15, 30, 45 et 60 litres
  lv_obj_t* s = makeSmallDial(FUEL_X, 5, fuelNeedle);
  // Apres le cadran, dont le disque la cacherait
  fuelIcon = makeText(FUEL_X + 6, SMALL_Y + 12, 8, fontIcons, faint(), LV_TEXT_ALIGN_LEFT, "f");
  lv_scale_set_section_range(s, addSection(s, RED, 2, true), 0, (int)(FUEL_LOW * 100));
  makeHub(FUEL_X + SMALL_SIZE / 2, SMALL_Y + SMALL_SIZE / 2, 3);
}

static void makeWater() {
  lv_obj_t* s = makeSmallDial(WATER_X, 3, waterNeedle);
  // Apres le cadran, dont le disque la cacherait
  waterIcon = makeText(WATER_X + 7, SMALL_Y + 12, 8, fontIcons, faint(), LV_TEXT_ALIGN_LEFT, "e");
  lv_scale_set_range(s, (int)WATER_MIN, (int)WATER_MAX);
  // Repere bleu (froid) et rouge (chaud) aux deux bouts, comme sur la voiture
  lv_scale_set_section_range(s, addSection(s, BLUE, 2, false), (int)WATER_MIN, (int)WATER_MIN + 12);
  lv_scale_set_section_range(s, addSection(s, RED, 2, false), (int)WATER_MAX - 12, (int)WATER_MAX);
  makeHub(WATER_X + SMALL_SIZE / 2, SMALL_Y + SMALL_SIZE / 2, 3);
}

static void build() {
  lv_obj_t* panel = makeBox(0, 0, 128, 64, panelColor());
  lv_obj_set_style_radius(panel, 0, 0);
  makeSpeedometer();
  makeClock();
  makeFuel();
  makeWater();

  // Rapport, dans le carre entre les deux cadrans (a cheval sur la jonction des dalles, comme au centre
  // du combine)
  makeBox(59, 44, 10, 10, LCD_BG);
  gearText = makeText(59, 45, 10, lv_font_unscii_8, LCD_TEXT, LV_TEXT_ALIGN_CENTER, "N");

  // Bande des voyants : trois fenetres, entre les deux petits cadrans
  makeBox(21, STRIP_Y, 25, STRIP_H, STRIP);
  makeBox(47, STRIP_Y, 35, STRIP_H, STRIP);
  makeBox(83, STRIP_Y, 25, STRIP_H, STRIP);
  fullBeam = makeText(24, STRIP_Y + 1, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "d");
  handbrake = makeText(35, STRIP_Y + 1, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "c");
  lampAbs = makeText(50, STRIP_Y + 2, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "ABS");
  lampTc = makeText(68, STRIP_Y + 2, 8, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "TC");
  lampBattery = makeText(86, STRIP_Y + 1, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "g");
  lampOil = makeText(97, STRIP_Y + 1, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "h");

  // Clignotants a mi-hauteur, de part et d'autre des grands cadrans
  signalLeft = makeText(0, 20, 8, fontIcons, FACE, LV_TEXT_ALIGN_LEFT, "a");
  signalRight = makeText(120, 20, 8, fontIcons, FACE, LV_TEXT_ALIGN_LEFT, "b");
}

static void reset() {
  tripKm = 0;
  lastMs = 0;
}

static void showHands(bool show) {
  if (lv_obj_has_flag(hourHand.line, LV_OBJ_FLAG_HIDDEN) != show) return;
  if (show) {
    lv_obj_remove_flag(hourHand.line, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(minuteHand.line, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(hourHand.line, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(minuteHand.line, LV_OBJ_FLAG_HIDDEN);
  }
}

static void render(const OutGauge::Data& d, uint32_t nowMs) {
  char text[12];

  float speed = Units::speed(d.speedKmh);
  pointNeedle(speedNeedle, SPEEDO_START + (int)(SPEEDO_SWEEP * clamp01(speed / speedMax)));
  pointNeedle(fuelNeedle, SMALL_START + (int)(SMALL_SWEEP * clamp01(d.fuel)));
  pointNeedle(waterNeedle, SMALL_START + (int)(SMALL_SWEEP * clamp01((d.waterTemp - WATER_MIN) / (WATER_MAX - WATER_MIN))));

  // Horloge ; sans aiguilles tant que l'heure n'a pas ete recue par NTP
  time_t now = time(nullptr);
  if (now < 1600000000) {
    showHands(false);
  } else {
    struct tm local;
    localtime_r(&now, &local);
    showHands(true);
    pointNeedle(hourHand, CLOCK_START + (local.tm_hour % 12) * 30 + local.tm_min / 2);
    pointNeedle(minuteHand, CLOCK_START + local.tm_min * 6);
  }

  if (lastMs != 0 && nowMs - lastMs < 1000) tripKm += d.speedKmh * (nowMs - lastMs) / 3600000.0f;
  lastMs = nowMs;
  int tenths = (int)(Units::distance(tripKm) * 10) % 1000000;
  snprintf(text, sizeof(text), "%d.%d", tenths / 10, tenths % 10);
  setText(odoText, text);

  // Rapport ; rouge en marche arriere, clignote quand le jeu demande de passer le rapport superieur
  Ui::gearText(d.gear, text, sizeof(text));
  if (strlen(text) > 1) strcpy(text, "+");  // camions : pas la place pour deux chiffres
  setText(gearText, text);
  bool shift = (d.lights & OutGauge::LIGHT_SHIFT) && (nowMs / 100) % 2;
  setTextColor(gearText, shift ? LCD_BG : d.gear < 0 ? RED : LCD_TEXT);

  setTextColor(fuelIcon, d.fuel < FUEL_LOW ? AMBER : faint());
  setTextColor(waterIcon, d.waterTemp >= WATER_HOT ? RED : faint());

  setTextColor(signalLeft, d.lights & OutGauge::LIGHT_SIGNAL_L ? GREEN : FACE);
  setTextColor(signalRight, d.lights & OutGauge::LIGHT_SIGNAL_R ? GREEN : FACE);
  setTextColor(fullBeam, d.lights & OutGauge::LIGHT_FULLBEAM ? BLUE : OFF);
  setTextColor(handbrake, d.lights & OutGauge::LIGHT_HANDBRAKE ? RED : OFF);
  setTextColor(lampAbs, d.lights & OutGauge::LIGHT_ABS ? AMBER : OFF);
  setTextColor(lampTc, d.lights & OutGauge::LIGHT_TC ? AMBER : OFF);
  setTextColor(lampBattery, d.lights & OutGauge::LIGHT_BATTERY ? RED : OFF);
  setTextColor(lampOil, (d.lights & OutGauge::LIGHT_OIL) || d.oilTemp >= OIL_HOT ? RED : OFF);
}

}  // namespace E36

const Layout BMW_E36 = {"bmw-serie3-e36", {"BMW E36", "BMW E36"}, E36::build, E36::render, E36::reset, true};

}  // namespace Dashboard
