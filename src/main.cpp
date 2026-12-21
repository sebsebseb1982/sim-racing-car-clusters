#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include "wifi-ota.h"
#include "display.h"
#include "outgauge.h"
#include "dashboard.h"
#include "i18n.h"
#include "units.h"
#include "clock.h"
#include "web.h"

static const uint32_t WIFI_TIMEOUT_MS = 15000;  // attente max du WiFi au demarrage
static const uint32_t IP_MS = 3000;       // duree d'affichage de l'adresse IP au demarrage
static const uint32_t DATA_TIMEOUT_MS = 3000;   // sans donnees du jeu depuis ce delai : ecran d'attente
static const uint32_t WAIT_REFRESH_MS = 1000;   // mise a jour de l'ecran d'attente
static const uint32_t PREVIEW_MS = 5000;  // tableau choisi sur le web hors partie : apercu puis attente
static const uint8_t DEFAULT_BRIGHTNESS = 40;  // 0-255, avant tout reglage depuis la page web
static const char* PREFS_NAMESPACE = "display";
static const char* PREFS_BRIGHTNESS = "brightness";

// RAM utilisable par le WiFi et LVGL. ESP.getFreeHeap() compte en plus des dizaines de Ko d'IRAM
// inutilisables pour des donnees ordinaires, et laisse croire qu'il reste de la place
static void logMemory(const char* when) {
  Serial.printf("RAM libre (%s) : %u octets, plus grand bloc : %u, minimum : %u\n", when,
                heap_caps_get_free_size(MALLOC_CAP_8BIT), heap_caps_get_largest_free_block(MALLOC_CAP_8BIT),
                heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT));
}

// LVGL dessine depuis la boucle principale : 8 Ko de pile par defaut, trop juste
SET_LOOP_TASK_STACK_SIZE(12 * 1024);

MatrixPanel_I2S_DMA* display = nullptr;

// Apres flipDMABuffer(), l'ancien tampon avant reste affiche jusqu'a la fin du balayage en cours :
// on attend une periode de rafraichissement complete avant d'y ecrire la nouvelle image
static uint32_t refreshPeriodUs = 0;
static uint32_t lastFlipUs = 0;

static bool messageShown = false;  // un message recouvre le tableau de bord
static uint8_t currentBrightness = DEFAULT_BRIGHTNESS;

uint8_t brightness() { return currentBrightness; }

// La bibliotheque reecrit aussitot les bits OE des tampons DMA : rien a redessiner
void setBrightness(uint8_t value, bool save) {
  if (value < 1) value = 1;  // 0 eteindrait les dalles
  if (value != currentBrightness) {
    currentBrightness = value;
    display->setBrightness8(value);
  }
  if (!save) return;
  // La flash s'use a l'ecriture : seulement si la valeur enregistree change
  Preferences prefs;
  prefs.begin(PREFS_NAMESPACE, false);
  if (prefs.getUChar(PREFS_BRIGHTNESS, DEFAULT_BRIGHTNESS) != value) prefs.putUChar(PREFS_BRIGHTNESS, value);
  prefs.end();
}

static void printCentered(const char* text, int y) {
  int16_t x1, y1;
  uint16_t w, h;
  display->getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
  display->setCursor((SCREEN_WIDTH - (int)w) / 2, y);
  display->print(text);
}

void showMessage(const char* line1, const char* line2) {
  while (micros() - lastFlipUs < refreshPeriodUs) {}
  display->clearScreen();
  display->setTextWrap(false);
  display->setTextSize(1);
  display->setTextColor(display->color565(255, 255, 255));
  printCentered(line1, 20);
  printCentered(line2, 36);
  display->flipDMABuffer();
  lastFlipUs = micros();
  messageShown = true;
}

void setup() {
  Serial.begin(115200);

  HUB75_I2S_CFG mxconfig(PANEL_WIDTH, SCREEN_HEIGHT, PANEL_CHAIN);
  mxconfig.gpio.e = 32;
  mxconfig.clkphase = false;
  mxconfig.driver = HUB75_I2S_CFG::FM6126A;
  mxconfig.i2sspeed = HUB75_I2S_CFG::HZ_20M;
  // Simple tampon : LVGL ne reecrit que les zones modifiees, et le double tampon (60 Ko de plus)
  // ne laisse pas assez de RAM au WiFi
  mxconfig.double_buff = false;

  display = new MatrixPanel_I2S_DMA(mxconfig);
  if (!display->begin()) {
    // Sans ce test, la bibliotheque plante au premier dessin et la carte redemarre en boucle
    Serial.printf("Ecran : memoire insuffisante (RAM libre : %u octets)\n", ESP.getFreeHeap());
    while (true) delay(1000);
  }
  logMemory("ecran");
  // Pas de capteur de luminosite : reglage manuel sur la page web, garde en flash
  Preferences prefs;
  prefs.begin(PREFS_NAMESPACE, true);
  currentBrightness = prefs.getUChar(PREFS_BRIGHTNESS, DEFAULT_BRIGHTNESS);
  prefs.end();
  if (currentBrightness < 1) currentBrightness = DEFAULT_BRIGHTNESS;
  display->setBrightness8(currentBrightness);
  display->clearScreen();
  display->flipDMABuffer();
  display->clearScreen();
  lastFlipUs = micros();

  int hz = display->calculated_refresh_rate > 0 ? display->calculated_refresh_rate : 60;
  refreshPeriodUs = 1000000 / hz + 1000000 / hz / 8;  // +12 % de marge
  Serial.printf("Rafraichissement dalle : %d Hz\n", hz);

  I18n::load();
  Units::load();
  Clock::load();
  // Police par defaut d'Adafruit GFX : pas d'accents, 21 caracteres au plus sur 128 px
  showMessage(I18n::tr("Connecting", "Connexion"), "WiFi...");
  if (WifiOta::setup(WIFI_TIMEOUT_MS)) {
    String ip = WiFi.localIP().toString();
    showMessage(I18n::tr("IP address", "Adresse IP"), ip.c_str());
    delay(IP_MS);
    // Interface web : choix du tableau de bord
    String url = "http://" + ip;
    showMessage(I18n::tr("Web interface", "Interface web"), url.length() <= 21 ? url.c_str() : (ip + ":80").c_str());
  } else {
    showMessage("WiFi", I18n::tr("unavailable", "indisponible"));
  }
  delay(IP_MS);
  Dashboard::begin();
  OutGauge::begin();
  Web::begin();

  // Ecran noir : les deux tampons sont effaces
  display->clearScreen();
  display->flipDMABuffer();
  lastFlipUs = micros();
  while (micros() - lastFlipUs < refreshPeriodUs) {}
  display->clearScreen();

  logMemory("demarrage");
}

// Rappelle l'adresse a saisir dans les options de BeamNG ; redessine seulement si le texte change
// (force apres un changement de langue : il passe par l'apercu du tableau de bord)
static void showWaiting(bool force) {
  static char shown[24] = "";
  char address[24] = "";
  bool connected = WiFi.status() == WL_CONNECTED;
  if (connected) snprintf(address, sizeof(address), "%s:%u", WiFi.localIP().toString().c_str(), OutGauge::PORT);
  if (!force && strcmp(shown, address) == 0) return;
  strcpy(shown, address);
  if (connected) showMessage(I18n::tr("Waiting for BeamNG", "Attente BeamNG"), address);
  else showMessage("WiFi", I18n::tr("unavailable", "indisponible"));
}

static void drawDashboard(const OutGauge::Data& data, uint32_t nowMs) {
  if (messageShown) Dashboard::invalidate();
  messageShown = false;
  Dashboard::render(data, nowMs);
}

// Valeurs plausibles moteur arrete, pour l'apercu d'un tableau choisi hors partie
static OutGauge::Data previewData() {
  OutGauge::Data d = {};
  d.waterTemp = 90;
  d.oilTemp = 95;
  d.fuel = 0.6f;
  return d;
}

void loop() {
  static OutGauge::Data data;
  static bool live = false;       // tableau de bord affiche avec les donnees du jeu
  static bool preview = false;    // tableau de bord affiche sans donnees, apres un choix sur le web
                                  // (tableau ou langue)
  static uint32_t lastDraw = 0;   // derniere image, tableau de bord ou attente

  WifiOta::loop();
  bool changed = Web::loop();  // le nouveau tableau est deja cree, il reste a le dessiner

  if (OutGauge::poll(data)) {
    live = true;
    preview = false;
    lastDraw = millis();
    drawDashboard(data, lastDraw);
  } else if (changed && !live) {
    preview = true;
    lastDraw = millis();
    drawDashboard(previewData(), lastDraw);
  } else if (millis() - lastDraw >= (live ? DATA_TIMEOUT_MS : preview ? PREVIEW_MS : WAIT_REFRESH_MS)) {
    if (live) {
      Dashboard::reset();
      logMemory("fin des donnees");
      Serial.printf("Pile libre au minimum : %u octets\n", uxTaskGetStackHighWaterMark(nullptr));
    }
    static bool first = true;
    showWaiting(live || preview || first);
    first = live = preview = false;
    lastDraw = millis();
  }
  delay(1);
}
