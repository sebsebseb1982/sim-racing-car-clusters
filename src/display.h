#pragma once
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>

// Dalles 64x64 chainees cote a cote : l'image couvre toute la chaine
#define PANEL_WIDTH 64
#define PANEL_CHAIN 2
#define SCREEN_WIDTH (PANEL_WIDTH * PANEL_CHAIN)
#define SCREEN_HEIGHT 64

extern MatrixPanel_I2S_DMA* display;

// Affiche aussitot deux lignes de texte centrees (demarrage, attente du jeu, mise a jour)
void showMessage(const char* line1, const char* line2);

// Luminosite des dalles, 1-255 ; enregistree en memoire flash (NVS) si save, sinon seulement appliquee
uint8_t brightness();
void setBrightness(uint8_t value, bool save);
