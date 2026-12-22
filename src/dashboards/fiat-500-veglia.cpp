#include <math.h>
#include <stdio.h>
#include "ui.h"

// Tableau inspire du compteur Veglia de la Fiat 500 : volontairement simple, pour les voitures anciennes.
// Un seul compteur rond au centre des deux dalles : anneau bleu nuit cercle de chrome avec les chiffres
// creme de 0 a 120 km/h (ou 0 a 80 mph), fond creme et graduations noires, aiguille et moyeu rouges, compteur
// trois reperes rouges (I, II et III sur la voiture : la vitesse maximale de chaque rapport), compteur
// kilometrique a tambours (distance parcourue depuis le debut de la partie, dixiemes sur fond rouge).
// En bas de l'anneau, les quatre voyants de la 500 : feux, generateur (batterie), essence (reserve), huile.
// Clignotants de chaque cote. Ni compte-tours, ni rapport, ni jauges.
namespace Dashboard {
namespace Fiat500 {
using namespace Ui;

static const uint32_t INK = 0x000000;    // graduations et texte sur le fond creme
static const uint32_t NEEDLE = 0xFF3020;
static const uint32_t ODO_BG = 0x000000;
static const uint32_t LAMP_OFF = 0x101418;

// Couleurs de jour et de nuit : la nuit, une simple ampoule eclaire le cadran d'une lueur jaune chaud
static uint32_t drumText() { return dayNight(WHITE, 0xFFC060); }  // chiffres du compteur kilometrique
static uint32_t ring() { return dayNight(0x202C3C, 0x080808); }  // anneau bleu nuit
static uint32_t chrome() { return dayNight(0xA0A0A0, 0x302818); }
static uint32_t cream() { return dayNight(0xE0D4A8, 0xC07818); }
static uint32_t digits() { return dayNight(0xFFF8E0, 0xE09830); }  // chiffres de l'anneau, presque blancs
static uint32_t odoTenthBg() { return dayNight(0xA01818, 0x801000); }

static const int CX = 64, CY = 32;          // centre du compteur, a cheval sur les deux dalles
static const int SIZE = 64, FACE = 36;      // diametres de l'anneau et du fond creme
static const int START = 159, SWEEP = 222;  // symetrique : 0 a 8 h 20, 120 a 3 h 40 ; voyants dans le bas
static int speedMax;  // km/h ou mph, selon les unites
static const int LAMP_RADIUS = 26, LAMP_SIZE = 4;
static const int GEAR_MARK_RADIUS = 16;

static const float OIL_HOT = 130;
static const float FUEL_LOW = 0.1f;

static Needle needle;
static float tripKm = 0;
static uint32_t lastMs = 0;
static lv_obj_t *odoText, *odoTenth;
static lv_obj_t *lampLights, *lampGenerator, *lampFuel, *lampOil;
static lv_obj_t *signalLeft, *signalRight;

static lv_obj_t* makeLamp(int angle) {
  int x = CX + (LAMP_RADIUS * lv_trigo_cos(angle) >> LV_TRIGO_SHIFT);
  int y = CY + (LAMP_RADIUS * lv_trigo_sin(angle) >> LV_TRIGO_SHIFT);
  return makeDot(x - LAMP_SIZE / 2, y - LAMP_SIZE / 2, LAMP_SIZE, LAMP_OFF);
}

static void build() {
  static const char* LABELS[] = {"0", "20", "40", "60", "80", "100", "120", nullptr};
  static const char* LABELS_MPH[] = {"0", "20", "40", "60", "80", nullptr};
  bool mph = Units::imperial();
  speedMax = mph ? 80 : 120;

  makeDisc(CX - SIZE / 2, CY - SIZE / 2, SIZE, ring(), 1, chrome());
  makeDisc(CX - FACE / 2, CY - FACE / 2, FACE, cream(), 0, 0);

  // Graduations noires au bord du fond creme, une tous les 10 km/h ou 10 mph
  makeScale(CX - FACE / 2, CY - FACE / 2, FACE, START, SWEEP, mph ? 9 : 13, 2, 4, 2, INK);

  // Chiffres creme sur l'anneau : echelle sans graduations visibles
  lv_obj_t* labels = makeScale(CX - SIZE / 2, CY - SIZE / 2, SIZE, START, SWEEP, mph ? 5 : 7, 1, 0, 0, digits());
  lv_obj_set_style_line_opa(labels, LV_OPA_TRANSP, LV_PART_INDICATOR);
  lv_obj_set_style_line_opa(labels, LV_OPA_TRANSP, LV_PART_ITEMS);
  lv_obj_set_style_pad_radial(labels, -7, LV_PART_INDICATOR);  // centre des chiffres a 26 px du centre
  lv_obj_set_style_text_font(labels, &fontTall, LV_PART_INDICATOR);  // hauts et etroits, comme sur la voiture
  lv_scale_set_range(labels, 0, speedMax);
  lv_scale_set_text_src(labels, mph ? LABELS_MPH : LABELS);
  lv_scale_set_label_show(labels, true);

  // Reperes de changement de rapport, au bord du fond creme
  static const int GEAR_MARKS[] = {195, 220, 320};  // degres
  for (int angle : GEAR_MARKS) {
    makeDot(CX - 1 + (GEAR_MARK_RADIUS * lv_trigo_cos(angle) >> LV_TRIGO_SHIFT),
            CY - 1 + (GEAR_MARK_RADIUS * lv_trigo_sin(angle) >> LV_TRIGO_SHIFT), 3, NEEDLE);
  }

  // Compteur kilometrique : quatre tambours blancs et les dixiemes sur fond rouge
  makeBox(CX - 11, 20, 22, 7, ODO_BG);
  makeBox(CX + 6, 20, 5, 7, odoTenthBg());
  odoText = makeText(CX - 10, 21, 16, fontTiny, drumText(), LV_TEXT_ALIGN_LEFT, "0000");
  odoTenth = makeText(CX + 7, 21, 4, fontTiny, drumText(), LV_TEXT_ALIGN_LEFT, "0");
  makeText(CX - 8, 40, 16, fontTiny, INK, LV_TEXT_ALIGN_CENTER, Units::speedUnit());

  // Voyants, de gauche a droite comme sur la 500 : feux, generateur, essence, huile
  lampLights = makeLamp(140);
  lampGenerator = makeLamp(107);
  lampFuel = makeLamp(73);
  lampOil = makeLamp(40);

  makeNeedle(needle, CX, CY, FACE / 2, 2, NEEDLE);
  makeDot(CX - 3, CY - 3, 7, NEEDLE);  // moyeu

  signalLeft = makeText(12, 28, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "a");
  signalRight = makeText(108, 28, 8, fontIcons, OFF, LV_TEXT_ALIGN_LEFT, "b");
}

static void reset() {
  tripKm = 0;
  lastMs = 0;
}

static void render(const OutGauge::Data& d, uint32_t nowMs) {
  char text[8];

  float speed = Units::speed(d.speedKmh);
  if (speed < 0) speed = 0;
  if (speed > speedMax) speed = speedMax;  // bute en fin d'echelle
  pointNeedle(needle, START + (int)(SWEEP * speed / speedMax));

  if (lastMs != 0 && nowMs - lastMs < 1000) tripKm += d.speedKmh * (nowMs - lastMs) / 3600000.0f;
  lastMs = nowMs;
  int tenths = (int)(Units::distance(tripKm) * 10) % 100000;
  snprintf(text, sizeof(text), "%04d", tenths / 10);
  setText(odoText, text);
  snprintf(text, sizeof(text), "%d", tenths % 10);
  setText(odoTenth, text);

  setFill(lampLights, d.lights & OutGauge::LIGHT_FULLBEAM ? BLUE : LAMP_OFF);
  setFill(lampGenerator, d.lights & OutGauge::LIGHT_BATTERY ? RED : LAMP_OFF);
  setFill(lampFuel, d.fuel < FUEL_LOW ? AMBER : LAMP_OFF);
  setFill(lampOil, (d.lights & OutGauge::LIGHT_OIL) || d.oilTemp >= OIL_HOT ? RED : LAMP_OFF);

  setTextColor(signalLeft, d.lights & OutGauge::LIGHT_SIGNAL_L ? GREEN : OFF);
  setTextColor(signalRight, d.lights & OutGauge::LIGHT_SIGNAL_R ? GREEN : OFF);
}

}  // namespace Fiat500

const Layout FIAT_500 = {"fiat-500-veglia", {"Fiat 500 (Veglia)", "Fiat 500 (Veglia)"}, Fiat500::build, Fiat500::render, Fiat500::reset, true};

}  // namespace Dashboard
