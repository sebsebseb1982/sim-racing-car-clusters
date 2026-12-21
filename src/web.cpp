#include <Arduino.h>
#include <WebServer.h>
#include <uri/UriBraces.h>
#include "dashboard.h"
#include "web-previews.h"
#include "web.h"

namespace Web {

static WebServer server(80);
static bool changed = false;

static const WebPreviews::Image* findPreview(const char* id) {
  for (const WebPreviews::Image& image : WebPreviews::IMAGES) {
    if (strcmp(image.id, id) == 0) return &image;
  }
  return nullptr;
}

// Une seule page : une vignette par tableau de bord, le courant en surbrillance.
// Les apercus 128x64 sont agrandis pixel par pixel, une grille en degrade dessine les LED par-dessus
static void handleRoot() {
  String page;
  page.reserve(3000);
  page += F("<!DOCTYPE html><html lang=\"fr\"><head><meta charset=\"utf-8\">"
            "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
            "<title>Tableau de bord</title><style>"
            "body{font-family:system-ui,sans-serif;background:#111;color:#eee;max-width:48em;margin:2em auto;padding:0 1em}"
            "h1{font-size:1.3em;font-weight:600}"
            "form{display:grid;grid-template-columns:repeat(auto-fill,minmax(14em,1fr));gap:1em}"
            "button{padding:.5em;font-size:1em;border-radius:.6em;border:2px solid #333;background:#1b1b1b;"
            "color:#ccc;cursor:pointer;text-align:left;font-family:inherit}"
            "button:hover{border-color:#666}"
            "button.on{border-color:#ff6a00;color:#ff6a00;font-weight:600}"
            ".led{position:relative;aspect-ratio:2/1;background:#040404;border-radius:.3em;overflow:hidden;margin-bottom:.5em}"
            ".led img{display:block;width:100%;height:100%;image-rendering:pixelated}"
            ".led:after{content:\"\";position:absolute;inset:0;background:radial-gradient(circle,transparent 40%,#040404 75%);"
            "background-size:calc(100%/128) calc(100%/64)}"
            "</style></head><body><h1>Tableau de bord affich&eacute;</h1><form method=\"post\" action=\"/dashboard\">");
  for (int i = 0; i < Dashboard::count(); i++) {
    page += "<button name=\"id\" value=\"";
    page += Dashboard::id(i);
    page += i == Dashboard::current() ? "\" class=\"on\">" : "\">";
    // Sans apercu (tableau ajoute sans relancer generate.py) : le nom seul
    const WebPreviews::Image* preview = findPreview(Dashboard::id(i));
    if (preview) {
      page += "<div class=\"led\"><img alt=\"\" src=\"/preview/";
      page += preview->id;
      page += ".png?v=";
      page += preview->version;
      page += "\"></div>";
    }
    page += Dashboard::name(i);
    page += "</button>";
  }
  page += F("</form></body></html>");
  server.send(200, "text/html; charset=utf-8", page);
}

// /preview/<id>.png ; l'adresse change avec l'image (?v=), le navigateur peut la garder un an
static void handlePreview() {
  String file = server.pathArg(0);
  const WebPreviews::Image* preview = nullptr;
  if (file.endsWith(".png")) preview = findPreview(file.substring(0, file.length() - 4).c_str());
  if (!preview) {
    server.send(404, "text/plain", "Introuvable");
    return;
  }
  server.sendHeader("Cache-Control", "public, max-age=31536000, immutable");
  server.send_P(200, "image/png", (PGM_P)preview->png, preview->size);
}

static void handleSelect() {
  String id = server.arg("id");
  for (int i = 0; i < Dashboard::count(); i++) {
    if (id == Dashboard::id(i)) {
      if (i != Dashboard::current()) {
        Dashboard::select(i);
        changed = true;
      }
      break;
    }
  }
  // Retour a la page : un rechargement ne renvoie pas le formulaire
  server.sendHeader("Location", "/");
  server.send(303);
}

void begin() {
  server.on("/", HTTP_GET, handleRoot);
  server.on("/dashboard", HTTP_POST, handleSelect);
  server.on(UriBraces("/preview/{}"), HTTP_GET, handlePreview);
  server.onNotFound([]() { server.send(404, "text/plain", "Introuvable"); });
  server.begin();
}

bool loop() {
  server.handleClient();
  bool result = changed;
  changed = false;
  return result;
}

}  // namespace Web
