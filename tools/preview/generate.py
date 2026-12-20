"""Genere les apercus des tableaux de bord (docs/<id>.png) a partir du vrai code des cadrans.

    python tools/preview/generate.py            # tous les tableaux
    python tools/preview/generate.py 911 bmw    # seulement ceux-la (identifiants des Layout)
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


def write_png(path, width, height, rows):
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    raw = b"".join(b"\x00" + bytes(row) for row in rows)
    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw, 9))
    png += chunk(b"IEND", b"")
    path.write_bytes(png)


def main():
    parser = argparse.ArgumentParser(description="Apercus des tableaux de bord dans docs/")
    parser.add_argument("ids", nargs="*", help="identifiants des tableaux a generer (tous par defaut)")
    args = parser.parse_args()

    exe = build()
    frames = BUILD / "frames"
    shutil.rmtree(frames, ignore_errors=True)  # pas de reste d'un tableau supprime ou renomme
    frames.mkdir()
    if subprocess.run([str(exe), str(frames), *args.ids]).returncode != 0:
        sys.exit(1)
    DOCS.mkdir(exist_ok=True)
    for ppm in sorted(frames.glob("*.ppm")):
        width, height, pixels = read_ppm(ppm)
        out_w, out_h, rows = render_leds(width, height, pixels)
        png = DOCS / (ppm.stem + ".png")
        write_png(png, out_w, out_h, rows)
        print(png.relative_to(ROOT))


if __name__ == "__main__":
    main()
