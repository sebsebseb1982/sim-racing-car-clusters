"""Genere les apercus des tableaux de bord (docs/<id>.png, et docs/<id>-night.png pour ceux qui ont un
eclairage de nuit) a partir du vrai code des cadrans,
ainsi que src/web-previews.h : les memes images en 128x64, embarquees pour la page web.
docs/ est en anglais et en unites metriques (les reglages par defaut) ; la page web a aussi
les images dans les autres langues et unites, quand elles sont differentes.

    python tools/preview/generate.py            # tous les tableaux
    python tools/preview/generate.py porsche-911-996 bmw-serie3-e46    # seulement ceux-la (identifiants des Layout)
    pio run -t previews                         # la meme chose depuis PlatformIO

Il faut CMake, un compilateur C/C++ (Visual Studio, gcc ou clang) et les bibliotheques
telechargees par PlatformIO (`pio pkg install` ou `pio run` a la racine du projet).
Aucune dependance Python : le PNG est ecrit avec zlib.
"""
import argparse
import shutil
import struct
import subprocess
import sys
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
BUILD = HERE / "build"
DOCS = ROOT / "docs"

LANGUAGES = ("en", "fr")  # le premier : langue par defaut, celle de docs/
UNITS = ("metric", "imperial")  # le premier : unites par defaut, celles de docs/
# Toutes les combinaisons, les reglages par defaut d'abord (voir pick())
VARIANTS = [(lang, units) for units in UNITS for lang in LANGUAGES]
SCALE = 6           # pixels d'image par LED
RADIUS = 2.7        # rayon d'une LED, en pixels d'image
MARGIN = 2          # bord noir autour de la dalle, en LED
LED_OFF = (16, 16, 16)  # LED eteinte, a peine visible
BACKGROUND = (4, 4, 4)


def build():
    subprocess.run(["cmake", "-S", str(HERE), "-B", str(BUILD)], check=True)
    subprocess.run(["cmake", "--build", str(BUILD), "--config", "Release", "--parallel"], check=True)
    for name in ("Release/preview.exe", "preview.exe", "preview"):
        exe = BUILD / name
        if exe.exists():
            return exe
    sys.exit("Executable preview introuvable dans " + str(BUILD))


def read_ppm(path):
    data = path.read_bytes()
    parts = data.split(maxsplit=3)  # P6, largeur, hauteur, puis 255 et les pixels
    width, height = int(parts[1]), int(parts[2])
    pixels = data[-width * height * 3:]  # les pixels peuvent commencer par un octet "blanc"
    return width, height, pixels


def led_mask():
    """Couverture (0..1) de chaque pixel d'une cellule par le disque de la LED, anticrenele."""
    sub = 4
    center = SCALE / 2
    mask = []
    for y in range(SCALE):
        row = []
        for x in range(SCALE):
            inside = 0
            for sy in range(sub):
                for sx in range(sub):
                    dx = x + (sx + 0.5) / sub - center
                    dy = y + (sy + 0.5) / sub - center
                    inside += dx * dx + dy * dy <= RADIUS * RADIUS
            row.append(inside / (sub * sub))
        mask.append(row)
    return mask


def render_leds(width, height, pixels):
    mask = led_mask()
    out_w = (width + 2 * MARGIN) * SCALE
    out_h = (height + 2 * MARGIN) * SCALE
    background_row = bytes(BACKGROUND) * out_w
    rows = [bytearray(background_row) for _ in range(out_h)]
    for y in range(height):
        for x in range(width):
            i = (y * width + x) * 3
            color = tuple(pixels[i:i + 3])
            if color == (0, 0, 0):
                color = LED_OFF
            ox = (x + MARGIN) * SCALE
            oy = (y + MARGIN) * SCALE
            for my in range(SCALE):
                row = rows[oy + my]
                for mx in range(SCALE):
                    a = mask[my][mx]
                    j = (ox + mx) * 3
                    for c in range(3):
                        row[j + c] = int(BACKGROUND[c] + (color[c] - BACKGROUND[c]) * a + 0.5)
    return out_w, out_h, rows


def png_chunk(kind, body):
    return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))


def write_png(path, width, height, rows):
    raw = b"".join(b"\x00" + bytes(row) for row in rows)
    png = b"\x89PNG\r\n\x1a\n"
    png += png_chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
    png += png_chunk(b"IDAT", zlib.compress(raw, 9))
    png += png_chunk(b"IEND", b"")
    path.write_bytes(png)


def small_png(width, height, pixels):
    """Image a la taille de la dalle, une couleur par pixel : en palette si possible (le plus leger)."""
    colors = sorted({pixels[i:i + 3] for i in range(0, len(pixels), 3)})
    if len(colors) <= 256:
        index = {c: i for i, c in enumerate(colors)}
        data = bytes(index[pixels[i:i + 3]] for i in range(0, len(pixels), 3))
        header = struct.pack(">IIBBBBB", width, height, 8, 3, 0, 0, 0)
        palette = png_chunk(b"PLTE", b"".join(colors))
        stride = width
    else:
        data, header, palette, stride = pixels, struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0), b"", width * 3
    raw = b"".join(b"\x00" + data[y * stride:(y + 1) * stride] for y in range(height))
    return (b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", header) + palette
            + png_chunk(b"IDAT", zlib.compress(raw, 9)) + png_chunk(b"IEND", b""))


def variant_dir(frames, lang, units):
    return frames / ("%s-%s" % (lang, units))


def pick(entries, lang, units):
    """Image servie pour une langue et des unites, parmi celles d'un tableau : meme regle que
    findPreview() dans src/web.cpp. Sont acceptees la langue demandee ou celle par defaut, les unites
    demandees ou celles par defaut ; la langue compte plus que les unites."""
    best, best_score = None, -1
    for entry in entries:
        if entry["lang"] not in (lang, LANGUAGES[0]) or entry["units"] not in (units, UNITS[0]):
            continue
        score = 2 * (entry["lang"] == lang) + (entry["units"] == units)
        if score > best_score:
            best, best_score = entry, score
    return best


def write_web_header(frames):
    """src/web-previews.h : les apercus 128x64 de tous les tableaux, servis par la page web (web.cpp).
    Une image par tableau avec les reglages par defaut, plus une par autre langue ou autres unites si
    l'image que la page choisirait sinon (pick()) est differente."""
    lines = [
        "// Genere par tools/preview/generate.py (pio run -t previews) : ne pas modifier a la main.",
        "// Apercus 128x64 des tableaux de bord, en PNG, pour la page web (web.cpp).",
        "#pragma once",
        "#include <stddef.h>",
        "#include <stdint.h>",
        "",
        "namespace WebPreviews {",
        "",
        "struct Image {",
        "  const char* id;       // identifiant de la Layout",
        "  const char* lang;     // \"%s\", ou une autre langue si les textes du tableau y sont differents" % LANGUAGES[0],
        "  const char* units;    // \"%s\", ou d'autres unites si le tableau y est different" % UNITS[0],
        "  const char* version;  // CRC du PNG : change avec l'image, pour le cache du navigateur",
        "  const uint8_t* png;",
        "  size_t size;",
        "};",
        "",
    ]
    entries = []
    total = 0
    for ppm in sorted(variant_dir(frames, *VARIANTS[0]).glob("*.ppm")):
        kept = []  # images de ce tableau deja retenues
        for lang, units in VARIANTS:
            png = small_png(*read_ppm(variant_dir(frames, lang, units) / ppm.name))
            fallback = pick(kept, lang, units)
            if fallback is not None and fallback["png"] == png:
                continue  # la page trouverait deja la meme image
            kept.append({"lang": lang, "units": units, "png": png})
            total += len(png)
            name = "PNG_%d" % len(entries)
            lines.append("// %s (%s, %s), %d octets" % (ppm.stem, lang, units, len(png)))
            lines.append("static const uint8_t %s[] = {" % name)
            for i in range(0, len(png), 20):
                lines.append("  " + ",".join("0x%02x" % b for b in png[i:i + 20]) + ",")
            lines.append("};")
            entries.append('  {"%s", "%s", "%s", "%08x", %s, sizeof(%s)},'
                           % (ppm.stem, lang, units, zlib.crc32(png), name, name))
    lines += ["", "inline const Image IMAGES[] = {"] + entries + ["};", "", "}  // namespace WebPreviews", ""]
    header = ROOT / "src" / "web-previews.h"
    header.write_text("\n".join(lines), newline="\n")
    print("%s (%d apercus, %d octets)" % (header.relative_to(ROOT), len(entries), total))


def main():
    parser = argparse.ArgumentParser(description="Apercus des tableaux de bord dans docs/")
    parser.add_argument("ids", nargs="*", help="identifiants des tableaux a generer (tous par defaut)")
    args = parser.parse_args()

    exe = build()
    frames = BUILD / "frames"
    shutil.rmtree(frames, ignore_errors=True)  # pas de reste d'un tableau supprime ou renomme
    frames.mkdir()
    # Toujours tous les tableaux, dans chaque langue et chaque systeme d'unites : la page web a besoin
    # de chacun ; les ids ne limitent que docs/
    for lang, units in VARIANTS:
        out = variant_dir(frames, lang, units)
        out.mkdir()
        cmd = [str(exe), str(out), "--lang", lang, "--units", units]
        if subprocess.run(cmd, stdout=subprocess.DEVNULL).returncode != 0:
            sys.exit(1)
    # Eclairage de nuit : pour docs/ seulement, la page web montre les cadrans de jour
    night = frames / "night"
    night.mkdir()
    if subprocess.run([str(exe), str(night), "--night"], stdout=subprocess.DEVNULL).returncode != 0:
        sys.exit(1)
    docs_frames = variant_dir(frames, *VARIANTS[0])
    known = sorted(ppm.stem for ppm in docs_frames.glob("*.ppm"))
    unknown = [i for i in args.ids if i not in known]
    if unknown:
        sys.exit("Tableau inconnu : %s. Identifiants : %s" % (", ".join(unknown), " ".join(known)))
    DOCS.mkdir(exist_ok=True)
    for folder, suffix in ((docs_frames, ""), (night, "-night")):
        for ppm in sorted(folder.glob("*.ppm")):
            if args.ids and ppm.stem not in args.ids:
                continue
            width, height, pixels = read_ppm(ppm)
            out_w, out_h, rows = render_leds(width, height, pixels)
            png = DOCS / (ppm.stem + suffix + ".png")
            write_png(png, out_w, out_h, rows)
            print(png.relative_to(ROOT))
    write_web_header(frames)


if __name__ == "__main__":
    main()
