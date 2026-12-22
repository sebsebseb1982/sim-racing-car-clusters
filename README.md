# Sim racing car clusters

Combinés d'instruments de voiture pour simulateur de course, affichés sur deux dalles LED 64×64 pilotées par un ESP32. Le jeu (BeamNG.drive) envoie sa télémétrie en WiFi, et l'ESP32 dessine en direct compte-tours, vitesse, rapport engagé, jauges et voyants. On choisit depuis une page web le cadran, la luminosité, la langue (anglais par défaut, ou français), les unités (métriques par défaut, ou impériales) et le réglage de l'heure.

![Tableau 911](docs/porsche-911-996.png)

## Les cadrans

Les images ci-dessous sont produites par le code des cadrans lui-même, compilé sur PC (voir [Générer les aperçus](#générer-les-aperçus)). Elles sont en anglais et en unités métriques, les réglages par défaut. En français, seuls les libellés des jauges changent (ESS, EAU, HUI au lieu de FUEL, H2O ou TEMP, OIL). En unités impériales, les échelles des compteurs sont graduées en mph et les vitesses, distances, températures et pression du turbo sont converties (voir [Unités](#unités)). Les données sont les mêmes pour tous : 3e rapport, 112 km/h, 5 600 tr/min, turbo à 0,8 bar, eau à 92 °C, huile encore tiède à 72 °C, 62 % d'essence, clignotant gauche et antipatinage allumés. Les combinés éclairés de nuit ont une seconde image, feux de route allumés (voir [Éclairage de nuit](#éclairage-de-nuit)).

### Sport

![Sport](docs/sport.png)

Un compte-tours à aiguille sur la dalle de gauche, avec le rapport engagé en grand (vert au point mort, rouge en marche arrière). Sur la dalle de droite :

- 8 LED de passage de rapport (vertes, orange puis rouges) : une de plus tous les 5 % du régime maximal à partir de 60 %. Toutes clignotent quand le jeu demande de passer le rapport supérieur ;
- la vitesse en gros chiffres et la pression du turbo (si le véhicule en a un) ;
- trois petites jauges : essence, eau, huile. Elles passent au rouge en réserve ou en surchauffe.

### Porsche 911 996

![Porsche 911 996](docs/porsche-911-996.png)

![Porsche 911 996, de nuit](docs/porsche-911-996-night.png)

Inspiré du combiné de la Porsche 996 : trois cadrans noirs qui se chevauchent, le grand au centre et devant, avec des aiguilles orange.

- **à gauche**, le compteur de vitesse, et dessous un écran LCD orange avec la vitesse en chiffres ;
- **au centre**, le compte-tours, avec le rapport engagé dans sa fenêtre LCD. Le rapport clignote en rouge quand il faut monter un rapport ;
- **à droite**, la température d'eau (en haut, avec un repère bleu à froid) et l'essence (à droite), chacune avec son propre pivot comme sur la voiture, puis l'heure dans le LCD, mise à l'heure par Internet (NTP, voir [Heure](#heure)).

### Porsche 911 996 (vitesse au centre)

![Porsche 911 996 (vitesse au centre)](docs/porsche-911-996-speed.png)

![Porsche 911 996 (vitesse au centre), de nuit](docs/porsche-911-996-speed-night.png)

Le même tableau avec les deux grands cadrans échangés : la vitesse au centre, le régime à gauche.

### BMW E46

![BMW E46](docs/bmw-serie3-e46.png)

![BMW E46, de nuit](docs/bmw-serie3-e46-night.png)

Inspiré du combiné des E46, avec la zone rouge variable et la température d'huile de la M3 : sur une planche grise, deux grands cadrans noirs cerclés de chrome et coupés à plat en bas, et deux petits dans les coins du bas (essence à gauche, eau à droite). Sous les grands cadrans, un LCD rouge montre le rapport et la vitesse, entre les voyants de batterie et d'huile. Les autres voyants sont dans la petite fenêtre du haut (feux de route, frein à main), dans les coins (ABS, TC) et au-dessus des petits cadrans (clignotants).

Dans le compte-tours, devant la zone rouge, des segments jaunes indiquent la **zone rouge variable** : huile à 50 °C ou moins, ils couvrent 40 % du régime maximal, puis s'éteignent au fur et à mesure que l'huile chauffe (plus aucun à 110 °C). Sur l'image, l'huile est à 72 °C. La petite jauge dans le bas du compte-tours, à la place de l'économètre de la voiture, est la température d'huile.

### BMW E36

![BMW E36](docs/bmw-serie3-e36.png)

![BMW E36, de nuit](docs/bmw-serie3-e36-night.png)

Inspiré du combiné des E36 de base (316i, 318i), qui avaient une horloge à aiguilles à la place du compte-tours : sur une planche grise, deux grands cadrans noirs, deux petits plus bas dans les coins, graduations, chiffres et aiguilles blancs.

- **à gauche**, le compteur de vitesse, jusqu'à 220 km/h (chiffres 20, 60, 100… : un sur deux, faute de place). Dans son bas, le LCD du totaliseur montre la distance parcourue depuis le début de la partie ;
- **à droite**, l'horloge, mise à l'heure par Internet (NTP, voir [Heure](#heure)). Ses aiguilles restent cachées tant que l'heure n'a pas été reçue ;
- **entre les deux**, le petit carré de l'indicateur de boîte automatique montre le rapport engagé : rouge en marche arrière, il clignote quand il faut monter un rapport (pas de compte-tours pour le voir) ;
- **dans les coins**, l'essence (réserve en rouge) et la température d'eau (repères bleu à froid, rouge à chaud) ;
- **en bas**, la bande des voyants en trois fenêtres : feux de route et frein à main, ABS et TC, batterie et huile. Les clignotants sont de part et d'autre des grands cadrans.

### Volkswagen Golf MK2 (Digifiz)

![Volkswagen Golf MK2 (Digifiz)](docs/volkswagen-golf-mk2-digifiz.png)

Inspiré des combinés numériques VDO des Golf 2 GTI. C'est un afficheur vert où les segments éteints restent visibles en fantôme.

- le compte-tours en barregraphe : une courbe qui part du bas à gauche et s'aplatit en haut, avec sa zone rouge ;
- au-dessus de la courbe, dans le coin où la voiture a son logo, le rapport ; dessous, la vitesse, tous deux en chiffres 7 segments ;
- à droite, la température d'eau en barregraphe vertical (tout en rouge en surchauffe), longé d'un filet jaune (froid), vert et rouge (chaud) ;
- en bas, sous un filet gris, les voyants puis quatre petites fenêtres : distance parcourue depuis le début de la partie, heure, température d'huile, et essence avec un **R** rouge en réserve.

### Chevrolet Corvette C4

![Chevrolet Corvette C4](docs/chevrolet-corvette-c4.png)

Inspiré du combiné à cristaux liquides de la Corvette C4 (1984) : la vitesse en fines barres horizontales qui montent en penchant vers la droite, le régime en arche, et des chiffres orange dont les segments éteints restent visibles en fantôme.

- **à gauche**, la vitesse en barregraphe (0 à 240 km/h) et en chiffres ;
- **au centre**, en haut, les températures d'eau et d'huile dans deux fenêtres cerclées d'orange, et l'essence en barres entre les deux. Les chiffres passent au rouge en surchauffe, les barres d'essence et la pompe en réserve. Dessous, le rapport engagé (rouge en marche arrière), la distance parcourue depuis le début de la partie, puis les voyants ;
- **à droite**, le compte-tours en arche de tranches verticales, vertes, orange juste avant la zone rouge, puis rouges, et le régime en centaines de tr/min. La flèche en haut à gauche s'allume quand il faut monter un rapport.

### Fiat 500 (Veglia)

![Fiat 500 (Veglia)](docs/fiat-500-veglia.png)

![Fiat 500 (Veglia), de nuit](docs/fiat-500-veglia-night.png)

Inspiré du compteur Veglia de la Fiat 500, et volontairement simple, pour les voitures anciennes : un seul compteur rond au centre, sans compte-tours, rapport ni jauges.

- la vitesse à aiguille, de 0 à 120 km/h ; au-delà, l'aiguille reste en butée. Les trois points rouges reprennent les repères I, II et III de la voiture (les rapports) ;
- le compteur kilométrique à tambours : distance parcourue depuis le début de la partie, avec les dixièmes sur fond rouge ;
- en bas de l'anneau, les quatre voyants de la 500, de gauche à droite : feux de route (bleu), générateur, c'est-à-dire batterie (rouge), réserve d'essence (orange), huile (rouge, aussi à 130 °C) ;
- les clignotants, de chaque côté.

### Pagani Huayra

![Pagani Huayra](docs/pagani-huayra.png)

Inspiré du combiné de la Pagani Huayra : deux grands cadrans cerclés de chrome et deux petits dans les coins du bas, avec chiffres et graduations vert d'eau. Les aiguilles sont chromées, à pointe rouge, et reposent à 6 heures.

- **à gauche**, le compte-tours, qui tourne dans le sens des aiguilles d'une montre, avec sa zone rouge ;
- **à droite**, le compteur de vitesse (jusqu'à 360 km/h), qui tourne dans l'autre sens, comme sur la voiture ;
- **au centre**, l'écran couleur cerclé de bleu : l'heure, la vitesse en chiffres, le rapport engagé (rouge en marche arrière, clignotant en rouge quand il faut monter un rapport), la température d'huile et la distance parcourue depuis le début de la partie ;
- **dans les coins du bas**, la température d'eau (à gauche) et l'essence (à droite). L'icône passe au rouge en surchauffe, à l'orange en réserve ;
- les voyants : batterie et huile dans le quart libre du compte-tours, ABS et TC dans celui du compteur, comme sur la voiture ; clignotants, frein à main et feux de route sous les cadrans.

### Renault Clio 2 RS

![Renault Clio 2 RS](docs/renault-clio-2-rs.png)

![Renault Clio 2 RS, de nuit](docs/renault-clio-2-rs-night.png)

Inspiré du combiné de la Clio 2 RS : deux cadrans noirs dans un épais anneau argent, avec des aiguilles rouges qui partent de 7 heures.

- **à gauche**, le compte-tours, en centaines de tr/min (chiffres 20, 40, 60, 80 : un sur deux, faute de place), avec sa zone rouge en graduations et chiffres rouges ;
- **à droite**, le compteur de vitesse (jusqu'à 240 km/h, chiffres tous les 60), et dans son bas un petit LCD avec le rapport engagé. Celui-ci passe au rouge en marche arrière et clignote en rouge quand il faut monter un rapport ;
- **au centre, en haut**, le panneau sombre avec l'essence (à gauche, réserve en rouge en bas) et la température d'eau (à droite, zone rouge en haut), face à face comme sur la voiture ;
- **au centre, en bas**, le pavé de voyants noir sur sa plaque argent : STOP (rouge, eau ou huile en surchauffe) et feux de route, clignotants et réserve d'essence, TC et ABS, puis batterie, huile et frein à main.

### Lancia Delta Integrale

![Lancia Delta Integrale](docs/lancia-delta-integrale.png)

![Lancia Delta Integrale, de nuit](docs/lancia-delta-integrale-night.png)

Inspiré du combiné Veglia Borletti de la Delta HF Integrale : une planche grise, des cadrans noirs, et des graduations, chiffres et aiguilles jaunes.

- **à gauche**, le compteur de vitesse (jusqu'à 240 km/h), qui part de 9 heures. Dans le quart sans échelle, le totaliseur à tambours montre la distance parcourue depuis le début de la partie, avec les dixièmes sur fond rouge ;
- **à droite**, le compte-tours en centaines de tr/min, qui part de 3 heures et passe par le bas, comme sur la voiture. L'échelle va jusqu'à 90 (9 000 tr/min) et s'agrandit au-delà. Dans le quart sans échelle, le rapport engagé : rouge en marche arrière, il clignote en rouge quand il faut monter un rapport ;
- **au centre, en haut**, la pression du turbo, de 0 à 1,2 bar. L'aiguille reste à 0 si le véhicule n'a pas de turbo ;
- **au centre, en bas**, la température d'huile, l'essence et la température d'eau, avec leur zone rouge. L'icône passe au rouge en surchauffe ou en réserve. L'huile remplace le voltmètre de la voiture, car le jeu ne transmet pas la tension ;
- les voyants ronds, sombres une fois éteints : feux de route et batterie à gauche, huile et frein à main au centre, ABS et TC à droite. Les flèches des clignotants sont de part et d'autre du turbo.

### Lexus IS 300

![Lexus IS 300](docs/lexus-is300.png)

![Lexus IS 300, de nuit](docs/lexus-is300-night.png)

Inspiré du combiné « chronographe » de la Lexus IS 300 : une planche argent, des cadrans anthracite et des aiguilles rouges (blanches dans les petits cadrans), avec un grand compteur qui passe devant les deux autres cadrans.

- **au centre**, le compteur de vitesse, jusqu'à 260 km/h. Son cœur est un disque argent avec trois petits cadrans, disposés comme sur la voiture : pression du turbo en haut (de 0 à 1,2 bar, l'aiguille reste à 0 sans turbo), température d'huile à droite, température d'eau en bas. Le turbo et l'huile remplacent l'économètre et le voltmètre, car le jeu ne transmet ni la consommation ni la tension. Les icônes de l'huile et de l'eau passent au rouge en surchauffe ;
- **à gauche**, le compte-tours, en milliers de tr/min, qui part de 6 heures, avec sa zone rouge en bande et chiffres rouges ;
- **à droite**, l'essence, plein (F) en haut et vide (E) à droite ; la pompe passe à l'orange en réserve. Dessous, le LCD vert montre le rapport engagé (rouge en marche arrière, clignotant en rouge quand il faut monter un rapport) et la distance parcourue depuis le début de la partie ;
- **en haut**, les voyants : clignotant gauche, frein à main, ABS et batterie d'un côté, huile, TC, feux de route et clignotant droit de l'autre.

### Chrysler AstraDome

![Chrysler AstraDome](docs/chrysler-astradome.png)

Inspiré de l'AstraDome, le combiné en forme de bulle des Chrysler de 1960 à 1962, vu de nuit : son éclairage électroluminescent turquoise sur fond noir, avec de petits index rose orangé.

- **en haut**, le compteur de vitesse en grand arc, jusqu'à 200 km/h. En mph, il a l'échelle de la voiture : de 0 à 120, un chiffre tous les 10. Au-delà, l'index reste en butée. Sous le sommet de l'arc, entre les clignotants, le totaliseur montre la distance parcourue depuis le début de la partie ;
- **à gauche**, l'ampèremètre (AMP) et l'essence. Le jeu ne transmet pas le courant : l'index de l'ampèremètre suit le voyant de batterie, un peu vers le + en temps normal, du côté − quand le voyant est allumé ;
- **à droite**, l'huile et l'eau. Le jeu ne transmet pas la pression d'huile : la jauge montre sa température ;
- le nom d'une jauge passe au rouge en cas d'alerte : batterie, réserve d'essence, surchauffe ;
- **au centre**, le rapport engagé : rouge en marche arrière, il clignote en rouge quand il faut monter un rapport (pas de compte-tours pour le voir, comme sur la voiture) ;
- **dans les coins du bas**, les voyants : frein à main, batterie et huile à gauche, feux de route, ABS et TC à droite.

### Citroën BX

![Citroën BX](docs/citroen-bx.png)

![Citroën BX, de nuit](docs/citroen-bx-night.png)

Inspiré du combiné Veglia de la Citroën BX : des panneaux noirs juxtaposés, marqués de fins repères en croix, des graduations et chiffres blancs, et des aiguilles orange sur de gros moyeux.

- **à gauche**, l'huile en haut et l'essence en bas, avec leur zone rouge. L'icône passe au rouge en surchauffe ou en réserve. Le jeu ne transmet pas le niveau d'huile, que montre la jauge de la voiture : elle indique sa température ;
- **le compteur de vitesse**, jusqu'à 220 km/h, dont l'aiguille repose presque à 6 heures. Sous le moyeu, le totaliseur à tambours montre la distance parcourue depuis le début de la partie, avec les dixièmes sur fond rouge ;
- **au centre**, la colonne des sept voyants, chacun dans son cadre. De haut en bas : clignotants gauche et droit, feux de route, frein à main, batterie, huile et réserve d'essence ;
- **le compte-tours**, en centaines de tr/min, avec sa bande rouge. L'échelle va jusqu'à 70 (7 000 tr/min) et s'agrandit au-delà. Sous le moyeu, le rapport engagé : rouge en marche arrière, il clignote en rouge quand il faut monter un rapport ;
- **à droite**, dans les mêmes cadres, les voyants ABS, TC et eau. Comme sur la voiture, l'eau n'a pas de jauge : son thermomètre s'allume en rouge en surchauffe.

### Commun à tous les cadrans

- **Voyants** : clignotants, feux de route, frein à main, ABS, antipatinage (TC), batterie et huile. Éteints, ils restent visibles en gris très sombre. La Fiat 500 n'a que les siens (voir plus haut).
- **Échelle du compte-tours** : le jeu ne transmet pas le régime maximal du moteur. L'échelle part de 7 000 tr/min et s'agrandit dès que le moteur dépasse ce régime. La zone rouge commence à 90 % du régime le plus haut atteint. L'échelle revient à sa valeur de départ à la fin de la partie.
- **Alertes** : eau à 110 °C ou plus, huile à 130 °C ou plus, essence sous 10 % (sur la Fiat 500, refroidie par air comme l'originale : huile et essence seulement).

### Éclairage de nuit

Dès que les phares sont allumés, les combinés à fond imprimé changent de couleurs, comme sur la voiture : graduations et chiffres prennent la teinte de l'éclairage, tandis que les surfaces claires (chrome, argent, planche) s'assombrissent. Les voyants, les alertes et les zones rouges gardent leurs couleurs.

| Combiné | Éclairage |
| --- | --- |
| BMW E46 et E36 | orange |
| Renault Clio 2 RS | orange |
| Porsche 911 996 (les deux) | blanc chaud |
| Lexus IS 300 | blanc froid, LCD vert plus lumineux |
| Lancia Delta Integrale | jaune-vert |
| Citroën BX | vert |
| Fiat 500 | lueur jaune chaud sur le fond crème |

L'orange des BMW et de la Clio est celui des voitures. Les autres teintes sont des choix plausibles, faute de source fiable : elles se règlent en tête du fichier de chaque cadran (`dayNight(jour, nuit)`).

Le Sport, le Digifiz, la Corvette C4 et la Pagani ne changent pas : leur affichage est toujours lumineux. L'AstraDome non plus : il est déjà dessiné de nuit.

**Feux de croisement : un mod est nécessaire.** BeamNG.drive ne transmet que les feux de route. Sans mod, l'éclairage de nuit ne s'allume donc qu'avec eux. Le petit mod [tools/beamng-mod/car-cluster-lights](tools/beamng-mod/car-cluster-lights/) ajoute les feux de croisement au paquet envoyé par le jeu, sans remplacer aucun de ses fichiers. Pour l'installer, copier le dossier `car-cluster-lights` dans `mods/unpacked/` du dossier utilisateur du jeu (sous Windows : `%LOCALAPPDATA%\BeamNG\BeamNG.drive\current\mods\unpacked\`, à créer s'il n'existe pas), puis relancer le jeu.

## Comment ça fonctionne

```mermaid
flowchart LR
  jeu["BeamNG.drive<br/>(PC)"] -- "UDP, port 4444<br/>protocole OutGauge" --> rx
  subgraph esp["ESP32"]
    rx["outgauge.cpp<br/>réception, décodage"] --> dash["dashboard.cpp<br/>cadran choisi (LVGL)"]
    web["web.cpp<br/>page de choix"] -- "choix enregistré<br/>en flash" --> dash
  end
  dash -- "zones modifiées" --> dalles["2 dalles HUB75<br/>64×64"]
  tel["Téléphone / PC"] -- "http://IP de la carte" --> web
```

1. **Télémétrie.** BeamNG.drive envoie en continu des paquets UDP au format *OutGauge* : vitesse, régime, rapport, turbo, températures, essence, pédales et voyants. [outgauge-decode.cpp](src/outgauge-decode.cpp) vérifie le paquet, le convertit (m/s en km/h, numérotation des rapports…) et borne les valeurs aberrantes. [outgauge.cpp](src/outgauge.cpp) lit tous les paquets en attente et ne garde que le plus récent.
2. **Dessin.** Chaque cadran est construit avec [LVGL](https://lvgl.io) : échelles, aiguilles, textes, disques. À chaque paquet, le cadran met à jour ses objets, et LVGL ne redessine que les zones qui ont changé. Ces zones sont recopiées pixel par pixel sur les dalles. Les chiffres utilisent les polices d'Adafruit GFX (un bit par pixel), plus nettes sur des LED que les polices lissées de LVGL.
3. **Choix du cadran.** La page web de la carte affiche une vignette par cadran : son aperçu 128×64 (le même que dans ce README), agrandi avec une grille de LED en CSS. Au-dessus, un curseur règle la luminosité des dalles. En dessous viennent les boutons de la langue et des unités, puis le réglage de l'heure. Tous ces réglages sont enregistrés en mémoire flash (NVS) et retrouvés au redémarrage. Un seul cadran existe en mémoire à la fois : en changer détruit les objets de l'ancien.
4. **Hors partie.** Au démarrage, la carte affiche son adresse IP. Quand le jeu n'envoie plus rien depuis 3 secondes, un écran d'attente rappelle l'adresse et le port à saisir dans le jeu. Un cadran choisi sur la page web hors partie s'affiche 5 secondes avec des valeurs moteur arrêté, pour avoir un aperçu.

### Langue

Les messages affichés sur les dalles (démarrage, attente du jeu, mise à jour), toute la page web (titres, boutons, réglage de l'heure, messages d'erreur), les noms des cadrans et leurs libellés existent en anglais (par défaut) et en français. Les textes sont écrits côte à côte dans le code, avec `I18n::tr("anglais", "français")` ([src/i18n.h](src/i18n.h)). Changer de langue recrée le cadran affiché avec les nouveaux textes. Seuls les boutons de langue gardent chacun le nom de leur langue (English, Français), pour être retrouvés sans lire l'autre. Les messages du port série restent en français.

### Unités

Le jeu envoie toujours des unités métriques. Les cadrans les convertissent au moment de les afficher, avec les fonctions de [src/units.h](src/units.h), quand les unités impériales sont choisies sur la page web :

| Grandeur | Métrique | Impérial |
| --- | --- | --- |
| Vitesse, échelles des compteurs | km/h | mph (fin d'échelle : 200 au lieu de 300, 80 au lieu de 120 pour la Fiat 500, 120 au lieu de 200 pour l'AstraDome, 240 au lieu de 360 pour la Pagani, 160 au lieu de 240 pour la C4, la Clio et la Delta, 160 au lieu de 260 pour l'IS 300, 140 au lieu de 220 pour la BMW E36 et la BX) |
| Distance parcourue | km | miles |
| Températures affichées en chiffres (C4, Digifiz, Pagani) | °C | °F |
| Pression du turbo (Sport, Delta, IS 300) | bar | psi (fin d'échelle de la Delta et de l'IS 300 : 18 au lieu de 1,2) |

Les jauges sans chiffres (eau, huile) et les seuils d'alerte ne changent pas. Sur la C4, les fenêtres de température gagnent un pixel de large en impérial, pour un troisième chiffre complet (230 °F). Changer d'unités recrée le cadran affiché.

### Heure

Les cadrans 911, BMW E36 (horloge à aiguilles), Digifiz et Pagani affichent l'heure, reçue d'un serveur NTP une fois le WiFi connecté. La page web permet de choisir ([src/clock.cpp](src/clock.cpp)) :

- le **serveur NTP** : `fr.pool.ntp.org` par défaut ;
- le **fuseau horaire**, en décalage par rapport à UTC (heure d'hiver) : UTC+01:00 par défaut ;
- l'**heure d'été** : aucune, Europe (par défaut), Amérique du Nord ou Australie.

Les réglages par défaut donnent l'heure de Paris. Ils sont convertis en fuseau POSIX (par exemple `STD-1DST,M3.5.0/2:00,M10.5.0/3:00`) et appliqués aussitôt, sans redémarrer. La page affiche l'heure de la carte, pour vérifier le réglage.

### Contraintes de mémoire

L'ESP32 utilisé n'a pas de PSRAM, et il ne reste qu'environ 60 Ko de RAM une fois l'écran et le WiFi démarrés. D'où plusieurs choix, commentés dans le code :

- couleurs sur 6 bits par composante (`PIXEL_COLOR_DEPTH_BITS=6`) et un seul tampon d'affichage, au lieu de deux ;
- LVGL réduit au strict nécessaire ([include/lv_conf.h](include/lv_conf.h)) : pas de thème, mémoire prise à la demande, tampon de dessin d'un quart d'écran ;
- le Digifiz, la Corvette C4, l'AstraDome et la BX dessinent leurs segments (barres, chiffres 7 segments : jusqu'à ~190) avec un seul objet LVGL : un objet par segment ne tiendrait pas en RAM. Ce moteur de segments (`Ui::Segments`) et son tableau sont communs à ces cadrans.

## Matériel

- une carte ESP32 classique (`esp32dev`), sans PSRAM ;
- deux dalles LED RGB HUB75 64×64 (puce FM6126A), chaînées côte à côte : 128×64 pixels ;
- une alimentation 5 V dimensionnée pour les dalles.

Le câblage est celui par défaut de la bibliothèque [ESP32-HUB75-MatrixPanel-DMA](https://github.com/mrcodetastic/ESP32-HUB75-MatrixPanel-DMA), avec la ligne d'adresse **E sur le GPIO 32** (obligatoire pour les dalles 64 lignes). La luminosité se règle avec le curseur de la page web : elle change pendant le glissement et est enregistrée en mémoire flash (NVS) au relâchement. Valeur par défaut : 40/255, dans [src/main.cpp](src/main.cpp).

## Installation

Le projet se compile avec [PlatformIO](https://platformio.org).

1. Copier [include/secrets.example.h](include/secrets.example.h) en `include/secrets.h` et y mettre le nom et le mot de passe du WiFi. Ce fichier n'est pas versionné.
2. Brancher l'ESP32 en USB et téléverser :
   ```
   pio run -t upload
   ```
   Le premier téléversement se fait forcément en USB, de même qu'un changement de table de partitions (`min_spiffs.csv`).
3. Les fois suivantes, la mise à jour peut se faire en WiFi (OTA) :
   ```
   pio run -e ota -t upload
   ```
   La carte s'annonce sous le nom `sim-racing-car-clusters.local`. Si ce nom ne répond pas, ajouter `--upload-port` suivi de l'adresse IP affichée au démarrage.
4. Dans BeamNG.drive, activer **OutGauge** dans les options du jeu et y saisir l'adresse IP de la carte et le port **4444**. L'écran d'attente de la carte affiche les deux. Pour que les cadrans s'éclairent aussi avec les feux de croisement, installer le mod (voir [Éclairage de nuit](#éclairage-de-nuit)).
5. Pour changer de cadran, de luminosité, de langue, d'unités ou de réglage de l'heure, ouvrir `http://<adresse IP de la carte>/` (ou `http://sim-racing-car-clusters.local/`) depuis un téléphone ou un PC du même réseau.

## Ajouter un cadran

1. Créer un fichier dans [src/dashboards/](src/dashboards/) sur le modèle des autres. Il définit une `Layout` avec :
   - un identifiant, enregistré en flash (ne plus le changer ensuite) ;
   - le nom affiché sur la page web, en anglais puis en français : `{"Sport", "Sport"}` ;
   - trois fonctions : `build()` crée les objets LVGL, `render()` les met à jour à chaque paquet, `reset()` est appelée en fin de partie ;
   - `true` en dernier si le cadran a un éclairage de nuit. Ses couleurs s'écrivent alors `dayNight(jour, nuit)`, et il est recréé quand les phares s'allument ou s'éteignent.
   Les textes qui changent selon la langue s'écrivent `I18n::tr("OIL", "HUI")`. Les valeurs reçues du jeu sont métriques : les convertir avec `Units::speed()`, `Units::temperature()`… avant de les afficher, et prévoir l'échelle du compteur dans les deux unités.
2. La déclarer dans [src/dashboards/ui.h](src/dashboards/ui.h) et l'ajouter à la liste `LAYOUTS` du même fichier. L'ordre de cette liste est celui de la page web, et le premier cadran est affiché par défaut. La carte et l'aperçu sur PC utilisent tous les deux cette liste.
3. Générer son aperçu (voir ci-dessous) et lui ajouter une section dans ce README.

[ui.h](src/dashboards/ui.h) fournit des outils communs : polices, couleurs, aiguilles, échelles rondes, compte-tours à échelle automatique, fenêtres LCD, segments d'afficheur (barregraphes, chiffres 7 segments).

## Générer les aperçus

Les images de ce README sont produites par [tools/preview/](tools/preview/). Ce petit programme compile les fichiers de `src/dashboards/` tels quels avec LVGL sur PC, leur envoie des données de conduite fixes, puis enregistre chaque image 128×64 en PNG avec un rendu « LED ».

Les images de `docs/` sont en anglais et en unités métriques ; `<identifiant>-night.png` montre l'éclairage de nuit des cadrans qui en ont un. Le même script écrit aussi [src/web-previews.h](src/web-previews.h) : les images à leur taille réelle (128×64, en palette, environ 2 Ko chacune), embarquées dans le firmware et servies par la page web. Il y ajoute les versions en français et en unités impériales, quand elles diffèrent de l'image que la page montrerait sinon. Ce fichier contient toujours tous les cadrans, même quand on n'en demande que quelques-uns. Après avoir ajouté ou modifié un cadran, relancer le script puis recompiler : un cadran sans aperçu apparaît sur la page avec son nom seul.

```
pio pkg install                            # une fois : télécharge LVGL et Adafruit GFX
python tools/preview/generate.py           # écrit docs/<identifiant>.png pour chaque cadran, et src/web-previews.h
python tools/preview/generate.py porsche-911-996 bmw-serie3-e46   # seulement ces cadrans dans docs/ (src/web-previews.h : tous)
```

La commande `pio run -t previews` fait la même chose. On la trouve aussi dans la barre latérale de PlatformIO : *Project Tasks › esp32-dev › Custom › Apercus des cadrans*.

Avec Claude Code, le skill `dashboard-previews` ([.claude/skills/](.claude/skills/dashboard-previews/SKILL.md)) régénère les images, les vérifie une à une et met à jour ce README.

Il faut CMake et un compilateur C/C++ : Visual Studio sous Windows, gcc ou clang ailleurs. Le script Python n'a aucune dépendance. Les données utilisées sont dans `drivingData()` de [preview.cpp](tools/preview/preview.cpp), et l'heure est fixée à 14:32.

## Organisation du code

| Fichier | Rôle |
|---|---|
| [src/main.cpp](src/main.cpp) | Initialisation des dalles, messages de démarrage et d'attente, boucle principale |
| [src/outgauge.h](src/outgauge.h), [outgauge.cpp](src/outgauge.cpp), [outgauge-decode.cpp](src/outgauge-decode.cpp) | Réception et décodage de la télémétrie du jeu |
| [src/dashboard.h](src/dashboard.h), [dashboard.cpp](src/dashboard.cpp) | Liaison LVGL ↔ dalles, liste des cadrans, choix enregistré en flash |
| [src/dashboards/](src/dashboards/) | Les cadrans (`sport`, `porsche-911-996`, `bmw-serie3-e46`, `bmw-serie3-e36`, `volkswagen-golf-mk2-digifiz`, `chevrolet-corvette-c4`, `fiat-500-veglia`, `pagani-huayra`, `renault-clio-2-rs`, `lancia-delta-integrale`, `lexus-is300`, `chrysler-astradome`, `citroen-bx`) et les outils communs (`ui`) |
| [src/web.cpp](src/web.cpp) | Page web de choix du cadran, de la luminosité, de la langue, des unités et de l'heure (port 80) |
| [src/i18n.h](src/i18n.h), [i18n.cpp](src/i18n.cpp) | Langue des textes (anglais ou français), enregistrée en flash |
| [src/units.h](src/units.h), [units.cpp](src/units.cpp) | Unités affichées (métriques ou impériales) et conversions, enregistrées en flash |
| [src/clock.h](src/clock.h), [clock.cpp](src/clock.cpp) | Heure NTP : serveur, fuseau et heure d'été, enregistrés en flash |
| [src/web-previews.h](src/web-previews.h) | Aperçus des cadrans pour la page web (généré par `tools/preview/generate.py`) |
| [src/wifi-ota.cpp](src/wifi-ota.cpp) | Connexion WiFi, mises à jour par le réseau, démarrage de l'heure NTP |
| [include/lv_conf.h](include/lv_conf.h) | Configuration de LVGL |
| [tools/preview/](tools/preview/) | Aperçus des cadrans sur PC |
| [tools/beamng-mod/](tools/beamng-mod/) | Mod BeamNG.drive : ajoute les feux de croisement à la télémétrie |
