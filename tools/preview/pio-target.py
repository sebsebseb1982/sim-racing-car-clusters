# Cible PlatformIO "previews" : genere les apercus des tableaux de bord (docs/<id>.png).
#   pio run -t previews
# ou, dans la barre laterale PlatformIO : Project Tasks > esp32-dev > Custom > Apercus des cadrans.
# Pour quelques tableaux seulement : python tools/preview/generate.py porsche-911-996 bmw-serie3-e46
Import("env")  # noqa: F821 (fourni par PlatformIO)

env.AddCustomTarget(  # noqa: F821
    name="previews",
    dependencies=None,
    actions=['"$PYTHONEXE" "$PROJECT_DIR/tools/preview/generate.py"'],
    title="Apercus des cadrans",
    description="Genere docs/<id>.png a partir du code des cadrans (CMake et un compilateur C/C++ requis)",
)
