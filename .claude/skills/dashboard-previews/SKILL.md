---
name: dashboard-previews
description: Régénère et vérifie les aperçus PNG des cadrans (docs/<id>.png) à partir du vrai code de src/dashboards, puis met le README à jour. À utiliser quand l'utilisateur demande de générer, régénérer ou mettre à jour les aperçus, captures ou images des cadrans / tableaux de bord, ou après avoir ajouté, modifié, renommé ou supprimé un cadran.
---

# Aperçus des cadrans

Les images `docs/<id>.png` du README sont produites par `tools/preview/` : le code de
`src/dashboards/` est compilé tel quel avec LVGL sur PC (CMake), reçoit les données fixes de
`drivingData()` dans `tools/preview/preview.cpp`, et chaque image 128×64 est convertie en PNG
« LED » par `tools/preview/generate.py`. `<id>` est le premier champ de la `Layout` du cadran.
Le même script réécrit `src/web-previews.h` (les images 128×64 en PNG, embarquées pour la page
web de la carte), toujours pour tous les cadrans. Ce fichier généré se commite avec le reste.

Les cadrans qui ont un éclairage de nuit (`Layout::nightMode`) ont une seconde image,
`docs/<id>-night.png`, avec les feux de route allumés (option `--night` de l'aperçu). Elle n'est pas
dans `src/web-previews.h`. Ses images brutes sont dans `tools/preview/build/frames/night/`.

Les cadrans existent en anglais (langue par défaut) et en français (`I18n::tr` dans le code), en
unités métriques (par défaut) et impériales (`Units::` dans le code : mph, miles, °F, psi).
`docs/` est en anglais et en métrique. `src/web-previews.h` contient l'image par défaut de chaque
cadran, plus celles des autres langues et unités quand elles diffèrent de l'image que la page
choisirait sinon (`pick()` dans `generate.py`, `findPreview()` dans `src/web.cpp` : même règle).
Les images 128×64 brutes de chaque variante restent dans
`tools/preview/build/frames/<langue>-<unités>/` (`en-metric`, `fr-metric`, `en-imperial`, `fr-imperial`).

## 1. Préparer

- Les bibliothèques doivent avoir été téléchargées par PlatformIO : `.pio/libdeps/esp32-dev/lvgl`
  doit exister. Sinon, lancer `pio pkg install` à la racine du projet.
- Il faut CMake et un compilateur C/C++. Sous Windows, Visual Studio est trouvé par CMake sans
  autre réglage.
- Si un cadran a été **ajouté**, vérifier qu'il est déclaré (`extern const Layout ...`) et ajouté
  à la liste `LAYOUTS` dans `src/dashboards/ui.h`. Cette liste unique sert à la carte et à
  l'aperçu. Les fichiers `.cpp` de `src/dashboards/` sont pris par CMake sans rien modifier.

## 2. Générer

Depuis la racine du projet :

```
python tools/preview/generate.py            # tous les cadrans
python tools/preview/generate.py porsche-911-996 bmw-serie3-e46    # seulement ceux-là, pendant la mise au point d'un cadran
```

`pio run -t previews` fait la même chose que la première commande. La première compilation
construit les ~480 fichiers de LVGL (environ une minute) ; ensuite, seuls les cadrans modifiés
sont recompilés. Un identifiant inconnu est refusé avec la liste des identifiants valides.

**Si la compilation échoue** dans un cadran : les cadrans doivent rester portables (pas de
`millis()`, `Serial`, `Preferences`… dans `src/dashboards/`) ; le temps arrive par le paramètre
`nowMs` de `render()`. Corriger le cadran plutôt que l'outil. N'ajouter un bouchon dans
`tools/preview/compat/` que pour une fonction standard absente d'un compilateur
(exemple existant : `localtime_r` sous MSVC).

## 3. Vérifier chaque image

Ouvrir chaque PNG généré avec l'outil Read et le comparer au code du cadran et aux données de
`drivingData()` (3e, 112 km/h, 5 600 tr/min, turbo 0,8 bar, eau 92 °C, huile 72 °C, essence 62 %,
clignotant gauche et TC allumés, plus les feux de route sur les images de nuit ; heure fixée à 14:32 par `compat/compat.h`).
Chercher :

- du texte coupé, des chiffres qui se chevauchent ou qui sortent de leur fenêtre ;
- des aiguilles ou des barregraphes qui ne correspondent pas aux valeurs ;
- des voyants allumés ou éteints à tort ;
- des éléments qui débordent sur la jonction des deux dalles (x = 64) sans le vouloir ;
- un libellé anglais ou français, ou une valeur impériale (mph, °F sur trois chiffres, psi), qui ne
  tient pas à sa place ; une échelle en mph aux chiffres trop serrés. Pour voir une autre variante,
  la convertir depuis `tools/preview/build/frames/<langue>-<unités>/<id>.ppm` (fonctions
  `read_ppm`, `render_leds` et `write_png` de `generate.py`) dans un dossier temporaire.

Signaler ces défauts à l'utilisateur avec l'image concernée. Ne pas corriger le dessin d'un cadran
sans qu'il le demande : l'aperçu montre le code tel qu'il est.

Limites de l'aperçu, à ne pas prendre pour des défauts : les couleurs sont en RGB565 comme dans
LVGL, alors que la dalle affiche 6 bits par composante avec une luminosité de 40/255. La photo
réelle est donc moins saturée.

## 4. Mettre le README à jour

Le `README.md` a une section par cadran dans « Les cadrans », dans l'ordre de `LAYOUTS` :
un titre `###` avec le nom de la page web, l'image `![Nom](docs/<id>.png)`, celle de nuit
`![Nom, de nuit](docs/<id>-night.png)` s'il y en a une, puis une description
de ce que montre le cadran.

- **Cadran ajouté** : ajouter sa section, à sa place dans l'ordre, en décrivant ce que montre
  l'image. Tenir aussi à jour la liste des fichiers de cadrans dans « Organisation du code ».
- **Cadran renommé ou supprimé** : supprimer l'ancien `docs/<id>.png`, qui n'est plus généré,
  et mettre à jour ou retirer sa section.
- **`drivingData()` modifiée** : mettre à jour la phrase qui décrit les données au début de
  « Les cadrans », ainsi que la liste de l'étape 3 ci-dessus.
- L'image en tête du README est `docs/porsche-911-996.png` ; ne la changer que si l'utilisateur le demande.

## 5. Conclure

Dire quelles images ont changé (`git status docs/ src/web-previews.h`) ; rappeler qu'il faut
recompiler et téléverser le firmware pour que la page web montre les nouveaux aperçus et ce que la vérification a relevé.
Ne pas commiter sans demande.
