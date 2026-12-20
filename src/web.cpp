#include <Arduino.h>
#include <WebServer.h>
#include "dashboard.h"
#include "web.h"

namespace Web {

static WebServer server(80);
static bool changed = false;

// Une seule page : un bouton par tableau de bord, le courant en surbrillance
static void handleRoot() {
  String page;
  page.reserve(1200);
  page += F("<!DOCTYPE html><html lang=\"fr\"><head><meta charset=\"utf-8\">"
            "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
            "<title>Tableau de bord</title><style>"
            "body{font-family:system-ui,sans-serif;background:#111;color:#eee;max-width:28em;margin:2em auto;padding:0 1em}"
            "h1{font-size:1.3em;font-weight:600}"
            "button{display:block;width:100%;margin:.5em 0;padding:1em;font-size:1.1em;border-radius:.5em;"
            "border:1px solid #444;background:#222;color:#eee;cursor:pointer;text-align:left}"
            "button.on{border-color:#ff6a00;color:#ff6a00;font-weight:600}"
            "</style></head><body><h1>Tableau de bord affich&eacute;</h1><form method=\"post\" action=\"/dashboard\">");
  for (int i = 0; i < Dashboard::count(); i++) {
    page += "<button name=\"id\" value=\"";
    page += Dashboard::id(i);
    page += i == Dashboard::current() ? "\" class=\"on\">" : "\">";
    page += Dashboard::name(i);
    page += "</button>";
  }
  page += F("</form></body></html>");
  server.send(200, "text/html; charset=utf-8", page);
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
