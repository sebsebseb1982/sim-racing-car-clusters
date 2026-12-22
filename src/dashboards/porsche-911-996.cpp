#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "ui.h"

// Tableaux "911" inspires du combine de la 996 : trois cadrans noirs qui se chevauchent, le grand au
// centre et devant, aiguilles orange, et une fenetre LCD orange en bas de chaque cadran.
//   gauche : petit cadran (vitesse, ou regime si la vitesse est au centre), LCD = vitesse
//   centre : grand cadran (regime, ou vitesse), LCD = rapport engage
//   droite : temperature d'eau (en haut) et essence (a droite), chacune avec son pivot, LCD = heure (NTP)
// Voyants dans les coins du haut, libres au-dessus des petits cadrans.
namespace Dashboard {
namespace Porsche911 {
using namespace Ui;

static const uint32_t NEEDLE = 0xFF3000;
static const uint32_t LCD_BG = 0x200C00;
static const uint32_t LCD_TEXT = 0xFF6A00;
static const uint32_t BLACK = 0x000000;

// Couleurs de jour et de nuit : la nuit, chiffres blanc chaud, et les liserets s'effacent
static uint32_t marks() { return dayNight(WHITE, 0xFFC070); }  // graduations et chiffres
static uint32_t faint() { return dayNight(GREY, 0x705030); }  // unites et icones
static uint32_t ring() { return dayNight(0x404040, 0x181008); }  // liseret des cadrans

// Un cadran rond ; angles en degres, 0 = 3 heures, sens horaire
struct Dial {
  int x, y, size;            // carre occupe
  int start, sweep;          // debut et etendue de l'echelle
  int major, minor;          // longueur des graduations
  int labelPad;              // ecart des chiffres (pad_radial LVGL)
  int needleLength, needleWidth, hub;
  int cx() const { return x + size / 2; }
  int cy() const { return y + size / 2; }
};
// Grand cadran : centre (64, 32) ; sur la voiture, 1 est a 9 heures, 4 en haut et 7 a 3 heures. Petit : centre (22, 32), echelle de 7 h 30 a 1 h 30, la fin passe
// sous le grand cadran comme sur la voiture
static const Dial CENTER = {32, 0, 64, 150, 240, 5, 3, -9, 26, 2, 9};
static const Dial LEFT = {0, 10, 44, 135, 180, 4, 2, -10, 17, 1, 7};

static const int GAUGES_X = 84, GAUGES_Y = 10, GAUGES_SIZE = 44;  // eau et essence, centre (106, 32)
// Pivots des deux aiguilles, decales du centre du cadran comme sur la voiture
static const int WATER_PX = 100, WATER_PY = 28, FUEL_PX = 106, FUEL_PY = 37;
static int speedMax;  // km/h ou mph, selon les unites : fin de l'echelle du compteur
static const int WATER_START = 240, WATER_SWEEP = 70;  // en haut, de gauche a droite
static const float WATER_MIN = 50, WATER_MAX = 130;
static const int FUEL_EMPTY = 45, FUEL_SWEEP = 75;     // a droite : vide en bas, plein en haut

static const float WATER_HOT = 110;
static const float OIL_HOT = 130;
static const float FUEL_LOW = 0.1f;

static const Dial* tachDial;
static const Dial* speedDial;
static float maxRpm = DEFAULT_MAX_RPM;
static int tachTop;  // fin de l'echelle du compte-tours, tr/min
static TachLabels tachLabels;
static int tachLabelEvery;  // 2 sur le petit cadran : 1 a 8 y seraient trop serres
static lv_obj_t* tach;
static lv_scale_section_t* redZone;
static Needle rpmNeedle, speedNeedle, waterNeedle, fuelNeedle;
static lv_obj_t *speedText, *gearText, *clockText, *waterIcon, *fuelIcon;
static lv_obj_t *signalLeft, *signalRight, *handbrake, *fullBeam, *lampAbs, *lampTc, *lampBattery, *lampOil;

static lv_obj_t* makeDialScale(const Dial& d, int ticks, int majorEvery) {
  makeDisc(d.x, d.y, d.size, BLACK, 1, ring());
  lv_obj_t* s = makeScale(d.x, d.y, d.size, d.start, d.sweep, ticks, majorEvery, d.major, d.minor, marks());
  lv_obj_set_style_pad_radial(s, d.labelPad, LV_PART_INDICATOR);
  lv_scale_set_label_show(s, true);
  return s;
}

static lv_obj_t* makeLcdText(int x, int y, int w, const lv_font_t& font, lv_text_align_t align, const char* text) {
  return makeText(x, y, w, font, LCD_TEXT, align, text);
}

// LCD du grand cadran, dans son bas : le rapport engage. Cree avant l'aiguille, qui passe au-dessus
static void makeGearLcd(const Dial& d) {
  makeBox(d.cx() - 14, 49, 28, 13, LCD_BG);
  gearText = makeLcdText(d.cx() - 14, 49, 28, fontGearSmall, LV_TEXT_ALIGN_CENTER, "N");
}

static void makeHub(const Dial& d) { makeDisc(d.cx() - d.hub / 2, d.cy() - d.hub / 2, d.hub, BLACK, 1, ring()); }

static void makeSpeedometer(const Dial& d) {
  // 0 a 300 km/h : graduations tous les 10 (grand cadran) ou 25 km/h (petit)
  static const char* BIG[] = {"0", "50", "100", "150", "200", "250", "300", nullptr};
  static const char* SMALL[] = {"0", "", "100", "", "200", "", "", nullptr};  // 50, 150... : trop serres
  // 0 a 200 mph : graduations tous les 10 ou 20 mph
  static const char* BIG_MPH[] = {"0", "40", "80", "120", "160", "200", nullptr};
  static const char* SMALL_MPH[] = {"0", "", "80", "", "160", "", nullptr};
  bool big = d.size == CENTER.size;
  bool mph = Units::imperial();
  speedMax = mph ? 200 : 300;
  lv_obj_t* s = mph ? makeDialScale(d, big ? 21 : 11, big ? 4 : 2) : makeDialScale(d, big ? 31 : 13, big ? 5 : 2);
  lv_scale_set_range(s, 0, speedMax);
  lv_scale_set_text_src(s, mph ? (big ? BIG_MPH : SMALL_MPH) : (big ? BIG : SMALL));
  if (big) {
    makeText(d.cx() - 8, 39, 16, fontTiny, faint(), LV_TEXT_ALIGN_CENTER, Units::speedUnit());
    makeGearLcd(d);
  }
  speedDial = &d;
  makeNeedle(speedNeedle, d.cx(), d.cy(), d.needleLength, d.needleWidth, NEEDLE);
  makeHub(d);
}

static void makeTach(const Dial& d) {
  tach = makeDialScale(d, 17, 2);
  redZone = addSection(tach, RED, 0, true);
  tachLabelEvery = d.size == CENTER.size ? 1 : 2;
  tachTop = configureTach(tach, redZone, maxRpm, tachLabels, false, tachLabelEvery);
  if (d.size == CENTER.size) {
    makeText(d.cx() - 10, 39, 20, fontTiny, faint(), LV_TEXT_ALIGN_CENTER, "x1000");
    makeGearLcd(d);
  }
  tachDial = &d;
  makeNeedle(rpmNeedle, d.cx(), d.cy(), d.needleLength, d.needleWidth, NEEDLE);
  makeHub(d);
}

// Aiguille au pivot decale : vise le point de l'echelle (rayon 19, centree sur le cadran) a l'angle demande
static void pointGauge(Needle& needle, float angle) {
  const float rad = angle * 0.0174533f;
  const float x = GAUGES_X + GAUGES_SIZE / 2 + 19 * cosf(rad) - needle.cx;
  const float y = GAUGES_Y + GAUGES_SIZE / 2 + 19 * sinf(rad) - needle.cy;
  pointNeedle(needle, (int)lroundf(atan2f(y, x) * 57.29578f));
}

static void makeGaugeHub(int x, int y) { makeDisc(x - 2, y - 2, 5, BLACK, 1, ring()); }

static void makeTempFuel() {
  const int cx = GAUGES_X + GAUGES_SIZE / 2, cy = GAUGES_Y + GAUGES_SIZE / 2;
  makeDisc(GAUGES_X, GAUGES_Y, GAUGES_SIZE, BLACK, 1, ring());
  lv_obj_t* water = makeScale(GAUGES_X, GAUGES_Y, GAUGES_SIZE, WATER_START, WATER_SWEEP, 5, 2, 4, 2, marks());
  lv_scale_set_range(water, (int)WATER_MIN, (int)WATER_MAX);
  lv_scale_set_section_range(water, addSection(water, RED, 0, true), (int)WATER_HOT, (int)WATER_MAX);
  // Repere bleu du froid, comme sur la voiture
  lv_scale_set_section_range(water, addSection(water, BLUE, 0, true), (int)WATER_MIN, (int)WATER_MIN + 5);
  // Echelle tracee de haut en bas (sens horaire) : la reserve est a la fin
  lv_obj_t* fuel = makeScale(GAUGES_X, GAUGES_Y, GAUGES_SIZE, FUEL_EMPTY - FUEL_SWEEP + 360, FUEL_SWEEP, 5, 2, 4, 2, marks());
  lv_scale_set_range(fuel, 0, 100);
  lv_scale_set_section_range(fuel, addSection(fuel, RED, 0, true), 100 - (int)(FUEL_LOW * 100), 100);
  waterIcon = makeText(cx + 4, cy - 14, 8, fontIcons, faint(), LV_TEXT_ALIGN_LEFT, "e");
  fuelIcon = makeText(cx + 4, cy + 11, 8, fontIcons, faint(), LV_TEXT_ALIGN_LEFT, "f");
  makeNeedle(waterNeedle, WATER_PX, WATER_PY, 11, 1, NEEDLE);
  makeNeedle(fuelNeedle, FUEL_PX, FUEL_PY, 14, 1, NEEDLE);
  makeGaugeHub(WATER_PX, WATER_PY);
  makeGaugeHub(FUEL_PX, FUEL_PY);
}

static void build(bool speedCenter) {
  // Le grand cadran est cree en dernier : son disque noir masque une partie des petits
  if (speedCenter) makeTach(LEFT);
  else makeSpeedometer(LEFT);
  makeTempFuel();
  if (speedCenter) makeSpeedometer(CENTER);
  else makeTach(CENTER);

  // LCD des petits cadrans, sous leur bord inferieur
  makeBox(0, 54, 40, 10, LCD_BG);
  speedText = makeLcdText(0, 55, 24, lv_font_unscii_8, LV_TEXT_ALIGN_RIGHT, "0");
  makeLcdText(24, 57, 16, fontTiny, LV_TEXT_ALIGN_LEFT, Units::speedUnit(true));
  makeBox(88, 54, 40, 10, LCD_BG);
  clockText = makeLcdText(88, 55, 40, lv_font_unscii_8, LV_TEXT_ALIGN_CENTER, "--:--");

  signalLeft = makeText(0, 1, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "a");
  handbrake = makeText(9, 1, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "c");
  lampAbs = makeText(19, 2, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "ABS");
  lampBattery = makeText(32, 2, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "BAT");
  lampTc = makeText(88, 2, 8, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "TC");
  lampOil = makeText(98, 2, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "OIL");
  fullBeam = makeText(110, 1, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "d");
  signalRight = makeText(120, 1, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "b");
}

static void buildTachCenter() { build(false); }
static void buildSpeedCenter() { build(true); }

static void reset() {
  maxRpm = DEFAULT_MAX_RPM;
  tachTop = configureTach(tach, redZone, maxRpm, tachLabels, false, tachLabelEvery);
}

static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

static void render(const OutGauge::Data& d, uint32_t nowMs) {
  char text[12];

  if (d.rpm > maxRpm) {
    maxRpm = d.rpm;
    tachTop = configureTach(tach, redZone, maxRpm, tachLabels, false, tachLabelEvery);
  }
  pointNeedle(rpmNeedle, tachDial->start + (int)(tachDial->sweep * clamp01(d.rpm / tachTop)));
  float speed = Units::speed(d.speedKmh);
  pointNeedle(speedNeedle, speedDial->start + (int)(speedDial->sweep * clamp01(speed / speedMax)));
  pointGauge(waterNeedle, WATER_START + WATER_SWEEP * clamp01((d.waterTemp - WATER_MIN) / (WATER_MAX - WATER_MIN)));
  pointGauge(fuelNeedle, FUEL_EMPTY - FUEL_SWEEP * clamp01(d.fuel));

  snprintf(text, sizeof(text), "%d", (int)(speed + 0.5f));
  setText(speedText, text);

  // Rapport ; clignote en rouge quand le jeu demande de passer le rapport superieur
  Ui::gearText(d.gear, text, sizeof(text));
  setText(gearText, text);
  bool shift = (d.lights & OutGauge::LIGHT_SHIFT) && (nowMs / 100) % 2;
  setTextColor(gearText, shift || d.gear < 0 ? RED : LCD_TEXT);

  time_t now = time(nullptr);
  if (now < 1600000000) {  // heure pas encore recue par NTP
    strcpy(text, "--:--");
  } else {
    struct tm local;
    localtime_r(&now, &local);
    snprintf(text, sizeof(text), "%d:%02d", local.tm_hour, local.tm_min);
  }
  setText(clockText, text);

  setTextColor(waterIcon, d.waterTemp >= WATER_HOT ? RED : faint());
  setTextColor(fuelIcon, d.fuel < FUEL_LOW ? AMBER : faint());

  setTextColor(signalLeft, d.lights & OutGauge::LIGHT_SIGNAL_L ? GREEN : OFF);
  setTextColor(signalRight, d.lights & OutGauge::LIGHT_SIGNAL_R ? GREEN : OFF);
  setTextColor(handbrake, d.lights & OutGauge::LIGHT_HANDBRAKE ? RED : OFF);
  setTextColor(fullBeam, d.lights & OutGauge::LIGHT_FULLBEAM ? BLUE : OFF);
  setTextColor(lampAbs, d.lights & OutGauge::LIGHT_ABS ? AMBER : OFF);
  setTextColor(lampTc, d.lights & OutGauge::LIGHT_TC ? AMBER : OFF);
  setTextColor(lampBattery, d.lights & OutGauge::LIGHT_BATTERY ? RED : OFF);
  setTextColor(lampOil, (d.lights & OutGauge::LIGHT_OIL) || d.oilTemp >= OIL_HOT ? RED : OFF);
}

}  // namespace Porsche911

const Layout PORSCHE_911 = {"porsche-911-996", {"Porsche 911 996", "Porsche 911 996"}, Porsche911::buildTachCenter, Porsche911::render, Porsche911::reset, true};
const Layout PORSCHE_911_SPEED = {"porsche-911-996-speed", {"Porsche 911 996 (speed in the center)", "Porsche 911 996 (vitesse au centre)"}, Porsche911::buildSpeedCenter,
                                  Porsche911::render, Porsche911::reset, true};

}  // namespace Dashboard
