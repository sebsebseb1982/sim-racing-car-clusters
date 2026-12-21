#pragma once

// Interface web (port 80) : choix du tableau de bord affiche, de la luminosite, de la langue, des unites
// et de l'heure (serveur NTP, fuseau, heure d'ete). Tous ses textes suivent la langue choisie.
// http://sim-racing-car-clusters.local/ ou l'adresse IP affichee au demarrage
namespace Web {
// A appeler une fois le WiFi initialise (meme s'il n'est pas encore connecte)
void begin();
// A appeler a chaque tour de boucle ; true si le tableau de bord vient d'etre change ou recree (langue, unites)
bool loop();
}
