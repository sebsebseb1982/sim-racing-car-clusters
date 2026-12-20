// Inclus de force avant chaque fichier C++ de l'apercu (voir CMakeLists.txt)
#pragma once
#include <time.h>

// Heure fixe (14:32) pour des apercus identiques d'une generation a l'autre : les tableaux 911
// et Digifiz affichent l'heure, qu'ils lisent avec time() puis localtime_r()
static inline time_t previewTime(time_t* out) {
  const time_t day = 1700000000 - 1700000000 % 86400;
  time_t now = day + 14 * 3600 + 32 * 60;
  if (out) *out = now;
  return now;
}
#define time(out) previewTime(out)

#ifdef _WIN32
static inline struct tm* localtime_r(const time_t* t, struct tm* out) {
  return gmtime_s(out, t) == 0 ? out : nullptr;
}
#else
#define localtime_r(t, out) gmtime_r(t, out)
#endif
