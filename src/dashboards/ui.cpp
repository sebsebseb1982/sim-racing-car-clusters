#include <Adafruit_GFX.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/TomThumb.h>
#include <limits.h>
#include <lvgl_private.h>  // zone en cours de dessin (lv_layer_t)
#include <stdio.h>
#include <string.h>
#include "ui.h"

namespace Dashboard {
namespace Ui {

bool night = false;

// ---- Polices Adafruit GFX utilisees par LVGL ----

static bool glyphInfo(const lv_font_t* font, lv_font_glyph_dsc_t* out, uint32_t letter, uint32_t) {
  const GFXfont* gfx = (const GFXfont*)font->dsc;
  if (letter < gfx->first || letter > gfx->last) return false;
  const GFXglyph& g = gfx->glyph[letter - gfx->first];
  out->adv_w = g.xAdvance;
  out->box_w = g.width;
  out->box_h = g.height;
  out->ofs_x = g.xOffset;
  out->ofs_y = -(g.yOffset + g.height);  // LVGL compte depuis la ligne de base, vers le haut
  out->stride = 0;
  out->format = LV_FONT_GLYPH_FORMAT_A8;
  out->is_placeholder = 0;
  out->gid.index = letter;
  return true;
}

static const void* glyphBitmap(lv_font_glyph_dsc_t* dsc, lv_draw_buf_t* buf) {
  const GFXfont* gfx = (const GFXfont*)dsc->resolved_font->dsc;
  const GFXglyph& g = gfx->glyph[dsc->gid.index - gfx->first];
  const uint8_t* bits = gfx->bitmap + g.bitmapOffset;
  uint32_t stride = lv_draw_buf_width_to_stride(g.width, LV_COLOR_FORMAT_A8);
  int bit = 0;  // les lignes se suivent sans alignement
  for (int y = 0; y < g.height; y++) {
    uint8_t* row = buf->data + y * stride;
    for (int x = 0; x < g.width; x++, bit++) row[x] = bits[bit >> 3] & (0x80 >> (bit & 7)) ? 255 : 0;
  }
  return buf;
}

static lv_font_t makeFont(const GFXfont& gfx, int height) {
  lv_font_t font = {};
  font.dsc = &gfx;
  font.get_glyph_dsc = glyphInfo;
  font.get_glyph_bitmap = glyphBitmap;
  font.line_height = height;  // hauteur des majuscules : pas de marge ni de jambage
  return font;
}

// Icones 8x7, un octet par ligne
static const uint8_t ICON_BITS[] = {
  0x10, 0x30, 0x7E, 0xFE, 0x7E, 0x30, 0x10,   // a : clignotant gauche
  0x10, 0x18, 0xFC, 0xFE, 0xFC, 0x18, 0x10,   // b : clignotant droit
  0x7C, 0xB2, 0xAA, 0xB2, 0xA2, 0xA2, 0x7C,   // c : frein a main
  0x0C, 0xEE, 0x0F, 0xEF, 0x0F, 0xEE, 0x0C,   // d : feux de route
  0x20, 0x30, 0x20, 0x30, 0x20, 0x70, 0x70,   // e : thermometre
  0xE0, 0xA8, 0xE4, 0xE4, 0xE8, 0xE0, 0xF0,   // f : pompe a essence
  0x66, 0xFF, 0xFF, 0xDF, 0x89, 0xDF, 0xFF,   // g : batterie (+ et - en creux)
  0x00, 0x01, 0x62, 0xFC, 0xBD, 0x78, 0x78};  // h : burette d'huile
static const GFXglyph ICON_GLYPHS[] = {{0, 8, 7, 8, 0, -7},  {7, 8, 7, 8, 0, -7},  {14, 8, 7, 8, 0, -7},
                                       {21, 8, 7, 8, 0, -7}, {28, 8, 7, 8, 0, -7}, {35, 8, 7, 8, 0, -7},
                                       {42, 8, 7, 8, 0, -7}, {49, 8, 7, 8, 0, -7}};
static const GFXfont ICONS = {(uint8_t*)ICON_BITS, (GFXglyph*)ICON_GLYPHS, 'a', 'h', 7};

// Chiffres 3x7, un octet par ligne
static const uint8_t TALL_BITS[] = {
  0xE0, 0xA0, 0xA0, 0xA0, 0xA0, 0xA0, 0xE0,   // 0
  0x40, 0xC0, 0x40, 0x40, 0x40, 0x40, 0xE0,   // 1
  0xE0, 0x20, 0x20, 0xE0, 0x80, 0x80, 0xE0,   // 2
  0xE0, 0x20, 0x20, 0x60, 0x20, 0x20, 0xE0,   // 3
  0xA0, 0xA0, 0xA0, 0xE0, 0x20, 0x20, 0x20,   // 4
  0xE0, 0x80, 0x80, 0xE0, 0x20, 0x20, 0xE0,   // 5
  0xE0, 0x80, 0x80, 0xE0, 0xA0, 0xA0, 0xE0,   // 6
  0xE0, 0x20, 0x20, 0x40, 0x40, 0x40, 0x40,   // 7
  0xE0, 0xA0, 0xA0, 0xE0, 0xA0, 0xA0, 0xE0,   // 8
  0xE0, 0xA0, 0xA0, 0xE0, 0x20, 0x20, 0xE0};  // 9
static const GFXglyph TALL_GLYPHS[] = {{0, 8, 7, 4, 0, -7}, {7, 8, 7, 4, 0, -7}, {14, 8, 7, 4, 0, -7}, {21, 8, 7, 4, 0, -7}, {28, 8, 7, 4, 0, -7},
                                       {35, 8, 7, 4, 0, -7}, {42, 8, 7, 4, 0, -7}, {49, 8, 7, 4, 0, -7}, {56, 8, 7, 4, 0, -7}, {63, 8, 7, 4, 0, -7}};
static const GFXfont TALL = {(uint8_t*)TALL_BITS, (GFXglyph*)TALL_GLYPHS, '0', '9', 7};

const lv_font_t fontTiny = makeFont(TomThumb, 5);
const lv_font_t fontTall = makeFont(TALL, 7);
const lv_font_t fontIcons = makeFont(ICONS, 7);
const lv_font_t fontSpeed = makeFont(FreeSansBold18pt7b, 25);
const lv_font_t fontGear = makeFont(FreeSansBold12pt7b, 17);
const lv_font_t fontGearSmall = makeFont(FreeSansBold9pt7b, 13);

// ---- Mises a jour ----

void setText(lv_obj_t* label, const char* text) {
  if (strcmp(lv_label_get_text(label), text) != 0) lv_label_set_text(label, text);
}

void setTextColor(lv_obj_t* label, uint32_t color) {
  lv_color_t c = lv_color_hex(color);
  if (!lv_color_eq(lv_obj_get_style_text_color(label, LV_PART_MAIN), c)) lv_obj_set_style_text_color(label, c, 0);
}

void setFill(lv_obj_t* obj, uint32_t color) {
  lv_color_t c = lv_color_hex(color);
  if (!lv_color_eq(lv_obj_get_style_bg_color(obj, LV_PART_MAIN), c)) lv_obj_set_style_bg_color(obj, c, 0);
}

// ---- Creation ----

lv_obj_t* makeText(int x, int y, int w, const lv_font_t& font, uint32_t color, lv_text_align_t align, const char* text) {
  lv_obj_t* label = lv_label_create(lv_screen_active());
  lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_CLIP);
  lv_obj_set_pos(label, x, y);
  lv_obj_set_size(label, w, font.line_height);
  lv_obj_set_style_text_font(label, &font, 0);
  lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
  lv_obj_set_style_text_align(label, align, 0);
  lv_label_set_text(label, text);
  return label;
}

lv_obj_t* makeDisc(int x, int y, int size, uint32_t fill, int border, uint32_t borderColor) {
  lv_obj_t* disc = lv_obj_create(lv_screen_active());
  lv_obj_set_pos(disc, x, y);
  lv_obj_set_size(disc, size, size);
  lv_obj_set_style_radius(disc, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(disc, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(disc, lv_color_hex(fill), 0);
  lv_obj_set_style_border_width(disc, border, 0);
  lv_obj_set_style_border_color(disc, lv_color_hex(borderColor), 0);
  return disc;
}

lv_obj_t* makeDot(int x, int y, int size, uint32_t color) { return makeDisc(x, y, size, color, 0, 0); }

lv_obj_t* makeLine(int width, uint32_t color) {
  lv_obj_t* line = lv_line_create(lv_screen_active());
  lv_obj_set_style_line_width(line, width, 0);
  lv_obj_set_style_line_color(line, lv_color_hex(color), 0);
  return line;
}

lv_obj_t* makeBox(int x, int y, int w, int h, uint32_t fill) {
  lv_obj_t* box = lv_obj_create(lv_screen_active());
  lv_obj_set_pos(box, x, y);
  lv_obj_set_size(box, w, h);
  lv_obj_set_style_radius(box, 2, 0);
  lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(box, lv_color_hex(fill), 0);
  return box;
}

lv_obj_t* makeScale(int x, int y, int size, int rotation, int sweep, int ticks, int majorEvery, int major, int minor,
                    uint32_t color) {
  lv_obj_t* s = lv_scale_create(lv_screen_active());
  lv_obj_set_pos(s, x, y);
  lv_obj_set_size(s, size, size);
  lv_scale_set_mode(s, LV_SCALE_MODE_ROUND_INNER);
  lv_scale_set_rotation(s, rotation);
  lv_scale_set_angle_range(s, sweep);
  lv_scale_set_total_tick_count(s, ticks);
  lv_scale_set_major_tick_every(s, majorEvery);
  lv_scale_set_label_show(s, false);
  lv_obj_set_style_arc_width(s, 0, LV_PART_MAIN);
  lv_obj_set_style_text_font(s, &fontTiny, LV_PART_INDICATOR);
  lv_obj_set_style_text_color(s, lv_color_hex(color), LV_PART_INDICATOR);
  lv_obj_set_style_length(s, major, LV_PART_INDICATOR);
  lv_obj_set_style_line_width(s, major >= 5 ? 2 : 1, LV_PART_INDICATOR);
  lv_obj_set_style_line_color(s, lv_color_hex(color), LV_PART_INDICATOR);
  lv_obj_set_style_length(s, minor, LV_PART_ITEMS);
  lv_obj_set_style_line_width(s, 1, LV_PART_ITEMS);
  lv_obj_set_style_line_color(s, lv_color_hex(color), LV_PART_ITEMS);
  return s;
}

// Les sections gardent un pointeur sur leur style : styles crees une fois par couleur, jamais liberes,
// partages par les reconstructions successives des tableaux
static lv_style_t* sectionStyle(uint32_t color, int arcWidth) {
  static const int MAX = 12;
  static struct {
    uint32_t color;
    int arcWidth;
    lv_style_t style;
  } cache[MAX];
  static int count = 0;
  for (int i = 0; i < count; i++) {
    if (cache[i].color == color && cache[i].arcWidth == arcWidth) return &cache[i].style;
  }
  if (count == MAX) return &cache[MAX - 1].style;  // ne doit pas arriver : augmenter MAX
  auto& entry = cache[count++];
  entry.color = color;
  entry.arcWidth = arcWidth;
  lv_style_init(&entry.style);
  lv_style_set_line_color(&entry.style, lv_color_hex(color));
  lv_style_set_text_color(&entry.style, lv_color_hex(color));
  lv_style_set_arc_color(&entry.style, lv_color_hex(color));
  lv_style_set_arc_width(&entry.style, arcWidth);
  return &entry.style;
}

lv_scale_section_t* addSection(lv_obj_t* scale, uint32_t color, int arcWidth, bool ticks) {
  lv_scale_section_t* section = lv_scale_add_section(scale);
  lv_style_t* style = sectionStyle(color, arcWidth);
  if (arcWidth > 0) lv_scale_set_section_style_main(scale, section, style);
  if (ticks) {
    lv_scale_set_section_style_indicator(scale, section, style);
    lv_scale_set_section_style_items(scale, section, style);
  }
  return section;
}

// La ligne n'occupe que le rectangle qui entoure le trait, deplace a chaque mouvement : seuls l'ancien
// et le nouveau rectangle sont redessines (LVGL y ajoute l'epaisseur du trait), pas tout le carre de
// rotation, souvent couvert de graduations et de chiffres couteux a redessiner.
// Mesure sur PC : 911, de 2643 a 424 px et de 94 a 33 us par image
void makeNeedle(Needle& needle, int cx, int cy, int length, int width, uint32_t color) {
  needle.line = makeLine(width, color);
  lv_obj_set_style_line_rounded(needle.line, true, 0);
  lv_obj_set_pos(needle.line, cx, cy);
  lv_obj_set_size(needle.line, 1, 1);
  needle.cx = cx;
  needle.cy = cy;
  needle.length = length;
  needle.angle = INT_MIN;  // le premier pointNeedle() place l'aiguille
  needle.points[0] = {0, 0};
  needle.points[1] = {0, 0};
}

void pointNeedle(Needle& needle, int angle) {
  angle %= 360;
  if (angle < 0) angle += 360;
  if (angle == needle.angle) return;
  needle.angle = angle;
  const int half = 1 << (LV_TRIGO_SHIFT - 1);  // arrondi au pixel le plus proche
  int ex = needle.cx + ((needle.length * lv_trigo_cos(angle) + half) >> LV_TRIGO_SHIFT);
  int ey = needle.cy + ((needle.length * lv_trigo_sin(angle) + half) >> LV_TRIGO_SHIFT);
  int x = LV_MIN(needle.cx, ex), y = LV_MIN(needle.cy, ey);
  lv_obj_set_pos(needle.line, x, y);
  lv_obj_set_size(needle.line, LV_ABS(ex - needle.cx) + 1, LV_ABS(ey - needle.cy) + 1);
  needle.points[0] = {needle.cx - x, needle.cy - y};
  needle.points[1] = {ex - x, ey - y};
  lv_line_set_points(needle.line, needle.points, 2);
}

int configureTach(lv_obj_t* dial, lv_scale_section_t* redZone, float maxRpm, TachLabels& labels, bool labelZero,
                  int labelEvery, int minTop, int labelFactor) {
  int top = (int)((maxRpm + 999) / 1000);
  if (top < minTop) top = minTop;
  int step = (top + 9) / 10;  // 10 grandes graduations au plus
  int majors = (top + step - 1) / step;
  top = majors * step;
  for (int i = 0; i <= majors; i++) {
    if ((i == 0 && !labelZero) || i % labelEvery) labels.text[i][0] = 0;
    else snprintf(labels.text[i], sizeof(labels.text[i]), "%d", i * step * labelFactor);
    labels.list[i] = labels.text[i];
  }
  labels.list[majors + 1] = nullptr;
  lv_scale_set_total_tick_count(dial, majors * 2 + 1);
  lv_scale_set_major_tick_every(dial, 2);
  lv_scale_set_range(dial, 0, top * 1000);
  lv_scale_set_text_src(dial, labels.list);
  lv_scale_set_section_range(dial, redZone, (int)(maxRpm * RED_ZONE), top * 1000);
  return top * 1000;
}

void gearText(int gear, char* text, size_t size) {
  if (gear < 0) snprintf(text, size, "R");
  else if (gear == 0) snprintf(text, size, "N");
  else snprintf(text, size, "%d", gear);
}

// ---- Segments ----

namespace Segments {

// 8 octets par segment : l'ecran tient sur un octet par coordonnee
struct Segment {
  uint8_t x1, y1, x2, y2;
  uint32_t color;
};
static const int MAX = 200;
static Segment segments[MAX];
static int used;
static lv_obj_t* canvas;  // l'objet qui les dessine, sur tout l'ecran

static lv_area_t areaOf(const Segment& s) { return {s.x1, s.y1, s.x2, s.y2}; }

static void draw(lv_event_t* e) {
  lv_layer_t* layer = lv_event_get_layer(e);
  lv_draw_rect_dsc_t dsc;
  lv_draw_rect_dsc_init(&dsc);
  dsc.bg_opa = LV_OPA_COVER;
  for (int i = 0; i < used; i++) {
    // Chaque rectangle cree une tache de dessin : on saute ceux hors de la zone redessinee
    lv_area_t area = areaOf(segments[i]);
    if (!lv_area_is_on(&area, &layer->_clip_area)) continue;
    dsc.bg_color = lv_color_hex(segments[i].color);
    lv_draw_rect(layer, &dsc, &area);
  }
}

void begin() {
  used = 0;
  canvas = lv_obj_create(lv_screen_active());
  lv_obj_set_pos(canvas, 0, 0);
  lv_obj_set_size(canvas, lv_pct(100), lv_pct(100));
  lv_obj_add_event_cb(canvas, draw, LV_EVENT_DRAW_MAIN, nullptr);
}

int add(int x, int y, int w, int h, uint32_t color) {
  if (used == MAX) return MAX - 1;  // ne doit pas arriver : augmenter MAX
  segments[used] = {(uint8_t)x, (uint8_t)y, (uint8_t)(x + w - 1), (uint8_t)(y + h - 1), color};
  return used++;
}

void set(int i, uint32_t color) {
  if (segments[i].color == color) return;
  segments[i].color = color;
  lv_area_t area = areaOf(segments[i]);
  lv_obj_invalidate_area(canvas, &area);
}

int count() { return used; }

int addDigit(int x, int y, int w, int h, int stroke, uint32_t ghost) {
  const int half = (h - 3 * stroke) / 2;
  int first = add(x + stroke, y, w - 2 * stroke, stroke, ghost);    // a
  add(x + w - stroke, y + stroke, stroke, half, ghost);             // b
  add(x + w - stroke, y + 2 * stroke + half, stroke, half, ghost);  // c
  add(x + stroke, y + h - stroke, w - 2 * stroke, stroke, ghost);   // d
  add(x, y + 2 * stroke + half, stroke, half, ghost);               // e
  add(x, y + stroke, stroke, half, ghost);                          // f
  add(x + stroke, y + stroke + half, w - 2 * stroke, stroke, ghost);  // g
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

void showDigit(int first, char c, uint32_t on, uint32_t ghost) {
  uint8_t bits = sevenSegments(c);
  for (int s = 0; s < 7; s++) set(first + s, bits & (1 << s) ? on : ghost);
}

}  // namespace Segments

}  // namespace Ui
}  // namespace Dashboard
