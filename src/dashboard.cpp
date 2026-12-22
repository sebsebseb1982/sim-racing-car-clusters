#include <Arduino.h>
#include <Preferences.h>
#include <lvgl.h>
#include "dashboard.h"
#include "dashboards/ui.h"
#include "display.h"

namespace Dashboard {

static const char* PREFS_NAMESPACE = "dashboard";
static const char* PREFS_KEY = "layout";

static lv_display_t* screen = nullptr;
static int active = 0;

static void flush(lv_display_t* disp, const lv_area_t* area, uint8_t* pixels) {
  const uint16_t* p = (const uint16_t*)pixels;
  for (int y = area->y1; y <= area->y2; y++) {
    for (int x = area->x1; x <= area->x2; x++, p++) {
      display->drawPixelRGB888(x, y, (*p >> 8) & 0xF8, (*p >> 3) & 0xFC, (*p << 3) & 0xF8);
    }
  }
  lv_display_flush_ready(disp);
}

static int findLayout(const char* id) {
  for (int i = 0; i < LAYOUT_COUNT; i++) {
    if (strcmp(LAYOUTS[i]->id, id) == 0) return i;
  }
  return -1;
}

static void build(int index) {
  lv_obj_clean(lv_screen_active());  // detruit les objets du tableau precedent
  active = index;
  LAYOUTS[active]->build();
  invalidate();
  Serial.printf("Tableau de bord : %s\n", I18n::tr(LAYOUTS[active]->name));
}

void begin() {
  static uint32_t buffer[SCREEN_WIDTH * 16 / 2];  // un quart de l'image, 2 octets par pixel
  lv_init();
  screen = lv_display_create(SCREEN_WIDTH, SCREEN_HEIGHT);
  lv_display_set_flush_cb(screen, flush);
  lv_display_set_buffers(screen, buffer, nullptr, sizeof(buffer), LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_obj_set_style_bg_color(lv_screen_active(), lv_color_black(), 0);
  lv_obj_set_style_bg_opa(lv_screen_active(), LV_OPA_COVER, 0);

  Preferences prefs;
  prefs.begin(PREFS_NAMESPACE, true);
  String saved = prefs.getString(PREFS_KEY, "");
  prefs.end();
  int index = findLayout(saved.c_str());
  build(index < 0 ? 0 : index);
}

void render(const OutGauge::Data& data, uint32_t nowMs) {
  // Phares allumes ou eteints : le tableau est recree avec ses autres couleurs (compteurs de trajet et
  // regime maximal sont conserves)
  bool night = OutGauge::headlightsOn(data.lights);
  if (night != Ui::night) {
    Ui::night = night;
    if (LAYOUTS[active]->nightMode) build(active);
  }
  LAYOUTS[active]->render(data, nowMs);
  lv_refr_now(screen);
}

void invalidate() { lv_obj_invalidate(lv_screen_active()); }

void reset() { LAYOUTS[active]->reset(); }

int count() { return LAYOUT_COUNT; }

const char* id(int index) { return LAYOUTS[index]->id; }

const char* name(int index) { return I18n::tr(LAYOUTS[index]->name); }

int current() { return active; }

void rebuild() { build(active); }

void select(int index) {
  if (index < 0 || index >= LAYOUT_COUNT || index == active) return;
  build(index);
  // La flash s'use a l'ecriture : seulement quand le choix change
  Preferences prefs;
  prefs.begin(PREFS_NAMESPACE, false);
  prefs.putString(PREFS_KEY, LAYOUTS[index]->id);
  prefs.end();
}

}  // namespace Dashboard
