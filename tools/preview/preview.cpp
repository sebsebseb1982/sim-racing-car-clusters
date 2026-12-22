// Aperçu des tableaux de bord sur PC : le code des cadrans (src/dashboards) est compile tel quel avec
// LVGL, recoit des donnees de conduite fixes, et chaque image 128x64 est enregistree en PPM.
//   preview <dossier de sortie> [--lang fr] [--units imperial] [--night] [id...]  ->  <id>.ppm pour chaque tableau
//   (ou seulement ceux nommes), avec les textes de la langue choisie (anglais par defaut) et dans les unites
//   choisies (metriques par defaut). --night : phares allumes, seulement les tableaux qui ont un eclairage de
//   nuit (Layout::nightMode)
#include <stdio.h>
#include <string.h>
#include <lvgl.h>
#include "../../src/dashboards/ui.h"

using namespace Dashboard;

static const int WIDTH = 128, HEIGHT = 64;

static uint8_t image[HEIGHT][WIDTH][3];
static uint32_t tickMs = 0;

static uint32_t getTick() { return tickMs; }

// Meme conversion que sur la carte (dashboard.cpp) : RGB565 -> RGB888
static void flush(lv_display_t* disp, const lv_area_t* area, uint8_t* pixels) {
  const uint16_t* p = (const uint16_t*)pixels;
  for (int y = area->y1; y <= area->y2; y++) {
    for (int x = area->x1; x <= area->x2; x++, p++) {
      image[y][x][0] = (*p >> 8) & 0xF8;
      image[y][x][1] = (*p >> 3) & 0xFC;
      image[y][x][2] = (*p << 3) & 0xF8;
    }
  }
  lv_display_flush_ready(disp);
}

// En route : 3e a 5600 tr/min, turbo en charge, huile encore tiede, clignotant gauche
// (et feux de route de nuit)
static OutGauge::Data drivingData(bool night) {
  OutGauge::Data d = {};
  d.gear = 3;
  d.speedKmh = 112;
  d.rpm = 5600;
  d.hasTurbo = true;
  d.turboBar = 0.8f;
  d.waterTemp = 92;
  d.oilTemp = 72;
  d.fuel = 0.62f;
  d.throttle = 0.8f;
  d.lights = OutGauge::LIGHT_SIGNAL_L | OutGauge::LIGHT_TC;
  if (night) d.lights |= OutGauge::LIGHT_FULLBEAM;
  return d;
}

static bool savePpm(const char* path) {
  FILE* f = fopen(path, "wb");
  if (!f) return false;
  fprintf(f, "P6\n%d %d\n255\n", WIDTH, HEIGHT);
  fwrite(image, 1, sizeof(image), f);
  fclose(f);
  return true;
}

static bool wanted(const Layout* layout, char** ids, int idCount) {
  if (idCount == 0) return true;
  for (int i = 0; i < idCount; i++) {
    if (strcmp(ids[i], layout->id) == 0) return true;
  }
  return false;
}

int main(int argc, char** argv) {
  const char* outDir = argc > 1 ? argv[1] : ".";
  char* ids[64];
  int idCount = 0;
  bool night = false;
  for (int i = 2; i < argc; i++) {
    if (strcmp(argv[i], "--lang") == 0) {
      if (i + 1 >= argc || !I18n::parse(argv[i + 1], I18n::language)) {
        fprintf(stderr, "--lang : en ou fr\n");
        return 2;
      }
      i++;
      continue;
    }
    if (strcmp(argv[i], "--units") == 0) {
      if (i + 1 >= argc || !Units::parse(argv[i + 1], Units::system)) {
        fprintf(stderr, "--units : metric ou imperial\n");
        return 2;
      }
      i++;
      continue;
    }
    if (strcmp(argv[i], "--night") == 0) {
      night = true;
      continue;
    }
    bool known = false;
    for (const Layout* layout : LAYOUTS) known = known || strcmp(argv[i], layout->id) == 0;
    if (!known) {
      fprintf(stderr, "Tableau inconnu : %s. Identifiants :", argv[i]);
      for (const Layout* layout : LAYOUTS) fprintf(stderr, " %s", layout->id);
      fprintf(stderr, "\n");
      return 2;
    }
    if (idCount < 64) ids[idCount++] = argv[i];
  }

  lv_init();
  lv_tick_set_cb(getTick);
  static uint32_t buffer[WIDTH * HEIGHT / 2];  // image entiere, 2 octets par pixel
  lv_display_t* disp = lv_display_create(WIDTH, HEIGHT);
  lv_display_set_flush_cb(disp, flush);
  lv_display_set_buffers(disp, buffer, nullptr, sizeof(buffer), LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_obj_set_style_bg_color(lv_screen_active(), lv_color_black(), 0);
  lv_obj_set_style_bg_opa(lv_screen_active(), LV_OPA_COVER, 0);

  OutGauge::Data data = drivingData(night);
  Ui::night = OutGauge::headlightsOn(data.lights);  // comme dashboard.cpp
  for (const Layout* layout : LAYOUTS) {
    if (!wanted(layout, ids, idCount) || (night && !layout->nightMode)) continue;
    lv_obj_clean(lv_screen_active());
    layout->build();
    // Quelques minutes de route a 0,9 s d'intervalle : les compteurs de trajet (Digifiz, C4) avancent
    for (int i = 0; i < 200; i++) {
      tickMs += 900;
      layout->render(data, tickMs);
    }
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(disp);

    char path[512];
    snprintf(path, sizeof(path), "%s/%s.ppm", outDir, layout->id);
    if (!savePpm(path)) {
      fprintf(stderr, "Ecriture impossible : %s\n", path);
      return 1;
    }
    printf("%s\n", path);
  }
  return 0;
}
