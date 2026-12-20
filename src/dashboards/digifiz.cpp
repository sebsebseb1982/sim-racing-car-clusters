#include <math.h>
#include <stdio.h>
#include <string.h>
#include <lvgl_private.h>  // zone en cours de dessin (lv_layer_t)
#include <time.h>
#include "ui.h"

// Tableau "Digifiz" inspire des combines numeriques VDO des annees 80 (Golf 2 GTI) : afficheur vert,
// segments eteints encore visibles en fantome.
//   en haut : compte-tours en barregraphe montant en courbe, chiffres dessous, zone rouge
//   au centre : vitesse en gros chiffres 7 segments, rapport a gauche ; a droite, eau en barregraphe
//   en bas : voyants, puis quatre petites fenetres : trajet, heure, huile, essence (R rouge en reserve)
// Les ~80 segments sont dessines par un seul objet LVGL (une centaine d'objets ne tiendrait pas en RAM) ;
// seuls ceux qui changent de couleur sont redessines.
namespace Dashboard {
namespace Digifiz {
using namespace Ui;

static const uint32_t VFD = 0x40FF80;        // vert de l'afficheur
static const uint32_t VFD_GHOST = 0x002810;  // segment eteint
static const uint32_t RED_ON = 0xFF2020, RED_GHOST = 0x280000;
static const uint32_t YELLOW_ON = 0xFFD000, YELLOW_GHOST = 0x282000;
static const uint32_t BOX_BG = 0x001A0A;

// ---- Segments ----

static const int MAX_SEGMENTS = 80;
static lv_area_t segArea[MAX_SEGMENTS];
static uint32_t segColor[MAX_SEGMENTS];
static int segCount;
static lv_obj_t* canvas;  // l'objet qui les dessine, sur tout l'ecran

static int addSegment(int x, int y, int w, int h, uint32_t color) {
  if (segCount == MAX_SEGMENTS) return MAX_SEGMENTS - 1;  // ne doit pas arriver : augmenter MAX_SEGMENTS
  segArea[segCount] = {x, y, x + w - 1, y + h - 1};
  segColor[segCount] = color;
  return segCount++;
}

static void setSegment(int i, uint32_t color) {
  if (segColor[i] == color) return;
  segColor[i] = color;
  lv_obj_invalidate_area(canvas, &segArea[i]);
}

static void drawSegments(lv_event_t* e) {
  lv_layer_t* layer = lv_event_get_layer(e);
  lv_draw_rect_dsc_t dsc;
  lv_draw_rect_dsc_init(&dsc);
  dsc.bg_opa = LV_OPA_COVER;
  for (int i = 0; i < segCount; i++) {
    // Chaque rectangle cree une tache de dessin : on saute ceux hors de la zone redessinee
    if (!lv_area_is_on(&segArea[i], &layer->_clip_area)) continue;
    dsc.bg_color = lv_color_hex(segColor[i]);
    lv_draw_rect(layer, &dsc, &segArea[i]);
  }
}

// ---- Chiffres 7 segments : a (haut), b, c, d (bas), e, f, g (milieu) ----

static const int DIGIT_W = 12, DIGIT_H = 22, STROKE = 2;

static int addDigit(int x, int y) {
  const int half = (DIGIT_H - 3 * STROKE) / 2;
  int first = addSegment(x + STROKE, y, DIGIT_W - 2 * STROKE, STROKE, VFD_GHOST);  // a
  addSegment(x + DIGIT_W - STROKE, y + STROKE, STROKE, half, VFD_GHOST);              // b
  addSegment(x + DIGIT_W - STROKE, y + 2 * STROKE + half, STROKE, half, VFD_GHOST);   // c
  addSegment(x + STROKE, y + DIGIT_H - STROKE, DIGIT_W - 2 * STROKE, STROKE, VFD_GHOST);  // d
  addSegment(x, y + 2 * STROKE + half, STROKE, half, VFD_GHOST);                       // e
  addSegment(x, y + STROKE, STROKE, half, VFD_GHOST);                                  // f
  addSegment(x + STROKE, y + STROKE + half, DIGIT_W - 2 * STROKE, STROKE, VFD_GHOST);  // g
  return first;
}

static uint8_t sevenSegments(char c) {
  static const uint8_t DIGITS[] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
  if (c >= '0' && c <= '9') return DIGITS[c - '0'];
  if (c == 'r') return 0x50;  // e, g
  if (c == 'n') return 0x54;  // c, e, g
  if (c == '-') return 0x40;
  return 0;
}

static void showDigit(int first, char c, uint32_t on) {
  uint8_t bits = sevenSegments(c);
  for (int s = 0; s < 7; s++) setSegment(first + s, bits & (1 << s) ? on : VFD_GHOST);
}

// ---- Geometrie ----

// Compte-tours : barres de 2 px qui montent en courbe (rapide au debut, a plat a la fin) et s'allongent
static const int BARS = 32;
static int barX(int i) { return 2 + 3 * i; }
static int barBottom(int i) {
  float t = (float)i / (BARS - 1);
  return 22 - (int)lroundf(15 * (1 - (1 - t) * (1 - t)));
}
static int barHeight(int i) { return 4 + (int)lroundf(3.0f * i / (BARS - 1)); }

static const int WATER_SEGMENTS = 10;  // de bas en haut : 2 jaunes (froid), 6 verts, 2 rouges
static const float WATER_MIN = 50, WATER_MAX = 130;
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
static lv_obj_t *tripText, *clockText, *oilText, *fuelText, *fuelIcon, *reserve;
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
    lv_obj_set_pos(labels[k], barX(i) - 1, barBottom(i) + 2);
  }
}

static lv_obj_t* makeBoxText(int x, int w, lv_text_align_t align, const char* text) {
  makeBox(x, 57, w, 7, BOX_BG);
  return makeText(x + 1, 58, w - 2, fontTiny, VFD, align, text);
}

static void build() {
  segCount = 0;
  canvas = lv_obj_create(lv_screen_active());
  lv_obj_set_pos(canvas, 0, 0);
  lv_obj_set_size(canvas, lv_pct(100), lv_pct(100));
  lv_obj_add_event_cb(canvas, drawSegments, LV_EVENT_DRAW_MAIN, nullptr);

  firstBar = segCount;
  for (int i = 0; i < BARS; i++) {
    int h = barHeight(i);
    addSegment(barX(i), barBottom(i) - h + 1, 2, h, VFD_GHOST);
  }
  for (int k = 0; k < MAX_LABELS; k++) labels[k] = makeText(0, 0, 8, fontTiny, VFD, LV_TEXT_ALIGN_LEFT, "");
  makeText(98, 2, 20, fontTiny, VFD, LV_TEXT_ALIGN_LEFT, "x1000");

  firstGear = segCount;
  for (int i = 0; i < GEAR_DIGITS; i++) addDigit(4 + i * 15, 27);
  firstSpeed = segCount;
  for (int i = 0; i < SPEED_DIGITS; i++) addDigit(46 + i * 16, 27);
  makeText(93, 44, 16, fontTiny, VFD, LV_TEXT_ALIGN_LEFT, "KM/H");

  firstWater = segCount;
  for (int j = 0; j < WATER_SEGMENTS; j++) {
    uint32_t ghost = j < 2 ? YELLOW_GHOST : j >= WATER_SEGMENTS - 2 ? RED_GHOST : VFD_GHOST;
    addSegment(120, 44 - 4 * j, 6, 3, ghost);
  }
  makeText(111, 40, 8, fontIcons, VFD, LV_TEXT_ALIGN_LEFT, "e");

  signalLeft = makeText(0, 50, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "a");
  fullBeam = makeText(10, 50, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "d");
  handbrake = makeText(20, 50, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "c");
  lampAbs = makeText(31, 51, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "ABS");
  lampTc = makeText(45, 51, 8, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "TC");
  lampBattery = makeText(55, 51, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "BAT");
  lampOil = makeText(69, 51, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "OIL");
  signalRight = makeText(120, 50, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "b");

  tripText = makeBoxText(0, 30, LV_TEXT_ALIGN_RIGHT, "0.0KM");
  clockText = makeBoxText(33, 24, LV_TEXT_ALIGN_CENTER, "--:--");
  oilText = makeBoxText(60, 30, LV_TEXT_ALIGN_CENTER, "HUI --");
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

  int speed = (int)(d.speedKmh + 0.5f);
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

  int lit = (int)lroundf(WATER_SEGMENTS * (d.waterTemp - WATER_MIN) / (WATER_MAX - WATER_MIN));
  for (int j = 0; j < WATER_SEGMENTS; j++) {
    bool on = j < lit;
    uint32_t color = j < 2 ? (on ? YELLOW_ON : YELLOW_GHOST)
                     : j >= WATER_SEGMENTS - 2 ? (on ? RED_ON : RED_GHOST)
                                               : (on ? VFD : VFD_GHOST);
    setSegment(firstWater + j, color);
  }

  // Trajet : distance parcourue depuis le debut de la partie
  if (lastMs != 0 && nowMs - lastMs < 1000) tripKm += d.speedKmh * (nowMs - lastMs) / 3600000.0f;
  lastMs = nowMs;
  if (tripKm < 1000) snprintf(text, sizeof(text), "%.1fKM", tripKm);
  else snprintf(text, sizeof(text), "%dKM", (int)tripKm % 100000);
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

  snprintf(text, sizeof(text), "HUI %d", (int)(d.oilTemp + 0.5f));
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

const Layout DIGIFIZ = {"digifiz", "Digifiz (années 80)", Digifiz::build, Digifiz::render, Digifiz::reset};

}  // namespace Dashboard
