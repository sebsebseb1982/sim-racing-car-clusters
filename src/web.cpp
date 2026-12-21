#include <Arduino.h>
#include <WebServer.h>
#include <uri/UriBraces.h>
#include "dashboard.h"
#include "display.h"
#include "i18n.h"
#include "web-previews.h"
#include "web.h"

namespace Web {

static WebServer server(80);
static bool changed = false;

// L'apercu dans la langue choisie ; l'anglais si les textes du tableau ne changent pas d'une langue a l'autre
static const WebPreviews::Image* findPreview(const char* id) {
  const WebPreviews::Image* found = nullptr;
  for (const WebPreviews::Image& image : WebPreviews::IMAGES) {
    if (strcmp(image.id, id) != 0) continue;
    if (strcmp(image.lang, I18n::code(I18n::language)) == 0) return &image;
    if (strcmp(image.lang, "en") == 0) found = &image;
  }
  return found;
}

// Une seule page : le reglage de luminosite, une vignette par tableau de bord (le courant en surbrillance),
// puis le choix de la langue. Les apercus 128x64 sont agrandis pixel par pixel, une grille en degrade dessine
// les LED par-dessus
static void handleRoot() {
  using I18n::tr;
  String page;
  page.reserve(5000);
  page += F("<!DOCTYPE html><html lang=\"");
  page += I18n::code(I18n::language);
  page += F("\"><head><meta charset=\"utf-8\">"
            "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><title>");
  page += tr("Dashboard", "Tableau de bord");
  page += F("</title><style>"
            "body{font-family:system-ui,sans-serif;background:#111;color:#eee;max-width:48em;margin:2em auto;padding:0 1em}"
            "h1{font-size:1.3em;font-weight:600}"
            "form{display:grid;grid-template-columns:repeat(auto-fill,minmax(14em,1fr));gap:1em;margin-bottom:2em}"
            "button{padding:.5em;font-size:1em;border-radius:.6em;border:2px solid #333;background:#1b1b1b;"
            "color:#ccc;cursor:pointer;text-align:left;font-family:inherit}"
            "button:hover{border-color:#666}"
            "button.on{border-color:#ff6a00;color:#ff6a00;font-weight:600}"
            ".led{position:relative;aspect-ratio:2/1;background:#040404;border-radius:.3em;overflow:hidden;margin-bottom:.5em}"
            ".led img{display:block;width:100%;height:100%;image-rendering:pixelated}"
            ".led:after{content:\"\";position:absolute;inset:0;background:radial-gradient(circle,transparent 40%,#040404 75%);"
            "background-size:calc(100%/128) calc(100%/64)}"
            ".brt{display:flex;align-items:center;gap:1em;margin-bottom:2em}"
            ".brt input{flex:1;accent-color:#ff6a00}"
            ".brt output{min-width:3em;text-align:right;font-variant-numeric:tabular-nums}"
            "</style></head><body><h1>");
  const char* brightnessTitle = tr("Brightness", "Luminosit&eacute;");
  page += brightnessTitle;
  page += F("</h1><div class=\"brt\"><input type=\"range\" id=\"brt\" min=\"1\" max=\"255\" aria-label=\"");
  page += brightnessTitle;
  page += F("\" value=\"");
  page += (int)brightness();
  page += F("\"><output id=\"brtv\"></output></div>"
            // Appliquee pendant le glissement (une requete a la fois, la derniere valeur gagne),
            // enregistree en flash au relachement seulement
            "<script>{const r=document.getElementById('brt'),o=document.getElementById('brtv');"
            "let busy=false,next=null;"
            "const show=()=>o.value=Math.round(r.value/2.55)+' %';"
            "const send=(v,save)=>{if(busy&&!save){next=v;return}if(save)next=null;busy=true;"
            "fetch('/brightness',{method:'POST',body:new URLSearchParams({value:v,save:save?1:0})})"
            ".catch(()=>{}).finally(()=>{busy=false;if(next!==null){const n=next;next=null;send(n,false)}})};"
            "show();r.oninput=()=>{show();send(r.value,false)};r.onchange=()=>send(r.value,true)}</script><h1>");
  page += tr("Dashboard", "Tableau de bord affich&eacute;");
  page += F("</h1><form method=\"post\" action=\"/dashboard\">");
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
  page += F("</form>");

  // Chaque langue sous son propre nom, pour la retrouver sans lire l'autre
  static const char* const NAMES[] = {"English", "Fran&ccedil;ais"};
  page += F("<h1>Language / Langue</h1><form method=\"post\" action=\"/language\">");
  for (int lang = I18n::EN; lang <= I18n::FR; lang++) {
    page += "<button name=\"lang\" value=\"";
    page += I18n::code((I18n::Language)lang);
    page += lang == I18n::language ? "\" class=\"on\">" : "\">";
    page += NAMES[lang];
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
    server.send(404, "text/plain", I18n::tr("Not found", "Introuvable"));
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

// lang : en ou fr. Le tableau affiche est recree avec les textes de la nouvelle langue
static void handleLanguage() {
  I18n::Language lang;
  if (!I18n::parse(server.arg("lang").c_str(), lang)) {
    server.send(400, "text/plain", "lang : en, fr");
    return;
  }
  if (lang != I18n::language) {
    I18n::set(lang);
    Dashboard::rebuild();
    changed = true;
  }
  server.sendHeader("Location", "/");
  server.send(303);
}

// value : 1-255 ; save=1 l'enregistre en flash (au relachement du curseur)
static void handleBrightness() {
  long value = server.arg("value").toInt();
  if (value < 1 || value > 255) {
    server.send(400, "text/plain", "value : 1-255");
    return;
  }
  setBrightness((uint8_t)value, server.arg("save") == "1");
  server.send(204);
}

void begin() {
  server.on("/", HTTP_GET, handleRoot);
  server.on("/brightness", HTTP_POST, handleBrightness);
  server.on("/dashboard", HTTP_POST, handleSelect);
  server.on("/language", HTTP_POST, handleLanguage);
  server.on(UriBraces("/preview/{}"), HTTP_GET, handlePreview);
  server.onNotFound([]() { server.send(404, "text/plain", I18n::tr("Not found", "Introuvable")); });
  server.begin();
}

bool loop() {
  server.handleClient();
  bool result = changed;
  changed = false;
  return result;
}

}  // namespace Web
