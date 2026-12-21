#include <stdio.h>
#include <string.h>
#include "ui.h"

// Tableau "Sport" sur les deux dalles : compte-tours a aiguille et rapport a gauche ;
// LED de passage de rapport, vitesse et petites jauges a droite
namespace Dashboard {
namespace Sport {
using namespace Ui;

static const float LED_FIRST = 0.60f;  // regime de la premiere LED, puis une LED de plus tous les 5 %
static const float LED_STEP = 0.05f;
static const float WATER_HOT = 110;
static const float OIL_HOT = 130;  // seuil du voyant d'huile du jeu
static const float FUEL_LOW = 0.1f;

static float maxRpm = DEFAULT_MAX_RPM;
static int shownRpm;

struct MiniGauge {
  lv_obj_t* arc;
  Needle needle;
  lv_obj_t* label;
};

static const int LED_COUNT = 8;
static lv_obj_t *dial, *needle, *gear, *speed, *turbo;
static lv_scale_section_t* redZone;
static TachLabels dialLabels;
static lv_obj_t* leds[LED_COUNT];
static MiniGauge fuel, water, oil;
static lv_obj_t *signalLeft, *signalRight, *handbrake, *fullBeam, *lampAbs, *lampTc, *lampBattery, *lampOil;

static void makeDial() {
  lv_obj_t* root = lv_screen_active();
  dial = lv_scale_create(root);
  lv_obj_set_pos(dial, 0, 0);
  lv_obj_set_size(dial, 64, 64);
  lv_scale_set_mode(dial, LV_SCALE_MODE_ROUND_INNER);
  lv_scale_set_angle_range(dial, 270);
  lv_scale_set_rotation(dial, 135);
  lv_scale_set_label_show(dial, true);
  lv_obj_set_style_arc_width(dial, 1, LV_PART_MAIN);
  lv_obj_set_style_arc_color(dial, lv_color_hex(GREY), LV_PART_MAIN);
  lv_obj_set_style_text_font(dial, &fontTiny, LV_PART_INDICATOR);
  lv_obj_set_style_text_color(dial, lv_color_hex(WHITE), LV_PART_INDICATOR);
  lv_obj_set_style_length(dial, 5, LV_PART_INDICATOR);
  lv_obj_set_style_line_width(dial, 2, LV_PART_INDICATOR);
  lv_obj_set_style_line_color(dial, lv_color_hex(WHITE), LV_PART_INDICATOR);
  lv_obj_set_style_pad_radial(dial, -10, LV_PART_INDICATOR);  // chiffres contre les graduations (15 px d'ecart par defaut)
  lv_obj_set_style_length(dial, 3, LV_PART_ITEMS);
  lv_obj_set_style_line_width(dial, 1, LV_PART_ITEMS);
  lv_obj_set_style_line_color(dial, lv_color_hex(WHITE), LV_PART_ITEMS);

  redZone = addSection(dial, RED, 3, true);
  configureTach(dial, redZone, maxRpm, dialLabels, true);

  gear = makeText(17, 43, 30, fontGear, AMBER, LV_TEXT_ALIGN_CENTER, "N");
  needle = makeLine(2, RED);
  lv_obj_set_style_line_rounded(needle, true, 0);
  makeDot(29, 29, 7, GREY);
}

static void makeMiniGauge(MiniGauge& gauge, int cx, const char* name, uint32_t color) {
  static const int TOP = 41, RADIUS = 10, LENGTH = 8;
  gauge.arc = lv_arc_create(lv_screen_active());
  lv_obj_set_pos(gauge.arc, cx - RADIUS, TOP);
  lv_obj_set_size(gauge.arc, 2 * RADIUS + 1, 2 * RADIUS + 1);
  lv_arc_set_rotation(gauge.arc, 180);
  lv_arc_set_bg_angles(gauge.arc, 0, 180);
  lv_arc_set_range(gauge.arc, 0, 100);
  lv_obj_set_style_arc_width(gauge.arc, 3, LV_PART_MAIN);
  lv_obj_set_style_arc_color(gauge.arc, lv_color_hex(OFF), LV_PART_MAIN);
  lv_obj_set_style_arc_width(gauge.arc, 3, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(gauge.arc, lv_color_hex(color), LV_PART_INDICATOR);
  makeNeedle(gauge.needle, cx, TOP + RADIUS, LENGTH, 1, WHITE);
  lv_obj_set_style_line_rounded(gauge.needle.line, false, 0);
  // 16 px de large : FUEL, 4 caracteres
  gauge.label = makeText(cx - 7, 53, 16, fontTiny, GREY, LV_TEXT_ALIGN_CENTER, name);
}

static void updateMiniGauge(MiniGauge& gauge, float ratio, uint32_t color, bool alert) {
  int percent = ratio <= 0 ? 0 : ratio >= 1 ? 100 : (int)(ratio * 100 + 0.5f);
  if (percent != lv_arc_get_value(gauge.arc)) lv_arc_set_value(gauge.arc, percent);
  pointNeedle(gauge.needle, 180 + percent * 180 / 100);
  lv_color_t c = lv_color_hex(alert ? RED : color);
  if (!lv_color_eq(lv_obj_get_style_arc_color(gauge.arc, LV_PART_INDICATOR), c)) {
    lv_obj_set_style_arc_color(gauge.arc, c, LV_PART_INDICATOR);
  }
  setTextColor(gauge.label, alert ? RED : GREY);
}

static void build() {
  shownRpm = -1;
  makeDial();
  signalLeft = makeText(0, 0, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "a");
  signalRight = makeText(56, 0, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "b");
  handbrake = makeText(0, 57, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "c");
  fullBeam = makeText(56, 57, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "d");

  for (int i = 0; i < LED_COUNT; i++) leds[i] = makeDot(65 + i * 8, 0, 6, OFF);
  speed = makeText(64, 8, 64, fontSpeed, WHITE, LV_TEXT_ALIGN_RIGHT, "0");
  makeText(66, 35, 20, fontTiny, GREY, LV_TEXT_ALIGN_LEFT, Units::speedUnit());
  turbo = makeText(92, 35, 36, fontTiny, CYAN, LV_TEXT_ALIGN_RIGHT, "");

  makeMiniGauge(fuel, 75, I18n::tr("FUEL", "ESS"), AMBER);
  makeMiniGauge(water, 96, I18n::tr("H2O", "EAU"), CYAN);
  makeMiniGauge(oil, 117, I18n::tr("OIL", "HUI"), GREEN);

  lampAbs = makeText(66, 59, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "ABS");
  lampTc = makeText(84, 59, 8, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "TC");
  lampBattery = makeText(98, 59, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "BAT");
  lampOil = makeText(116, 59, 12, fontTiny, OFF, LV_TEXT_ALIGN_LEFT, "OIL");
}

static void reset() {
  maxRpm = DEFAULT_MAX_RPM;
  configureTach(dial, redZone, maxRpm, dialLabels, true);
}

static void render(const OutGauge::Data& d, uint32_t nowMs) {
  char text[12];

  if (d.rpm > maxRpm) {
    maxRpm = d.rpm;
    configureTach(dial, redZone, maxRpm, dialLabels, true);
  }
  if ((int)d.rpm != shownRpm) {
    shownRpm = (int)d.rpm;
    lv_scale_set_line_needle_value(dial, needle, 23, shownRpm);
  }

  // LED : une de plus par palier de regime ; toutes clignotent quand le jeu demande de changer de rapport
  bool shift = d.lights & OutGauge::LIGHT_SHIFT;
  bool blinkOff = shift && (nowMs / 60) % 2;
  for (int i = 0; i < LED_COUNT; i++) {
    bool on = (shift || d.rpm >= maxRpm * (LED_FIRST + LED_STEP * i)) && !blinkOff;
    setFill(leds[i], !on ? OFF : i < 3 ? GREEN : i < 6 ? AMBER : RED);
  }

  snprintf(text, sizeof(text), "%d", (int)(Units::speed(d.speedKmh) + 0.5f));
  setText(speed, text);

  gearText(d.gear, text, sizeof(text));
  if (strcmp(lv_label_get_text(gear), text) != 0) {
    lv_obj_set_style_text_font(gear, strlen(text) > 1 ? &fontGearSmall : &fontGear, 0);  // camions
    lv_label_set_text(gear, text);
  }
  setTextColor(gear, d.gear < 0 ? RED : d.gear == 0 ? GREEN : AMBER);

  if (d.hasTurbo) snprintf(text, sizeof(text), "%.1f %s", Units::pressure(d.turboBar), Units::pressureUnit());
  else text[0] = 0;
  setText(turbo, text);

  updateMiniGauge(fuel, d.fuel, AMBER, d.fuel < FUEL_LOW);
  updateMiniGauge(water, (d.waterTemp - 40) / 90, CYAN, d.waterTemp >= WATER_HOT);
  updateMiniGauge(oil, (d.oilTemp - 40) / 110, GREEN, d.oilTemp >= OIL_HOT);

  setTextColor(signalLeft, d.lights & OutGauge::LIGHT_SIGNAL_L ? GREEN : OFF);
  setTextColor(signalRight, d.lights & OutGauge::LIGHT_SIGNAL_R ? GREEN : OFF);
  setTextColor(handbrake, d.lights & OutGauge::LIGHT_HANDBRAKE ? RED : OFF);
  setTextColor(fullBeam, d.lights & OutGauge::LIGHT_FULLBEAM ? BLUE : OFF);
  setTextColor(lampAbs, d.lights & OutGauge::LIGHT_ABS ? AMBER : OFF);
  setTextColor(lampTc, d.lights & OutGauge::LIGHT_TC ? AMBER : OFF);
  setTextColor(lampBattery, d.lights & OutGauge::LIGHT_BATTERY ? RED : OFF);
  setTextColor(lampOil, d.lights & OutGauge::LIGHT_OIL ? RED : OFF);
}

}  // namespace Sport

const Layout SPORT = {"sport", {"Sport", "Sport"}, Sport::build, Sport::render, Sport::reset};

}  // namespace Dashboard
