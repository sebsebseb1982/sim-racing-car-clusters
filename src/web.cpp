#include <Arduino.h>
#include <WebServer.h>
#include <uri/UriBraces.h>
#include "dashboard.h"
#include "display.h"
#include "clock.h"
#include "i18n.h"
#include "units.h"
#include "web-previews.h"
#include "web.h"

namespace Web {

static WebServer server(80);
static bool changed = false;

// L'apercu dans la langue et les unites choisies. Le fichier genere ne garde une image dans une autre langue
// (ou d'autres unites) que si elle differe de celle par defaut (anglais, metrique) : on accepte la langue choisie
// ou l'anglais, les unites choisies ou le metrique, et la langue compte plus que les unites.
// Meme regle que pick() dans tools/preview/generate.py
static const WebPreviews::Image* findPreview(const char* id) {
  const char* lang = I18n::code(I18n::language);
  const char* units = Units::code(Units::system);
  const WebPreviews::Image* found = nullptr;
  int foundScore = -1;
  for (const WebPreviews::Image& image : WebPreviews::IMAGES) {
    if (strcmp(image.id, id) != 0) continue;
    bool langMatch = strcmp(image.lang, lang) == 0;
    bool unitsMatch = strcmp(image.units, units) == 0;
    if (!langMatch && strcmp(image.lang, I18n::code(I18n::EN)) != 0) continue;
    if (!unitsMatch && strcmp(image.units, Units::code(Units::METRIC)) != 0) continue;
    int score = 2 * langMatch + unitsMatch;
    if (score > foundScore) {
      found = &image;
      foundScore = score;
    }
  }
  return found;
}

// Boutons d'un choix exclusif (langue, unites) : celui en vigueur en surbrillance
static void addChoice(String& page, const char* name, const char* value, bool on, const char* label) {
  page += "<button name=\"";
  page += name;
  page += "\" value=\"";
  page += value;
  page += on ? "\" class=\"on\">" : "\">";
  page += label;
  page += "</button>";
}

// "UTC+05:30", "UTC" pour 0
static void addOffset(String& page, int minutes) {
  page += "UTC";
  if (minutes == 0) return;
  page += minutes < 0 ? "&minus;" : "+";
  int a = abs(minutes);
  char text[8];
  snprintf(text, sizeof(text), "%02d:%02d", a / 60, a % 60);
  page += text;
}

// Quelques villes pour reperer les fuseaux les plus courants
static const char* offsetCity(int minutes) {
  using I18n::tr;
  switch (minutes) {
    case -480: return "Los Angeles";
    case -300: return "New York";
    case 0: return tr("London, Lisbon", "Londres, Lisbonne");
    case 60: return "Paris, Berlin";
    case 120: return tr("Athens, Helsinki", "Ath&egrave;nes, Helsinki");
    case 330: return tr("India", "Inde");
    case 540: return "Tokyo";
    case 600: return "Sydney";
    default: return nullptr;
  }
}

static const char* dstLabel(Clock::Dst dst) {
  using I18n::tr;
  switch (dst) {
    case Clock::SUMMER_EUROPE:
      return tr("Europe (last Sunday of March to last Sunday of October)",
                "Europe (dernier dimanche de mars au dernier dimanche d'octobre)");
    case Clock::SUMMER_NORTH_AMERICA:
      return tr("North America (2nd Sunday of March to 1st Sunday of November)",
                "Am&eacute;rique du Nord (2e dimanche de mars au 1er dimanche de novembre)");
    case Clock::SUMMER_AUSTRALIA:
      return tr("Australia (1st Sunday of October to 1st Sunday of April)",
                "Australie (1er dimanche d'octobre au 1er dimanche d'avril)");
    default:
      return tr("None", "Aucune");
  }
}

// Serveur NTP, fuseau et heure d'ete ; l'heure de la carte au-dessus, pour verifier le reglage
static void addClock(String& page) {
  using I18n::tr;
  const Clock::Settings& s = Clock::settings();
  page += F("<h1>");
  page += tr("Time", "Heure");
  page += F("</h1><p class=\"now\">");
  char now[8];
  if (Clock::now(now, sizeof(now))) {
    page += tr("Board time: ", "Heure de la carte : ");
    page += now;
  } else {
    page += tr("Time not received yet from the NTP server", "Heure pas encore re&ccedil;ue du serveur NTP");
  }
  page += F("</p><form class=\"clk\" method=\"post\" action=\"/clock\"><label>");
  page += tr("NTP server", "Serveur NTP");
  // Valeur deja validee (lettres, chiffres, points, tirets) : rien a echapper
  page += F("<input name=\"server\" required maxlength=\"63\" pattern=\"[A-Za-z0-9.\\-]+\" "
            "spellcheck=\"false\" autocapitalize=\"off\" value=\"");
  page += s.server;
  page += F("\"></label><label>");
  page += tr("Time zone (standard time)", "Fuseau horaire (heure d'hiver)");
  page += F("<select name=\"offset\">");
  for (int i = 0; i < Clock::OFFSET_COUNT; i++) {
    int minutes = Clock::OFFSETS[i];
    page += "<option value=\"";
    page += minutes;
    page += minutes == s.offsetMinutes ? "\" selected>" : "\">";
    addOffset(page, minutes);
    const char* city = offsetCity(minutes);
    if (city) {
      page += " (";
      page += city;
      page += ")";
    }
    page += "</option>";
  }
  page += F("</select></label><label>");
  page += tr("Daylight saving time", "Heure d'&eacute;t&eacute;");
  page += F("<select name=\"dst\">");
  for (int dst = 0; dst < Clock::SUMMER_COUNT; dst++) {
    page += "<option value=\"";
    page += Clock::dstCode((Clock::Dst)dst);
    page += dst == s.dst ? "\" selected>" : "\">";
    page += dstLabel((Clock::Dst)dst);
    page += "</option>";
  }
  page += F("</select></label><button>");
  page += tr("Save", "Enregistrer");
  page += F("</button></form>");
}

// Une seule page : le reglage de luminosite, une vignette par tableau de bord (le courant en surbrillance),
// puis la langue, les unites et l'heure. Tous les textes suivent la langue choisie. Les apercus 128x64 sont
// agrandis pixel par pixel, une grille en degrade dessine les LED par-dessus. Deux vignettes par ligne au plus
// (au moins 20em de large) et des LED qui couvrent 70 % de leur case : plus petites ou plus sombres, les
// vignettes deviennent illisibles (moins de 2 pixels d'ecran par LED)
static void handleRoot() {
  using I18n::tr;
  String page;
  page.reserve(10000);
  page += F("<!DOCTYPE html><html lang=\"");
  page += I18n::code(I18n::language);
  page += F("\"><head><meta charset=\"utf-8\">"
            "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><title>");
  page += tr("Dashboard", "Tableau de bord");
  page += F("</title><style>"
            "body{font-family:system-ui,sans-serif;background:#111;color:#eee;max-width:60em;margin:2em auto;padding:0 1em}"
            "h1{font-size:1.3em;font-weight:600}"
            "form{display:grid;grid-template-columns:repeat(auto-fill,minmax(min(20em,100%),1fr));gap:1em;margin-bottom:2em}"
            "button{padding:.5em;font-size:1em;border-radius:.6em;border:2px solid #333;background:#1b1b1b;"
            "color:#ccc;cursor:pointer;text-align:left;font-family:inherit}"
            "button:hover{border-color:#666}"
            "button.on{border-color:#ff6a00;color:#ff6a00;font-weight:600}"
            ".led{position:relative;aspect-ratio:2/1;background:#040404;border-radius:.3em;overflow:hidden;margin-bottom:.5em}"
            ".led img{display:block;width:100%;height:100%;image-rendering:pixelated}"
            ".led:after{content:\"\";position:absolute;inset:0;"
            "background:radial-gradient(circle closest-side,transparent 70%,rgba(4,4,4,.85) 100%);"
            "background-size:calc(100%/128) calc(100%/64)}"
            ".brt{display:flex;align-items:center;gap:1em;margin-bottom:2em}"
            ".brt input{flex:1;accent-color:#ff6a00}"
            ".brt output{min-width:3em;text-align:right;font-variant-numeric:tabular-nums}"
            ".clk{display:flex;flex-direction:column;gap:1em;max-width:30em}"
            ".clk label{display:flex;flex-direction:column;gap:.3em}"
            ".clk input,.clk select{padding:.5em;font-size:1em;border-radius:.4em;border:2px solid #333;"
            "background:#1b1b1b;color:#eee;font-family:inherit}"
            ".clk button{align-self:start;text-align:center;padding:.5em 1.5em}"
            ".now{color:#aaa}"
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
  page += F("<h1>");
  page += tr("Language", "Langue");
  page += F("</h1><form method=\"post\" action=\"/language\">");
  for (int lang = I18n::EN; lang <= I18n::FR; lang++) {
    addChoice(page, "lang", I18n::code((I18n::Language)lang), lang == I18n::language, NAMES[lang]);
  }
  page += F("</form><h1>");
  page += tr("Units", "Unit&eacute;s");
  page += F("</h1><form method=\"post\" action=\"/units\">");
  addChoice(page, "units", Units::code(Units::METRIC), !Units::imperial(),
            tr("Metric (km/h, km, &deg;C, bar)", "M&eacute;triques (km/h, km, &deg;C, bar)"));
  addChoice(page, "units", Units::code(Units::IMPERIAL), Units::imperial(),
            tr("Imperial (mph, miles, &deg;F, psi)", "Imp&eacute;riales (mph, miles, &deg;F, psi)"));
  page += F("</form>");
  addClock(page);
  page += F("</body></html>");
  server.send(200, "text/html; charset=utf-8", page);
}

static void notFound() { server.send(404, "text/plain; charset=utf-8", I18n::tr("Not found", "Introuvable")); }

static void badRequest(const char* en, const char* fr) {
  server.send(400, "text/plain; charset=utf-8", I18n::tr(en, fr));
}

// Retour a la page apres un formulaire : un rechargement ne le renvoie pas
static void backToPage() {
  server.sendHeader("Location", "/");
  server.send(303);
}

// /preview/<id>.png ; l'adresse change avec l'image (?v=), le navigateur peut la garder un an
static void handlePreview() {
  String file = server.pathArg(0);
  const WebPreviews::Image* preview = nullptr;
  if (file.endsWith(".png")) preview = findPreview(file.substring(0, file.length() - 4).c_str());
  if (!preview) {
    notFound();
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
  backToPage();
}

// lang : en ou fr. Le tableau affiche est recree avec les textes de la nouvelle langue
static void handleLanguage() {
  I18n::Language lang;
  if (!I18n::parse(server.arg("lang").c_str(), lang)) {
    badRequest("lang: en, fr", "lang : en, fr");
    return;
  }
  if (lang != I18n::language) {
    I18n::set(lang);
    Dashboard::rebuild();
    changed = true;
  }
  backToPage();
}

// units : metric ou imperial. Le tableau affiche est recree avec ses echelles dans les nouvelles unites
static void handleUnits() {
  Units::System system;
  if (!Units::parse(server.arg("units").c_str(), system)) {
    badRequest("units: metric, imperial", "units : metric, imperial");
    return;
  }
  if (system != Units::system) {
    Units::set(system);
    Dashboard::rebuild();
    changed = true;
  }
  backToPage();
}

// server : nom du serveur NTP ; offset : decalage en minutes (Clock::OFFSETS) ; dst : regle d'heure d'ete
static void handleClock() {
  Clock::Settings s = {};
  String serverName = server.arg("server");
  serverName.trim();
  if (!Clock::validServer(serverName.c_str())) {
    badRequest("Invalid NTP server name", "Nom de serveur NTP invalide");
    return;
  }
  strcpy(s.server, serverName.c_str());
  String offset = server.arg("offset");
  s.offsetMinutes = (int16_t)offset.toInt();
  if (offset.length() == 0 || !Clock::validOffset(s.offsetMinutes)) {
    badRequest("Invalid time zone", "Fuseau horaire invalide");
    return;
  }
  if (!Clock::parseDst(server.arg("dst").c_str(), s.dst)) {
    badRequest("Invalid daylight saving time rule", "R\xC3\xA8gle d'heure d'\xC3\xA9t\xC3\xA9 invalide");
    return;
  }
  Clock::set(s);
  backToPage();
}

// value : 1-255 ; save=1 l'enregistre en flash (au relachement du curseur)
static void handleBrightness() {
  long value = server.arg("value").toInt();
  if (value < 1 || value > 255) {
    badRequest("value: 1-255", "value : 1-255");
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
  server.on("/units", HTTP_POST, handleUnits);
  server.on("/clock", HTTP_POST, handleClock);
  server.on(UriBraces("/preview/{}"), HTTP_GET, handlePreview);
  server.onNotFound(notFound);
  server.begin();
}

bool loop() {
  server.handleClient();
  bool result = changed;
  changed = false;
  return result;
}

}  // namespace Web
