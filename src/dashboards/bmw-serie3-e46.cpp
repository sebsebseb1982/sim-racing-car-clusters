#include <stdio.h>
#include <string.h>
#include "ui.h"

// Tableau "BMW" inspire du combine des E46, avec la zone rouge variable et la temperature d'huile de la M3 :
// sur une planche grise, deux grands cadrans noirs cercles de chrome et coupes a plat en bas (vitesse, regime),
// deux petits plus bas dans les coins (essence a gauche, eau a droite), aiguilles orange.
// Dans le compte-tours : la zone rouge et, devant elle, les segments jaunes de la zone rouge variable,
// allumes moteur froid et qui s'eteignent a mesure que l'huile chauffe ; en bas, la temperature d'huile.
// Sous les grands cadrans, le LCD rouge (rapport et vitesse) entre deux fenetres de voyants, comme sur la voiture.
namespace Dashboard {
namespace Bmw {
using namespace Ui;

static const uint32_t FACE = 0x000000;
static const uint32_t WINDOW = 0x000000;    // fenetres des voyants
static const uint32_t LAMP_OFF = 0x000000;  // voyants eteints poses sur la planche, comme les fleches de la voiture
static const uint32_t WARM = 0xC0FF00;  // segments de la zone rouge variable
static const uint32_t LCD_BG = 0x140000;
static const uint32_t LCD_TEXT = 0xFF2800;

// Couleurs de jour et de nuit : la nuit, l'eclairage orange de BMW traverse graduations et chiffres
static uint32_t marks() { return dayNight(WHITE, 0xFF6000); }  // graduations et chiffres
static uint32_t faint() { return dayNight(GREY, 0x803000); }  // unites et icones
static uint32_t panelColor() { return dayNight(0x282828, 0x080604); }  // planche grise
static uint32_t chrome() { return dayNight(0xA0A0A0, 0x302018); }
static uint32_t needleColor() { return dayNight(0xFF3000, 0xFF2000); }
static uint32_t hub() { return dayNight(0x303030, 0x181008); }

// Geometrie (pixels) ; angles en degres, 0 = 3 heures, sens horaire
static const int BIG_SIZE = 54, BIG_Y = 0;
static const int SPEEDO_X = 10, TACH_X = 64;          // centres (37, 27) et (91, 27)
static const int SPEEDO_START = 135, SPEEDO_SWEEP = 270;
static const int TACH_START = 150, TACH_SWEEP = 240;  // 0 a 7 (x1000), un peu plus haut que l'echelle des vitesses
static const int TACH_MIN_TOP = 7;
static const int CUT_Y = 50;  // bas des grands cadrans, coupes a plat
static const int SMALL_SIZE = 20, SMALL_Y = 43;
static const int FUEL_X = 0, WATER_X = 108;           // centres (10, 53) et (118, 53)
static const int SMALL_START = 200, SMALL_SWEEP = 140;  // arc en haut, de gauche a droite
static const int OIL_SIZE = 19, OIL_X = 82, OIL_Y = 37;  // dans le bas du compte-tours, centre (91, 46)

static int speedMax;  // km/h ou mph, selon les unites : fin de l'echelle du compteur
static const float WATER_MIN = 50, WATER_MAX = 130;
static const float OIL_MIN = 50, OIL_MAX = 150;
static const float WATER_HOT = 110;
static const float OIL_HOT = 130;
static const float FUEL_LOW = 0.1f;

// Zone rouge variable : sur WARM_SPAN du regime maximal huile froide, plus rien a partir de OIL_WARM
static const float OIL_COLD = 50, OIL_WARM = 110;
static const float WARM_SPAN = 0.4f;
static const int WARM_STEP = 250;  // tr/min : evite de redessiner le cadran a chaque degre

static float maxRpm = DEFAULT_MAX_RPM;
static int tachTop;
static int redStart;
static int warmStart;
static TachLabels tachLabels;
static lv_obj_t* tach;
static lv_scale_section_t *redZone, *warmZone;
static Needle rpmNeedle, speedNeedle, oilNeedle, fuelNeedle, waterNeedle;
static lv_obj_t *gearText, *speedText, *fuelIcon, *waterIcon;
static lv_obj_t *signalLeft, *signalRight, *handbrake, *fullBeam, *lampAbs, *lampTc, *lampBattery, *lampOil;

static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

static void makeHub(int cx, int cy, int size) { makeDisc(cx - size / 2, cy - size / 2, size, hub(), 0, 0); }

// Bas plat d'un grand cadran : la planche recouvre le bas du disque, sous une corde de chrome
static void cutDial(int x) {
  lv_obj_t* cover = makeBox(x, CUT_Y, BIG_SIZE, BIG_SIZE - CUT_Y, panelColor());
  lv_obj_set_style_radius(cover, 0, 0);
  lv_obj_t* chord = makeBox(x + 13, CUT_Y, 28, 1, chrome());
  lv_obj_set_style_radius(chord, 0, 0);
}

static lv_scale_section_t* addZone(lv_obj_t* scale, uint32_t color) { return addSection(scale, color, 2, false); }

static void makeSpeedometer() {
  static const char* LABELS[] = {"0", "50", "100", "150", "200", "250", "300", nullptr};
  static const char* LABELS_MPH[] = {"0", "40", "80", "120", "160", "200", nullptr};
  const int cx = SPEEDO_X + BIG_SIZE / 2, cy = BIG_Y + BIG_SIZE / 2;
  bool mph = Units::imperial();
  speedMax = mph ? 200 : 300;
  makeDisc(SPEEDO_X, BIG_Y, BIG_SIZE, FACE, 1, chrome());
  // Une graduation tous les 10 km/h ou 10 mph
  lv_obj_t* s = makeScale(SPEEDO_X, BIG_Y, BIG_SIZE, SPEEDO_START, SPEEDO_SWEEP, mph ? 21 : 31, mph ? 4 : 5, 4, 2, marks());
  lv_scale_set_range(s, 0, speedMax);
  lv_scale_set_text_src(s, mph ? LABELS_MPH : LABELS);
  lv_scale_set_label_show(s, true);
  lv_obj_set_style_pad_radial(s, -9, LV_PART_INDICATOR);
  makeText(cx - 8, 43, 16, fontTiny, faint(), LV_TEXT_ALIGN_CENTER, Units::speedUnit());
  cutDial(SPEEDO_X);
  makeNeedle(speedNeedle, cx, cy, 22, 2, needleColor());
  makeHub(cx, cy, 9);
}

static void rescale() {
  tachTop = configureTach(tach, redZone, maxRpm, tachLabels, true, 1, TACH_MIN_TOP);
  redStart = (int)(maxRpm * RED_ZONE);
  warmStart = -1;  // place au prochain render()
}

static void makeTach() {
  const int cx = TACH_X + BIG_SIZE / 2, cy = BIG_Y + BIG_SIZE / 2;
  makeDisc(TACH_X, BIG_Y, BIG_SIZE, FACE, 1, chrome());
  tach = makeScale(TACH_X, BIG_Y, BIG_SIZE, TACH_START, TACH_SWEEP, 15, 2, 4, 2, marks());
  lv_scale_set_label_show(tach, true);
  lv_obj_set_style_pad_radial(tach, -9, LV_PART_INDICATOR);
  redZone = addSection(tach, RED, 3, true);
  warmZone = addSection(tach, WARM, 3, false);
  rescale();
  cutDial(TACH_X);
  makeText(cx - 9, 16, 20, fontTiny, faint(), LV_TEXT_ALIGN_CENTER, "x1000");

  // Temperature d'huile : petit arc gris et son aiguille
  lv_obj_t* oil = makeScale(OIL_X, OIL_Y, OIL_SIZE, SMALL_START, SMALL_SWEEP, 5, 2, 3, 2, marks());
  lv_obj_set_style_arc_width(oil, 1, LV_PART_MAIN);
  lv_obj_set_style_arc_color(oil, lv_color_hex(faint()), LV_PART_MAIN);
  lv_scale_set_range(oil, (int)OIL_MIN, (int)OIL_MAX);
  lv_scale_set_section_range(oil, addZone(oil, RED), (int)OIL_HOT, (int)OIL_MAX);
  makeNeedle(oilNeedle, OIL_X + OIL_SIZE / 2, OIL_Y + OIL_SIZE / 2, 7, 1, needleColor());
  makeHub(OIL_X + OIL_SIZE / 2, OIL_Y + OIL_SIZE / 2, 3);

  makeNeedle(rpmNeedle, cx, cy, 22, 2, needleColor());
  makeHub(cx, cy, 9);
}

// Petit cadran : arc en haut, aiguille depuis le centre
static lv_obj_t* makeSmallDial(int x, Needle& needle) {
  makeDisc(x, SMALL_Y, SMALL_SIZE, FACE, 1, chrome());
  lv_obj_t* s = makeScale(x, SMALL_Y, SMALL_SIZE, SMALL_START, SMALL_SWEEP, 3, 1, 3, 3, marks());
  makeNeedle(needle, x + SMALL_SIZE / 2, SMALL_Y + SMALL_SIZE / 2, 8, 1, needleColor());
  return s;
}

static void makeFuel() {
  lv_obj_t* s = makeSmallDial(FUEL_X, fuelNeedle);
  // Apres le cadran, dont le disque la cacherait
  fuelIcon = makeText(FUEL_X + 6, SMALL_Y + 12, 8, fontIcons, faint(), LV_TEXT_ALIGN_LEFT, "f");
  lv_scale_set_section_range(s, addSection(s, RED, 2, true), 0, (int)(FUEL_LOW * 100));
  makeHub(FUEL_X + SMALL_SIZE / 2, SMALL_Y + SMALL_SIZE / 2, 3);
}

static void makeWater() {
  lv_obj_t* s = makeSmallDial(WATER_X, waterNeedle);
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
  makeTach();
  makeFuel();
  makeWater();

  // Sous les grands cadrans : batterie, LCD, huile
  makeBox(21, 53, 11, 10, WINDOW);
  makeBox(96, 53, 11, 10, WINDOW);
  lampBattery = makeText(23, 55, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "g");
  lampOil = makeText(98, 55, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "h");
  makeBox(34, 53, 60, 10, LCD_BG);
  gearText = makeText(36, 54, 8, lv_font_unscii_8, LCD_TEXT, LV_TEXT_ALIGN_LEFT, "N");
  speedText = makeText(44, 54, 32, lv_font_unscii_8, LCD_TEXT, LV_TEXT_ALIGN_RIGHT, "0");
  makeText(78, 56, 16, fontTiny, LCD_TEXT, LV_TEXT_ALIGN_LEFT, Units::speedUnit());

  // Clignotants au-dessus des petits cadrans, feux de route et frein a main dans la fenetre du haut, entre les
  // grands cadrans ; ABS et TC dans les coins
  signalLeft = makeText(1, 34, 8, fontIcons, LAMP_OFF, LV_TEXT_ALIGN_LEFT, "a");
  lampAbs = makeText(1, 1, 12, fontTiny, LAMP_OFF, LV_TEXT_ALIGN_LEFT, "ABS");
  lampTc = makeText(119, 1, 8, fontTiny, LAMP_OFF, LV_TEXT_ALIGN_LEFT, "TC");
  makeBox(54, 0, 20, 7, WINDOW);
  handbrake = makeText(65, 0, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "c");
  fullBeam = makeText(55, 0, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "d");
  signalRight = makeText(119, 34, 8, fontIcons, LAMP_OFF, LV_TEXT_ALIGN_LEFT, "b");
}

static void reset() {
  maxRpm = DEFAULT_MAX_RPM;
  rescale();
}

static void render(const OutGauge::Data& d, uint32_t nowMs) {
  char text[12];

  if (d.rpm > maxRpm) {
    maxRpm = d.rpm;
    rescale();
  }
  float cold = 1 - clamp01((d.oilTemp - OIL_COLD) / (OIL_WARM - OIL_COLD));
  int start = redStart - (int)(cold * WARM_SPAN * maxRpm / WARM_STEP) * WARM_STEP;
  if (start != warmStart) {
    warmStart = start;
    lv_scale_set_section_range(tach, warmZone, warmStart, redStart);  // vide une fois chaud
  }

  pointNeedle(rpmNeedle, TACH_START + (int)(TACH_SWEEP * clamp01(d.rpm / tachTop)));
  float speed = Units::speed(d.speedKmh);
  pointNeedle(speedNeedle, SPEEDO_START + (int)(SPEEDO_SWEEP * clamp01(speed / speedMax)));
  pointNeedle(oilNeedle, SMALL_START + (int)(SMALL_SWEEP * clamp01((d.oilTemp - OIL_MIN) / (OIL_MAX - OIL_MIN))));
  pointNeedle(fuelNeedle, SMALL_START + (int)(SMALL_SWEEP * clamp01(d.fuel)));
  pointNeedle(waterNeedle, SMALL_START + (int)(SMALL_SWEEP * clamp01((d.waterTemp - WATER_MIN) / (WATER_MAX - WATER_MIN))));

  // Rapport ; clignote quand le jeu demande de passer le rapport superieur
  Ui::gearText(d.gear, text, sizeof(text));
  if (strlen(text) > 1) strcpy(text, "+");  // camions : pas la place pour deux chiffres
  setText(gearText, text);
  bool shift = (d.lights & OutGauge::LIGHT_SHIFT) && (nowMs / 100) % 2;
  setTextColor(gearText, shift ? LCD_BG : LCD_TEXT);

  snprintf(text, sizeof(text), "%d", (int)(speed + 0.5f));
  setText(speedText, text);

  setTextColor(fuelIcon, d.fuel < FUEL_LOW ? AMBER : faint());
  setTextColor(waterIcon, d.waterTemp >= WATER_HOT ? RED : faint());

  setTextColor(signalLeft, d.lights & OutGauge::LIGHT_SIGNAL_L ? GREEN : LAMP_OFF);
  setTextColor(signalRight, d.lights & OutGauge::LIGHT_SIGNAL_R ? GREEN : LAMP_OFF);
  setTextColor(handbrake, d.lights & OutGauge::LIGHT_HANDBRAKE ? RED : OFF);
  setTextColor(fullBeam, d.lights & OutGauge::LIGHT_FULLBEAM ? BLUE : OFF);
  setTextColor(lampAbs, d.lights & OutGauge::LIGHT_ABS ? AMBER : LAMP_OFF);
  setTextColor(lampTc, d.lights & OutGauge::LIGHT_TC ? AMBER : LAMP_OFF);
  setTextColor(lampBattery, d.lights & OutGauge::LIGHT_BATTERY ? RED : OFF);
  setTextColor(lampOil, (d.lights & OutGauge::LIGHT_OIL) || d.oilTemp >= OIL_HOT ? RED : OFF);
}

}  // namespace Bmw

const Layout BMW = {"bmw-serie3-e46", {"BMW E46", "BMW E46"}, Bmw::build, Bmw::render, Bmw::reset, true};

}  // namespace Dashboard
