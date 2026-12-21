#pragma once

// Interface web (port 80) : choix du tableau de bord affiche et de la luminosite.
// http://sim-racing-car-clusters.local/ ou l'adresse IP affichee au demarrage
namespace Web {
// A appeler une fois le WiFi initialise (meme s'il n'est pas encore connecte)
void begin();
// A appeler a chaque tour de boucle ; true si le tableau de bord vient d'etre change
bool loop();
}
