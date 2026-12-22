#include <stdio.h>
#include <string.h>
#include "ui.h"

// Tableau "Delta" inspire du combine Veglia Borletti de la Lancia Delta HF Integrale : une planche grise,
// des cadrans noirs, graduations, chiffres et aiguilles jaunes.
//   gauche : compteur, 0 a 9 heures et la fin de l'echelle a 6 heures ; dans le quart libre, le totaliseur a
//            tambours (distance parcourue depuis le debut de la partie, dixiemes sur fond rouge)
//   droite : compte-tours en centaines de tr/min, qui part de 3 heures et passe par le bas, comme sur la
//            voiture ; dans le quart libre, le rapport engage
//   centre : pression du turbo en haut ; en bas, huile, essence et eau. Le jeu ne transmet pas la tension :
//            la temperature d'huile remplace le voltmetre
// Voyants ronds, sombres une fois eteints : l'icone passe en noir sur fond vif quand ils s'allument.
namespace Dashboard {
namespace Delta {
using namespace Ui;

static const uint32_t FACE = 0x000000;
static const uint32_t DRUM = 0x202020, DRUM_TENTH = 0xA01818;

// Couleurs de jour et de nuit : la nuit, l'eclairage tire le jaune vers le vert, la planche s'assombrit
static uint32_t white() { return dayNight(WHITE, 0xC0D080); }  // totaliseur et rapport
static uint32_t faint() { return dayNight(GREY, 0x486010); }  // unites et icones des voyants eteints
static uint32_t marks() { return dayNight(0xE0B000, 0x90C000); }  // graduations et chiffres
static uint32_t needleColor() { return dayNight(0xFFFF50, 0xF0FF40); }  // plus clair que les chiffres, pour s'en detacher
static uint32_t panelColor() { return dayNight(0x242C30, 0x080C08); }  // gris un peu bleu
static uint32_t ring() { return dayNight(0x505050, 0x182010); }
static uint32_t hub() { return dayNight(0x303030, 0x101810); }

// Geometrie (pixels) ; angles en degres, 0 = 3 heures, sens horaire
static const int BIG_SIZE = 47, BIG_Y = 1;
static const int SPEEDO_X = 0, TACH_X = 81;  // centres (23, 24) et (104, 24)
static const int SPEEDO_START = 180, TACH_START = 0, BIG_SWEEP = 270;
static const int BOOST_X = 50, BOOST_Y = 0, BOOST_SIZE = 29;               // centre (64, 14)
static const int SMALL_Y = 43, SMALL_SIZE = 21;
static const int OIL_X = 33, FUEL_X = 54, WATER_X = 75;                    // centres (43|64|85, 53)
static const int GAUGE_START = 215, GAUGE_SWEEP = 110;                     // arc en haut, de gauche a droite
static const int LAMP_SIZE = 13;

static int speedMax;    // km/h ou mph, selon les unites : fin de l'echelle du compteur
static float boostMax;  // bar ou psi
static const int TACH_MIN_TOP = 9;  // 9000 tr/min
static const float WATER_MIN = 50, WATER_MAX = 130;
static const float OIL_MIN = 50, OIL_MAX = 150;
static const float WATER_HOT = 110;
static const float OIL_HOT = 130;
static const float FUEL_LOW = 0.1f;

// Voyant rond : disque et icone (ou texte) au centre
struct Lamp {
  lv_obj_t *disc, *icon;
  uint32_t on, off;
};

static float maxRpm = DEFAULT_MAX_RPM;
static int tachTop;
static TachLabels tachLabels;
static lv_obj_t* tach;
static lv_scale_section_t* redZone;
static float tripKm = 0;
static uint32_t lastMs = 0;
static Needle speedNeedle, rpmNeedle, boostNeedle, oilNeedle, fuelNeedle, waterNeedle;
static lv_obj_t *odoText, *odoTenth, *gearText, *oilIcon, *fuelIcon, *waterIcon, *signalLeft, *signalRight;
static Lamp fullBeam, lampBattery, lampOil, handbrake, lampAbs, lampTc;

static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

static void makeHub(int cx, int cy, int size) { makeDisc(cx - size / 2, cy - size / 2, size, hub(), 0, 0); }

static lv_obj_t* makeBigDial(int x, int start, int ticks, int majorEvery, int labelPad) {
  makeDisc(x, BIG_Y, BIG_SIZE, FACE, 1, ring());
  lv_obj_t* s = makeScale(x + 1, BIG_Y + 1, BIG_SIZE - 2, start, BIG_SWEEP, ticks, majorEvery, 3, 2, marks());
  lv_obj_set_style_pad_radial(s, labelPad, LV_PART_INDICATOR);
  lv_scale_set_label_show(s, true);
  return s;
}

static void makeSpeedometer() {
  // Un chiffre tous les 40 km/h ou 40 mph : ceux de la voiture (tous les 20) ne tiendraient pas
  static const char* LABELS[] = {"0", "40", "80", "120", "160", "200", "240", nullptr};
  static const char* LABELS_MPH[] = {"0", "40", "80", "120", "160", nullptr};
  const int cx = SPEEDO_X + BIG_SIZE / 2, cy = BIG_Y + BIG_SIZE / 2;
  bool mph = Units::imperial();
  speedMax = mph ? 160 : 240;
  // Une graduation tous les 10 km/h ou 10 mph
  lv_obj_t* s = makeBigDial(SPEEDO_X, SPEEDO_START, speedMax / 10 + 1, 4, -11);
  lv_scale_set_range(s, 0, speedMax);
  lv_scale_set_text_src(s, mph ? LABELS_MPH : LABELS);
  makeText(cx - 7, cy - 8, 16, fontTiny, faint(), LV_TEXT_ALIGN_CENTER, Units::speedUnit());

  // Totaliseur a tambours, dans le quart sans echelle
  makeBox(cx - 20, cy + 5, 17, 7, DRUM);
  makeBox(cx - 3, cy + 5, 5, 7, DRUM_TENTH);
  odoText = makeText(cx - 19, cy + 6, 16, fontTiny, white(), LV_TEXT_ALIGN_LEFT, "0000");
  odoTenth = makeText(cx - 2, cy + 6, 4, fontTiny, white(), LV_TEXT_ALIGN_LEFT, "0");

  makeNeedle(speedNeedle, cx, cy, 19, 2, needleColor());
  makeHub(cx, cy, 7);
}

static void configure() {
  // 0, 30, 60 et 90 seulement, les plus gros de la voiture : les autres se toucheraient
  tachTop = configureTach(tach, redZone, maxRpm, tachLabels, true, 3, TACH_MIN_TOP, 10);
}

static void makeTach() {
  const int cx = TACH_X + BIG_SIZE / 2, cy = BIG_Y + BIG_SIZE / 2;
  tach = makeBigDial(TACH_X, TACH_START, 19, 2, -11);
  redZone = addSection(tach, RED, 0, true);
  configure();
  makeText(cx - 7, cy + 5, 16, fontTiny, faint(), LV_TEXT_ALIGN_CENTER, "x100");
  gearText = makeText(cx + 4, cy - 16, 14, fontGearSmall, white(), LV_TEXT_ALIGN_CENTER, "N");
  makeNeedle(rpmNeedle, cx, cy, 19, 2, needleColor());
  makeHub(cx, cy, 7);
}

static void makeBoost() {
  const int cx = BOOST_X + BOOST_SIZE / 2, cy = BOOST_Y + BOOST_SIZE / 2 + 2;  // pivot sous le centre
  const int radius = 13;
  bool psi = Units::imperial();
  boostMax = psi ? 18 : 1.2f;
  makeDisc(BOOST_X, BOOST_Y, BOOST_SIZE, FACE, 1, ring());
  makeScale(cx - radius, cy - radius, 2 * radius + 1, GAUGE_START, GAUGE_SWEEP, 7, 3, 4, 2, marks());
  makeText(cx - 11, cy - 2, 4, fontTiny, marks(), LV_TEXT_ALIGN_LEFT, "0");
  makeText(cx + 4, cy - 2, 10, fontTiny, marks(), LV_TEXT_ALIGN_LEFT, psi ? "18" : "1.2");
  makeText(cx - 5, cy + 5, 12, fontTiny, faint(), LV_TEXT_ALIGN_LEFT, Units::pressureUnit());
  makeNeedle(boostNeedle, cx, cy, 11, 1, needleColor());
  makeHub(cx, cy, 3);
}

// Petit cadran : arc en haut, aiguille depuis le centre, icone dessous
static lv_obj_t* makeSmallDial(int x, Needle& needle, lv_obj_t*& icon, int iconX, const char* symbol) {
  const int cx = x + SMALL_SIZE / 2, cy = SMALL_Y + SMALL_SIZE / 2;
  makeDisc(x, SMALL_Y, SMALL_SIZE, FACE, 1, ring());
  lv_obj_t* s = makeScale(x + 1, SMALL_Y + 1, SMALL_SIZE - 2, GAUGE_START, GAUGE_SWEEP, 5, 2, 3, 2, marks());
  icon = makeText(cx + iconX, cy + 2, 8, fontIcons, marks(), LV_TEXT_ALIGN_LEFT, symbol);
  makeNeedle(needle, cx, cy, 8, 1, needleColor());
  makeHub(cx, cy, 3);
  return s;
}

static void makeGauges() {
  lv_obj_t* oil = makeSmallDial(OIL_X, oilNeedle, oilIcon, -4, "h");
  lv_scale_set_range(oil, (int)OIL_MIN, (int)OIL_MAX);
  lv_scale_set_section_range(oil, addSection(oil, RED, 0, true), (int)OIL_HOT, (int)OIL_MAX);
  lv_obj_t* fuel = makeSmallDial(FUEL_X, fuelNeedle, fuelIcon, -2, "f");
  lv_scale_set_range(fuel, 0, 100);
  lv_scale_set_section_range(fuel, addSection(fuel, RED, 0, true), 0, (int)(FUEL_LOW * 100));
  lv_obj_t* water = makeSmallDial(WATER_X, waterNeedle, waterIcon, -2, "e");
  lv_scale_set_range(water, (int)WATER_MIN, (int)WATER_MAX);
  lv_scale_set_section_range(water, addSection(water, RED, 0, true), (int)WATER_HOT, (int)WATER_MAX);
}

static void makeLamp(Lamp& lamp, int x, int y, uint32_t on, uint32_t off, const lv_font_t& font, int w, const char* symbol) {
  lamp.on = on;
  lamp.off = off;
  lamp.disc = makeDot(x, y, LAMP_SIZE, off);
  lamp.icon = makeText(x + (LAMP_SIZE - w + 1) / 2, y + (LAMP_SIZE - font.line_height) / 2, w, font, faint(),
                       LV_TEXT_ALIGN_LEFT, symbol);
}

static void setLamp(Lamp& lamp, bool lit) {
  setFill(lamp.disc, lit ? lamp.on : lamp.off);
  setTextColor(lamp.icon, lit ? 0x000000 : faint());
}

static void makeLamps() {
  static const uint32_t DARK_RED = 0x200404, DARK_AMBER = 0x201000, DARK_BLUE = 0x001020;
  const int low = 50, mid = 29;  // sous les grands cadrans ; entre le turbo et l'essence
  makeLamp(fullBeam, 2, low, BLUE, DARK_BLUE, fontIcons, 8, "d");
  makeLamp(lampBattery, 17, low, RED, DARK_RED, fontIcons, 8, "g");
  makeLamp(lampOil, 50, mid, RED, DARK_RED, fontIcons, 8, "h");
  makeLamp(handbrake, 65, mid, RED, DARK_RED, fontIcons, 8, "c");
  makeLamp(lampAbs, 98, low, AMBER, DARK_AMBER, fontTiny, 11, "ABS");
  makeLamp(lampTc, 113, low, AMBER, DARK_AMBER, fontTiny, 7, "TC");

  // Fleches des clignotants, de part et d'autre du turbo comme sur la voiture
  signalLeft = makeText(41, 1, 8, fontIcons, FACE, LV_TEXT_ALIGN_LEFT, "a");
  signalRight = makeText(80, 1, 8, fontIcons, FACE, LV_TEXT_ALIGN_LEFT, "b");
}

static void build() {
  makeBox(0, 0, 128, 64, panelColor());
  makeSpeedometer();
  makeTach();
  makeBoost();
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
  float speed = Units::speed(d.speedKmh);
  float boost = d.hasTurbo ? Units::pressure(d.turboBar) : 0;  // sans turbo, l'aiguille reste a 0
  pointNeedle(speedNeedle, SPEEDO_START + (int)(BIG_SWEEP * clamp01(speed / speedMax)));
  pointNeedle(rpmNeedle, TACH_START + (int)(BIG_SWEEP * clamp01(d.rpm / tachTop)));
  pointNeedle(boostNeedle, GAUGE_START + (int)(GAUGE_SWEEP * clamp01(boost / boostMax)));
  pointNeedle(oilNeedle, GAUGE_START + (int)(GAUGE_SWEEP * clamp01((d.oilTemp - OIL_MIN) / (OIL_MAX - OIL_MIN))));
  pointNeedle(fuelNeedle, GAUGE_START + (int)(GAUGE_SWEEP * clamp01(d.fuel)));
  pointNeedle(waterNeedle, GAUGE_START + (int)(GAUGE_SWEEP * clamp01((d.waterTemp - WATER_MIN) / (WATER_MAX - WATER_MIN))));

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
  setText(gearText, text);
  bool shift = (d.lights & OutGauge::LIGHT_SHIFT) && (nowMs / 100) % 2;
  setTextColor(gearText, shift || d.gear < 0 ? RED : white());

  bool oilHot = d.oilTemp >= OIL_HOT;
  setTextColor(oilIcon, oilHot ? RED : marks());
  setTextColor(fuelIcon, d.fuel < FUEL_LOW ? RED : marks());
  setTextColor(waterIcon, d.waterTemp >= WATER_HOT ? RED : marks());

  setTextColor(signalLeft, d.lights & OutGauge::LIGHT_SIGNAL_L ? GREEN : FACE);
  setTextColor(signalRight, d.lights & OutGauge::LIGHT_SIGNAL_R ? GREEN : FACE);
  setLamp(fullBeam, d.lights & OutGauge::LIGHT_FULLBEAM);
  setLamp(lampBattery, d.lights & OutGauge::LIGHT_BATTERY);
  setLamp(lampOil, (d.lights & OutGauge::LIGHT_OIL) || oilHot);
  setLamp(handbrake, d.lights & OutGauge::LIGHT_HANDBRAKE);
  setLamp(lampAbs, d.lights & OutGauge::LIGHT_ABS);
  setLamp(lampTc, d.lights & OutGauge::LIGHT_TC);
}

}  // namespace Delta

const Layout DELTA = {"lancia-delta-integrale", {"Lancia Delta Integrale", "Lancia Delta Integrale"}, Delta::build, Delta::render, Delta::reset, true};

}  // namespace Dashboard
