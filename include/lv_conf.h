// LVGL verifie ce nom de garde : ne pas le remplacer par #pragma once
#ifndef LV_CONF_H
#define LV_CONF_H

// Reglages de LVGL : uniquement ce qui differe des valeurs par defaut.
// Il reste environ 60 Ko de RAM apres l'ecran et le WiFi, d'ou cette configuration reduite

#define LV_COLOR_FORMAT_DEFAULT LV_COLOR_FORMAT_RGB565

// Memoire prise a la demande sur le tas, au lieu d'une reserve fixe de 64 Ko
#define LV_USE_STDLIB_MALLOC LV_STDLIB_CLIB
#define LV_USE_STDLIB_STRING LV_STDLIB_CLIB
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_CLIB
#define LV_DRAW_LAYER_SIMPLE_BUF_SIZE 4096

// Pas de theme : chaque objet est dessine explicitement dans dashboard.cpp
#define LV_USE_THEME_DEFAULT 0
#define LV_USE_THEME_SIMPLE 0
#define LV_USE_THEME_MONO 0

// Les polices utilisees sont celles d'Adafruit GFX (dashboard.cpp)
#define LV_FONT_MONTSERRAT_14 0
#define LV_FONT_UNSCII_8 1
#define LV_FONT_DEFAULT &lv_font_unscii_8

#define LV_BUILD_EXAMPLES 0
#define LV_BUILD_DEMOS 0

#endif
