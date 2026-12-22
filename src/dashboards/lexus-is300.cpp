#include <stdio.h>
#include <string.h>
#include "ui.h"

// Tableau "IS 300" inspire du combine "chronographe" de la Lexus IS 300 : une planche argent, des cadrans
// anthracite, aiguilles rouges (blanches dans les petits cadrans).
//   centre : le grand compteur, devant les autres et coupe en bas comme sur la voiture. Son coeur est un
//            disque argent avec trois petits cadrans : turbo en haut, huile a droite, eau en bas. Le jeu ne
//            transmet ni la consommation ni la tension : le turbo et l'huile les remplacent
//   gauche : compte-tours, de 6 heures (0) a 1 heure en passant par la gauche
//   droite : essence, plein en haut et vide a droite ; dessous, le LCD vert avec le rapport engage et la
//            distance parcourue depuis le debut de la partie
// Voyants dans les coins du haut, sur les caches noirs de la planche.
namespace Dashboard {
namespace Is300 {
using namespace Ui;

static const uint32_t BLACK = 0x000000;
static const uint32_t NEEDLE = 0xFF1000;
static const uint32_t LCD_TEXT = 0xB0E030;

// Couleurs de jour et de nuit : la nuit, chiffres blanc froid (eclairage electroluminescent), et tout l'argent
// s'assombrit
static uint32_t marks() { return dayNight(WHITE, 0xA0D8FF); }  // graduations et chiffres
static uint32_t faint() { return dayNight(GREY, 0x406080); }  // unites et icones
static uint32_t panelColor() { return dayNight(0x383838, 0x080808); }
static uint32_t silver() { return dayNight(0x909090, 0x182028); }  // coeur du compteur
static uint32_t face() { return dayNight(0x080808, 0x000000); }
static uint32_t speedFace() { return dayNight(0x282828, 0x080808); }  // anneau du compteur, plus clair que les autres cadrans
static uint32_t ring() { return dayNight(0x606060, 0x202830); }
static uint32_t smallNeedle() { return dayNight(0xFFFFFF, 0xE0F0FF); }  // petits cadrans
static uint32_t logo() { return dayNight(0x000000, 0x6890B0); }  // LEXUS, sur le coeur
static uint32_t lcdBg() { return dayNight(0x182004, 0x283808); }

// Geometrie (pixels) ; angles en degres, 0 = 3 heures, sens horaire
static const int SPEED_CX = 64, SPEED_CY = 35, SPEED_SIZE = 71;  // depasse de 7 pixels en bas
static const int SPEED_START = 135, SPEED_SWEEP = 270;
static const int CORE_SIZE = 43;                 // disque argent
static const int SMALL_SIZE = 17, SMALL_OFFSET = 12;  // petits cadrans, et leur ecart au centre
static const int SMALL_START = 215, SMALL_SWEEP = 110;  // arc en haut, de gauche a droite
static const int SIDE_SIZE = 49, SIDE_CY = 36;
static const int TACH_CX = 24, FUEL_CX = 103;
static const int TACH_START = 90, TACH_SWEEP = 205;
static const int FUEL_FULL = 265, FUEL_SWEEP = 95;  // l'aiguille descend vers la droite en se vidant
static const int LCD_X = 100, LCD_Y = 42, LCD_W = 28, LCD_H = 22;

static int speedMax;    // km/h ou mph, selon les unites : fin de l'echelle du compteur
static float boostMax;  // bar ou psi
static const float WATER_MIN = 50, WATER_MAX = 130;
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
static Needle speedNeedle, rpmNeedle, fuelNeedle, boostNeedle, oilNeedle, waterNeedle;
static lv_obj_t *gearText, *tripText, *oilIcon, *waterIcon, *fuelIcon;
static lv_obj_t *signalLeft, *signalRight, *handbrake, *fullBeam, *lampAbs, *lampTc, *lampBattery, *lampOil;

static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

static lv_obj_t* makeCenteredDisc(int cx, int cy, int size, uint32_t fill, int border, uint32_t borderColor) {
  return makeDisc(cx - size / 2, cy - size / 2, size, fill, border, borderColor);
}

static void configure() {
  // Au-dela de 8 000 tr/min, un chiffre sur deux : ils se toucheraient. Au-dela de 10 000, configureTach()
  // passe deja a une grande graduation tous les 2 000
  int labelEvery = maxRpm > 8000 && maxRpm <= 10000 ? 2 : 1;
  tachTop = configureTach(tach, redZone, maxRpm, tachLabels, true, labelEvery);
}

static void makeTach() {
  makeCenteredDisc(TACH_CX, SIDE_CY, SIDE_SIZE, face(), 1, ring());
  const int size = SIDE_SIZE - 2;
  tach = makeScale(TACH_CX - size / 2, SIDE_CY - size / 2, size, TACH_START, TACH_SWEEP, 17, 2, 3, 2, marks());
  lv_obj_set_style_pad_radial(tach, -11, LV_PART_INDICATOR);
  lv_scale_set_label_show(tach, true);
  redZone = addSection(tach, RED, 2, true);  // bande rouge, comme sur la voiture
  configure();
  makeNeedle(rpmNeedle, TACH_CX, SIDE_CY, 19, 1, NEEDLE);
  makeCenteredDisc(TACH_CX, SIDE_CY, 5, BLACK, 1, ring());
}

static void makeFuel() {
  makeCenteredDisc(FUEL_CX, SIDE_CY, SIDE_SIZE, face(), 1, ring());
  const int size = SIDE_SIZE - 2;
  // Echelle tracee du plein au vide (sens horaire) : la reserve est a la fin
  lv_obj_t* fuel = makeScale(FUEL_CX - size / 2, SIDE_CY - size / 2, size, FUEL_FULL, FUEL_SWEEP, 9, 4, 4, 2, marks());
  lv_scale_set_range(fuel, 0, 100);
  lv_scale_set_section_range(fuel, addSection(fuel, RED, 0, true), 100 - (int)(FUEL_LOW * 100), 100);
  makeText(FUEL_CX - 2, SIDE_CY - 17, 4, fontTiny, marks(), LV_TEXT_ALIGN_LEFT, "F");
  makeText(FUEL_CX + 16, SIDE_CY - 2, 4, fontTiny, RED, LV_TEXT_ALIGN_LEFT, "E");
  fuelIcon = makeText(FUEL_CX + 5, SIDE_CY - 10, 8, fontIcons, faint(), LV_TEXT_ALIGN_LEFT, "f");

  // LCD, dans le bas du cadran : cree avant l'aiguille
  makeBox(LCD_X, LCD_Y, LCD_W, LCD_H, lcdBg());
  gearText = makeText(LCD_X, LCD_Y + 1, LCD_W, fontGearSmall, LCD_TEXT, LV_TEXT_ALIGN_CENTER, "N");
  tripText = makeText(LCD_X + 1, LCD_Y + 16, 18, fontTiny, LCD_TEXT, LV_TEXT_ALIGN_RIGHT, "0.0");
  makeText(LCD_X + 20, LCD_Y + 16, 8, fontTiny, LCD_TEXT, LV_TEXT_ALIGN_LEFT, Units::distanceUnit());

  makeNeedle(fuelNeedle, FUEL_CX, SIDE_CY, 19, 1, NEEDLE);
  makeCenteredDisc(FUEL_CX, SIDE_CY, 5, BLACK, 1, ring());
}

// Petit cadran du coeur argent : arc en haut, aiguille depuis le centre
static lv_obj_t* makeSmallDial(int cx, int cy) {
  makeCenteredDisc(cx, cy, SMALL_SIZE, face(), 0, 0);
  return makeScale(cx - SMALL_SIZE / 2, cy - SMALL_SIZE / 2, SMALL_SIZE, SMALL_START, SMALL_SWEEP, 5, 2, 2, 1, marks());
}

static void makeCore() {
  const int cx = SPEED_CX, cy = SPEED_CY, right = cx + SMALL_OFFSET, top = cy - SMALL_OFFSET, bottom = cy + SMALL_OFFSET;
  makeCenteredDisc(cx, cy, CORE_SIZE, silver(), 0, 0);
  makeText(cx - 20, cy - 2, 20, fontTiny, logo(), LV_TEXT_ALIGN_LEFT, "LEXUS");

  boostMax = Units::imperial() ? 18 : 1.2f;
  makeSmallDial(cx, top);
  makeText(cx - 5, top + 2, 12, fontTiny, faint(), LV_TEXT_ALIGN_LEFT, Units::pressureUnit());
  makeNeedle(boostNeedle, cx, top, 6, 1, smallNeedle());

  lv_obj_t* oil = makeSmallDial(right, cy);
  lv_scale_set_range(oil, (int)OIL_MIN, (int)OIL_MAX);
  lv_scale_set_section_range(oil, addSection(oil, RED, 0, true), (int)OIL_HOT, (int)OIL_MAX);
  oilIcon = makeText(right - 3, cy + 1, 8, fontIcons, faint(), LV_TEXT_ALIGN_LEFT, "h");
  makeNeedle(oilNeedle, right, cy, 6, 1, smallNeedle());

  lv_obj_t* water = makeSmallDial(cx, bottom);
  lv_scale_set_range(water, (int)WATER_MIN, (int)WATER_MAX);
  lv_scale_set_section_range(water, addSection(water, RED, 0, true), (int)WATER_HOT, (int)WATER_MAX);
  waterIcon = makeText(cx - 2, bottom + 1, 8, fontIcons, faint(), LV_TEXT_ALIGN_LEFT, "e");
  makeNeedle(waterNeedle, cx, bottom, 6, 1, smallNeedle());
}

static void makeSpeedometer() {
  // 0 a 260 km/h, un chiffre tous les 40 ; 0 a 160 mph, tous les 20 : les deux echelles de la voiture
  static const char* LABELS[] = {"0", "40", "80", "120", "160", "200", "240", nullptr};
  static const char* LABELS_MPH[] = {"0", "20", "40", "60", "80", "100", "120", "140", "160", nullptr};
  bool mph = Units::imperial();
  speedMax = mph ? 160 : 260;
  makeCenteredDisc(SPEED_CX, SPEED_CY, SPEED_SIZE, speedFace(), 1, ring());
  const int size = SPEED_SIZE - 2;
  // Une graduation tous les 10 km/h ou 10 mph
  lv_obj_t* s = makeScale(SPEED_CX - size / 2, SPEED_CY - size / 2, size, SPEED_START, SPEED_SWEEP, speedMax / 10 + 1,
                          mph ? 2 : 4, 3, 2, marks());
  lv_obj_set_style_pad_radial(s, -13, LV_PART_INDICATOR);
  lv_scale_set_label_show(s, true);
  lv_scale_set_range(s, 0, speedMax);
  lv_scale_set_text_src(s, mph ? LABELS_MPH : LABELS);
  makeText(SPEED_CX - 8, 58, 16, fontTiny, faint(), LV_TEXT_ALIGN_CENTER, Units::speedUnit());

  makeCore();
  makeNeedle(speedNeedle, SPEED_CX, SPEED_CY, 31, 2, NEEDLE);
  makeCenteredDisc(SPEED_CX, SPEED_CY, 3, BLACK, 0, 0);
}

static void makeLamps() {
  signalLeft = makeText(1, 1, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "a");
  handbrake = makeText(10, 1, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "c");
  lampAbs = makeText(19, 2, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "ABS");
  lampBattery = makeText(32, 1, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "g");
  lampOil = makeText(89, 1, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "h");
  lampTc = makeText(100, 2, 8, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "TC");
  fullBeam = makeText(110, 1, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "d");
  signalRight = makeText(120, 1, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "b");
}

static void build() {
  makeBox(0, 0, 128, 64, panelColor());
  makeBox(0, 0, 50, 9, BLACK);  // caches noirs des voyants, dont la fin passe sous le compteur
  makeBox(78, 0, 50, 9, BLACK);
  makeTach();
  makeFuel();
  // Le compteur en dernier : son disque masque une partie des cadrans de gauche et de droite
  makeSpeedometer();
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
  float speed = Units::speed(d.speedKmh);
  float boost = d.hasTurbo ? Units::pressure(d.turboBar) : 0;  // sans turbo, l'aiguille reste a 0
  pointNeedle(speedNeedle, SPEED_START + (int)(SPEED_SWEEP * clamp01(speed / speedMax)));
  pointNeedle(rpmNeedle, TACH_START + (int)(TACH_SWEEP * clamp01(d.rpm / tachTop)));
  pointNeedle(fuelNeedle, FUEL_FULL + (int)(FUEL_SWEEP * (1 - clamp01(d.fuel))));
  pointNeedle(boostNeedle, SMALL_START + (int)(SMALL_SWEEP * clamp01(boost / boostMax)));
  pointNeedle(oilNeedle, SMALL_START + (int)(SMALL_SWEEP * clamp01((d.oilTemp - OIL_MIN) / (OIL_MAX - OIL_MIN))));
  pointNeedle(waterNeedle, SMALL_START + (int)(SMALL_SWEEP * clamp01((d.waterTemp - WATER_MIN) / (WATER_MAX - WATER_MIN))));

  // Rapport (rouge en marche arriere) ; clignote en rouge quand le jeu demande de passer le rapport superieur
  Ui::gearText(d.gear, text, sizeof(text));
  setText(gearText, text);
  bool shift = (d.lights & OutGauge::LIGHT_SHIFT) && (nowMs / 100) % 2;
  setTextColor(gearText, shift || d.gear < 0 ? RED : LCD_TEXT);

  if (lastMs != 0 && nowMs - lastMs < 1000) tripKm += d.speedKmh * (nowMs - lastMs) / 3600000.0f;
  lastMs = nowMs;
  int tenths = (int)(Units::distance(tripKm) * 10) % 10000;
  snprintf(text, sizeof(text), "%d.%d", tenths / 10, tenths % 10);
  setText(tripText, text);

  bool oilHot = d.oilTemp >= OIL_HOT;
  setTextColor(oilIcon, oilHot ? RED : faint());
  setTextColor(waterIcon, d.waterTemp >= WATER_HOT ? RED : faint());
  setTextColor(fuelIcon, d.fuel < FUEL_LOW ? AMBER : faint());

  setTextColor(signalLeft, d.lights & OutGauge::LIGHT_SIGNAL_L ? GREEN : OFF);
  setTextColor(signalRight, d.lights & OutGauge::LIGHT_SIGNAL_R ? GREEN : OFF);
  setTextColor(handbrake, d.lights & OutGauge::LIGHT_HANDBRAKE ? RED : OFF);
  setTextColor(fullBeam, d.lights & OutGauge::LIGHT_FULLBEAM ? BLUE : OFF);
  setTextColor(lampAbs, d.lights & OutGauge::LIGHT_ABS ? AMBER : OFF);
  setTextColor(lampTc, d.lights & OutGauge::LIGHT_TC ? AMBER : OFF);
  setTextColor(lampBattery, d.lights & OutGauge::LIGHT_BATTERY ? RED : OFF);
  setTextColor(lampOil, (d.lights & OutGauge::LIGHT_OIL) || oilHot ? RED : OFF);
}

}  // namespace Is300

const Layout IS300 = {"lexus-is300", {"Lexus IS 300", "Lexus IS 300"}, Is300::build, Is300::render, Is300::reset, true};

}  // namespace Dashboard
