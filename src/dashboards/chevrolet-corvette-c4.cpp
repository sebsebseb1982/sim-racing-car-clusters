#include <math.h>
#include <stdio.h>
#include "ui.h"

// Tableau inspire du combine a cristaux liquides de la Corvette C4 (1984) : deux barregraphes faits de
// fines barres horizontales qui montent en penchant vers la droite, chiffres orange 7 segments dont les
// segments eteints restent visibles en fantome.
//   a gauche : vitesse en barregraphe (0 a 240 km/h, ou 0 a 160 mph) et en chiffres
//   au centre : eau et huile dans deux fenetres cerclees d'orange, essence en barres entre les deux,
//               rapport, distance parcourue, clignotants, feux de route et voyants
//   a droite : compte-tours en barregraphe, regime en centaines de tr/min, fleche de passage de rapport
// Les barres et les chiffres sont des Ui::Segments (un seul objet LVGL pour tous).
namespace Dashboard {
namespace C4 {
using namespace Ui;

static const uint32_t ORANGE = 0xFF9800, ORANGE_GHOST = 0x2C1A00;
static const uint32_t FRAME = 0xC86400;                          // contour des fenetres
static const uint32_t BAR = 0xB0FF20, BAR_GHOST = 0x10340A;      // vert-jaune des barregraphes
static const uint32_t RED_ON = 0xFF2020, RED_GHOST = 0x300000;
static const uint32_t ARROW_ON = 0xFFD000, ARROW_GHOST = 0x282000;

static const float WATER_HOT = 110;
static const float OIL_HOT = 130;
static const float FUEL_LOW = 0.1f;
static int speedTop;  // km/h ou mph, selon les unites

// ---- Barregraphes ----

// 30 barres d'un pixel, un pixel d'ecart : presque verticales en bas, elles partent vers la droite en
// montant et s'allongent
static const int ROWS = 30;
static const int LEAN = 17;  // decalage de la barre du haut par rapport a celle du bas
static int rowY(int r) { return 61 - 2 * r; }
static int rowLeft(int base, int r) {
  float t = (float)r / (ROWS - 1);
  return base + (int)lroundf(LEAN * t * t);
}
static int rowWidth(int r) { return 4 + (int)lroundf(6.0f * r / (ROWS - 1)); }

static const int MAX_LABELS = 11;
static const int LABEL_W = 16;  // "240-"

struct Band {
  int base;   // abscisse de la barre du bas
  int first;  // premier segment
  lv_obj_t* labels[MAX_LABELS];
};

static void buildBand(Band& band, int base) {
  band.base = base;
  band.first = Segments::count();
  for (int r = 0; r < ROWS; r++) Segments::add(rowLeft(base, r), rowY(r), rowWidth(r), 1, BAR_GHOST);
  for (int k = 0; k < MAX_LABELS; k++) {
    band.labels[k] = makeText(0, 0, LABEL_W, fontTiny, ORANGE, LV_TEXT_ALIGN_RIGHT, "");
  }
}

// Chiffres a gauche des barres, suivis d'un tiret : un tous les step, de 0 a top ; affiches divises par divisor
static void labelBand(Band& band, int top, int step, int divisor) {
  for (int k = 0; k < MAX_LABELS; k++) {
    int value = k * step;
    if (value > top) {
      lv_label_set_text(band.labels[k], "");
      continue;
    }
    int r = (int)lroundf((float)value * ROWS / top);
    if (r > ROWS - 1) r = ROWS - 1;
    lv_label_set_text_fmt(band.labels[k], "%d-", value / divisor);
    lv_obj_set_pos(band.labels[k], rowLeft(band.base, r) - LABEL_W, rowY(r) - 2);
  }
}

// Une barre par tranche de top / ROWS ; rouges a partir de redFrom
static void showBand(const Band& band, float value, float top, float redFrom) {
  for (int r = 0; r < ROWS; r++) {
    bool on = value > r * top / ROWS;
    bool red = (r + 1) * top / ROWS > redFrom;
    Segments::set(band.first + r, red ? (on ? RED_ON : RED_GHOST) : (on ? BAR : BAR_GHOST));
  }
}

// ---- Chiffres ----

static const int BIG_W = 7, BIG_H = 14;       // vitesse et regime
static const int GEAR_W = 10, GEAR_H = 18;    // rapport
static const int MINI_W = 4, MINI_H = 7;      // fenetres et trajet

static int addDigits(int count, int x, int y, int w, int h, int stroke, int gap) {
  int first = Segments::count();
  for (int i = 0; i < count; i++) Segments::addDigit(x + i * (w + gap), y, w, h, stroke, ORANGE_GHOST);
  return first;
}

static void showDigits(int first, const char* text, uint32_t on) {
  for (int i = 0; text[i]; i++) Segments::showDigit(first + 7 * i, text[i], on, ORANGE_GHOST);
}

// Fenetre cerclee d'orange : temperature sur trois chiffres et nom dessous. En degres C, le premier chiffre
// n'est jamais qu'un 1 ; en degres F (jusqu'a 2xx), il faut trois chiffres complets et un pixel de plus
struct Window {
  int hundred;  // les deux segments du 1 des centaines ; -1 en degres F
  int digits;   // dizaines et unites, ou les trois chiffres en degres F
};

static int windowWidth() { return Units::imperial() ? 18 : 17; }

static void buildWindow(Window& win, int x, const char* name) {
  const int w = windowWidth(), h = 17;
  Segments::add(x + 1, 0, w - 2, 1, FRAME);  // coins laisses vides : contour arrondi
  Segments::add(x + 1, h - 1, w - 2, 1, FRAME);
  Segments::add(x, 1, 1, h - 2, FRAME);
  Segments::add(x + w - 1, 1, 1, h - 2, FRAME);
  if (Units::imperial()) {
    win.hundred = -1;
    win.digits = addDigits(3, x + 2, 2, MINI_W, MINI_H, 1, 1);
  } else {
    win.hundred = Segments::add(x + 3, 3, 1, 2, ORANGE_GHOST);
    Segments::add(x + 3, 6, 1, 2, ORANGE_GHOST);
    win.digits = addDigits(2, x + 5, 2, MINI_W, MINI_H, 1, 1);
  }
  makeText(x + 1, 10, w - 2, fontTiny, ORANGE, LV_TEXT_ALIGN_CENTER, name);
}

// celsius : la temperature recue du jeu, affichee dans l'unite choisie
static void showWindow(const Window& win, float celsius, bool alert) {
  int v = (int)lroundf(Units::temperature(celsius));
  int top = win.hundred < 0 ? 999 : 199;
  if (v < 0) v = 0;
  if (v > top) v = top;
  uint32_t on = alert ? RED_ON : ORANGE;
  char text[4];
  if (win.hundred < 0) {
    snprintf(text, sizeof(text), "%3d", v);
  } else {
    Segments::set(win.hundred, v >= 100 ? on : ORANGE_GHOST);
    Segments::set(win.hundred + 1, v >= 100 ? on : ORANGE_GHOST);
    snprintf(text, sizeof(text), v >= 100 ? "%02d" : "%2d", v % 100);
  }
  showDigits(win.digits, text, on);
}

// ---- Tableau ----

static const int FUEL_BARS = 8;
static const int ARROW_ROWS = 6;  // 5 lignes de pointe et la tige

static Band speedBand, tachBand;
static Window water, oil;
static int speedDigits, rpmDigits, gearDigit, tripDigits, tripDot, fuelFirst, arrowFirst;
static float maxRpm = DEFAULT_MAX_RPM;
static float tripKm = 0;
static uint32_t lastMs = 0;
static lv_obj_t *signalLeft, *signalRight, *handbrake, *fullBeam, *lampAbs, *lampTc, *lampBattery, *lampOil, *fuelIcon;

// Echelle du compte-tours selon le regime maximal : chiffres en centaines de tr/min (10, 20...)
static int tachTop() {
  int topK = (int)((maxRpm + 999) / 1000);
  return (topK < 7 ? 7 : topK) * 1000;
}

static void rescale() {
  int top = tachTop();
  labelBand(tachBand, top, top > 10000 ? 2000 : 1000, 100);
}

static void build() {
  Segments::begin();

  // Vitesse
  speedTop = Units::imperial() ? 160 : 240;
  buildBand(speedBand, 14);
  labelBand(speedBand, speedTop, 40, 1);
  speedDigits = addDigits(3, 24, 43, BIG_W, BIG_H, 2, 1);
  makeText(24, 59, 23, fontTiny, ORANGE, LV_TEXT_ALIGN_CENTER, Units::speedUnit(true));

  // Compte-tours
  buildBand(tachBand, 101);
  rpmDigits = addDigits(2, 111, 43, BIG_W, BIG_H, 2, 2);
  makeText(111, 59, 16, fontTiny, ORANGE, LV_TEXT_ALIGN_CENTER, "x100");
  arrowFirst = Segments::count();  // fleche de passage de rapport
  for (int i = 0; i < ARROW_ROWS - 1; i++) Segments::add(95 - i, 2 + i, 2 * i + 1, 1, ARROW_GHOST);
  Segments::add(94, 7, 3, 5, ARROW_GHOST);

  // Centre : fenetres et essence
  buildWindow(water, 64 - windowWidth(), I18n::tr("H2O", "EAU"));  // jusqu'au bord de la dalle de gauche
  buildWindow(oil, 72, I18n::tr("OIL", "HUI"));
  fuelFirst = Segments::count();
  for (int j = 0; j < FUEL_BARS; j++) Segments::add(65, 15 - 2 * j, 6, 1, BAR_GHOST);
  fuelIcon = makeText(65, 18, 8, fontIcons, ORANGE, LV_TEXT_ALIGN_LEFT, "f");

  // Rapport et trajet
  gearDigit = addDigits(1, 50, 20, GEAR_W, GEAR_H, 2, 0);
  tripDigits = addDigits(2, 73, 21, MINI_W, MINI_H, 1, 1);
  addDigits(1, 85, 21, MINI_W, MINI_H, 1, 0);  // dixiemes, a la suite des deux autres
  tripDot = Segments::add(83, 27, 1, 1, ORANGE_GHOST);
  makeText(72, 30, 17, fontTiny, ORANGE, LV_TEXT_ALIGN_CENTER, "TRIP");

  // Voyants
  signalLeft = makeText(48, 42, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "a");
  fullBeam = makeText(56, 42, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "d");
  handbrake = makeText(73, 42, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "c");
  signalRight = makeText(81, 42, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "b");
  lampAbs = makeText(48, 51, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "ABS");
  lampTc = makeText(73, 51, 8, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "TC");
  lampBattery = makeText(48, 58, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "BAT");
  lampOil = makeText(73, 58, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "OIL");

  rescale();
}

static void reset() {
  maxRpm = DEFAULT_MAX_RPM;
  tripKm = 0;
  lastMs = 0;
  rescale();
}

static void render(const OutGauge::Data& d, uint32_t nowMs) {
  char text[8];

  float shownSpeed = Units::speed(d.speedKmh);
  showBand(speedBand, shownSpeed, speedTop, INFINITY);
  int speed = (int)lroundf(shownSpeed);
  snprintf(text, sizeof(text), "%3d", speed > 999 ? 999 : speed);
  showDigits(speedDigits, text, ORANGE);

  if (d.rpm > maxRpm) {
    maxRpm = d.rpm;
    rescale();
  }
  showBand(tachBand, d.rpm, tachTop(), maxRpm * RED_ZONE);
  int hundreds = (int)lroundf(d.rpm / 100);
  snprintf(text, sizeof(text), "%2d", hundreds > 99 ? 99 : hundreds);
  showDigits(rpmDigits, text, ORANGE);
  uint32_t arrow = d.lights & OutGauge::LIGHT_SHIFT ? ARROW_ON : ARROW_GHOST;
  for (int i = 0; i < ARROW_ROWS; i++) Segments::set(arrowFirst + i, arrow);

  // Rapport : r (marche arriere, en rouge), n, 1, 2...
  text[0] = d.gear < 0 ? 'r' : d.gear == 0 ? 'n' : (char)('0' + (d.gear > 9 ? 9 : d.gear));
  text[1] = 0;
  showDigits(gearDigit, text, d.gear < 0 ? RED_ON : ORANGE);

  showWindow(water, d.waterTemp, d.waterTemp >= WATER_HOT);
  showWindow(oil, d.oilTemp, d.oilTemp >= OIL_HOT);

  int fuel = (int)lroundf(d.fuel * FUEL_BARS);
  if (fuel == 0 && d.fuel > 0) fuel = 1;  // une barre rouge tant qu'il reste de l'essence
  bool fuelLow = d.fuel < FUEL_LOW;
  uint32_t fuelOn = fuelLow ? RED_ON : BAR;
  setTextColor(fuelIcon, fuelLow ? RED_ON : ORANGE);
  for (int j = 0; j < FUEL_BARS; j++) Segments::set(fuelFirst + j, j < fuel ? fuelOn : BAR_GHOST);

  // Trajet : distance parcourue depuis le debut de la partie, au dixieme sous 100 km (ou miles)
  if (lastMs != 0 && nowMs - lastMs < 1000) tripKm += d.speedKmh * (nowMs - lastMs) / 3600000.0f;
  lastMs = nowMs;
  float trip = Units::distance(tripKm);
  int tenths = (int)(trip * 10);
  if (tenths < 1000) snprintf(text, sizeof(text), "%2d%d", tenths / 10, tenths % 10);
  else snprintf(text, sizeof(text), "%3d", (int)trip % 1000);
  showDigits(tripDigits, text, ORANGE);
  Segments::set(tripDot, tenths < 1000 ? ORANGE : ORANGE_GHOST);

  setTextColor(signalLeft, d.lights & OutGauge::LIGHT_SIGNAL_L ? GREEN : OFF);
  setTextColor(signalRight, d.lights & OutGauge::LIGHT_SIGNAL_R ? GREEN : OFF);
  setTextColor(handbrake, d.lights & OutGauge::LIGHT_HANDBRAKE ? RED : OFF);
  setTextColor(fullBeam, d.lights & OutGauge::LIGHT_FULLBEAM ? BLUE : OFF);
  setTextColor(lampAbs, d.lights & OutGauge::LIGHT_ABS ? AMBER : OFF);
  setTextColor(lampTc, d.lights & OutGauge::LIGHT_TC ? AMBER : OFF);
  setTextColor(lampBattery, d.lights & OutGauge::LIGHT_BATTERY ? RED : OFF);
  setTextColor(lampOil, d.lights & OutGauge::LIGHT_OIL ? RED : OFF);
}

}  // namespace C4

const Layout CORVETTE_C4 = {"chevrolet-corvette-c4", {"Chevrolet Corvette C4", "Chevrolet Corvette C4"}, C4::build, C4::render, C4::reset};

}  // namespace Dashboard
