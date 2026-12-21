#include <Arduino.h>
#include <Preferences.h>
#include <time.h>
#include "clock.h"

namespace Clock {

static const char* PREFS_NAMESPACE = "clock";
static const char* PREFS_SERVER = "server";
static const char* PREFS_OFFSET = "offset";
static const char* PREFS_DST = "dst";

static const Settings DEFAULTS = {"fr.pool.ntp.org", 60, SUMMER_EUROPE};

const int16_t OFFSETS[] = {-720, -660, -600, -570, -540, -480, -420, -360, -300, -240, -210, -180, -120, -60, 0,
                           60,   120,  180,  210,  240,  270,  300,  330,  345,  360,  390,  420,  480,  525, 540,
                           570,  600,  630,  660,  720,  765,  780,  840};
const int OFFSET_COUNT = sizeof(OFFSETS) / sizeof(OFFSETS[0]);

static const char* const DST_CODES[SUMMER_COUNT] = {"none", "europe", "north-america", "australia"};

static Settings current = DEFAULTS;
static bool started = false;

// La pile SNTP garde le pointeur vers le nom du serveur, sans le copier : deux tampons utilises tour a tour,
// celui en service n'est jamais reecrit
static char serverBuffers[2][SERVER_SIZE];
static int serverInUse = 0;

const char* dstCode(Dst dst) { return dst < SUMMER_COUNT ? DST_CODES[dst] : DST_CODES[SUMMER_NONE]; }

bool parseDst(const char* code, Dst& dst) {
  for (int i = 0; i < SUMMER_COUNT; i++) {
    if (strcmp(code, DST_CODES[i]) == 0) {
      dst = (Dst)i;
      return true;
    }
  }
  return false;
}

bool validServer(const char* server) {
  size_t length = strlen(server);
  if (length == 0 || length >= SERVER_SIZE) return false;
  for (size_t i = 0; i < length; i++) {
    char c = server[i];
    if (!isalnum((unsigned char)c) && c != '.' && c != '-') return false;
  }
  return true;
}

bool validOffset(int minutes) {
  for (int i = 0; i < OFFSET_COUNT; i++) {
    if (OFFSETS[i] == minutes) return true;
  }
  return false;
}

// Decalage au format POSIX : signe inverse (a l'ouest de Greenwich = positif), heures[:minutes]
static int formatOffset(char* out, size_t size, int minutes) {
  int west = -minutes;
  const char* sign = west < 0 ? "-" : "";
  if (west < 0) west = -west;
  if (west % 60) return snprintf(out, size, "%s%d:%02d", sign, west / 60, west % 60);
  return snprintf(out, size, "%s%d", sign, west / 60);
}

// Heure locale d'un changement d'heure, apres le '/' de la regle POSIX
static int formatTime(char* out, size_t size, int minutes) {
  if (minutes < 0) minutes = 0;  // newlib n'accepte pas d'heure negative
  return snprintf(out, size, "%d:%02d", minutes / 60, minutes % 60);
}

// Fuseau POSIX, par exemple "STD-1DST,M3.5.0/2:00,M10.5.0/3:00" pour Paris. Les noms STD et DST ne
// sont jamais affiches
static void timeZone(const Settings& s, char* out, size_t size) {
  char offset[12];
  formatOffset(offset, sizeof(offset), s.offsetMinutes);
  switch (s.dst) {
    case SUMMER_EUROPE: {
      // Toute l'Europe change a la meme heure UTC (1 h) : heure locale d'hiver au debut, d'ete a la fin
      char start[8], end[8];
      formatTime(start, sizeof(start), 60 + s.offsetMinutes);
      formatTime(end, sizeof(end), 120 + s.offsetMinutes);
      snprintf(out, size, "STD%sDST,M3.5.0/%s,M10.5.0/%s", offset, start, end);
      break;
    }
    case SUMMER_NORTH_AMERICA:
      snprintf(out, size, "STD%sDST,M3.2.0,M11.1.0", offset);
      break;
    case SUMMER_AUSTRALIA:
      snprintf(out, size, "STD%sDST,M10.1.0,M4.1.0/3", offset);
      break;
    default:
      snprintf(out, size, "STD%s", offset);
      break;
  }
}

// Avant la synchronisation : le fuseau seul, pour que l'heure locale soit juste des la premiere reponse
static void applyTimeZone() {
  char tz[48];
  timeZone(current, tz, sizeof(tz));
  setenv("TZ", tz, 1);
  tzset();
}

static void apply() {
  char tz[48];
  timeZone(current, tz, sizeof(tz));
  serverInUse = 1 - serverInUse;
  strcpy(serverBuffers[serverInUse], current.server);
  configTzTime(tz, serverBuffers[serverInUse]);  // arrete puis relance SNTP, regle le fuseau
  Serial.printf("Heure : serveur %s, fuseau %s\n", current.server, tz);
}

void load() {
  Preferences prefs;
  prefs.begin(PREFS_NAMESPACE, true);
  String server = prefs.getString(PREFS_SERVER, DEFAULTS.server);
  int offset = prefs.getShort(PREFS_OFFSET, DEFAULTS.offsetMinutes);
  uint8_t dst = prefs.getUChar(PREFS_DST, DEFAULTS.dst);
  prefs.end();
  current = DEFAULTS;
  if (validServer(server.c_str())) strcpy(current.server, server.c_str());
  if (validOffset(offset)) current.offsetMinutes = offset;
  if (dst < SUMMER_COUNT) current.dst = (Dst)dst;
  applyTimeZone();
}

void begin() {
  started = true;
  apply();
}

const Settings& settings() { return current; }

void set(const Settings& s) {
  bool serverChanged = strcmp(s.server, current.server) != 0;
  bool offsetChanged = s.offsetMinutes != current.offsetMinutes;
  bool dstChanged = s.dst != current.dst;
  if (!serverChanged && !offsetChanged && !dstChanged) return;
  current = s;
  // La flash s'use a l'ecriture : seulement ce qui change
  Preferences prefs;
  prefs.begin(PREFS_NAMESPACE, false);
  if (serverChanged) prefs.putString(PREFS_SERVER, s.server);
  if (offsetChanged) prefs.putShort(PREFS_OFFSET, s.offsetMinutes);
  if (dstChanged) prefs.putUChar(PREFS_DST, s.dst);
  prefs.end();
  if (started) apply();
  else applyTimeZone();
}

bool now(char* text, int size) {
  time_t t = time(nullptr);
  if (t < 1600000000) return false;  // pas encore recue par NTP
  struct tm local;
  localtime_r(&t, &local);
  snprintf(text, size, "%02d:%02d", local.tm_hour, local.tm_min);
  return true;
}

}  // namespace Clock
