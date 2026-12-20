# Apercu des tableaux de bord sur PC. Utilise LVGL et Adafruit GFX telecharges par PlatformIO :
# lancer une premiere fois `pio run` (ou `pio pkg install`) a la racine du projet.
# Le plus simple : python tools/preview/generate.py
cmake_minimum_required(VERSION 3.16)
project(dashboard_preview C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)
set(LIBDEPS ${ROOT}/.pio/libdeps/esp32-dev CACHE PATH "Bibliotheques telechargees par PlatformIO")
set(LVGL_DIR ${LIBDEPS}/lvgl)
set(GFX_DIR "${LIBDEPS}/Adafruit GFX Library")

if(NOT EXISTS ${LVGL_DIR}/lvgl.h)
  message(FATAL_ERROR "LVGL introuvable dans ${LVGL_DIR} : lancer d'abord `pio pkg install` a la racine du projet")
endif()

# LVGL, configure par le meme lv_conf.h que la carte
file(GLOB_RECURSE LVGL_SOURCES ${LVGL_DIR}/src/*.c)
add_library(lvgl STATIC ${LVGL_SOURCES})
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE)
target_include_directories(lvgl PUBLIC ${ROOT}/include ${LVGL_DIR})
if(MSVC)
  target_compile_options(lvgl PRIVATE /w)
else()
  target_compile_options(lvgl PRIVATE -w)
endif()

# Le code des tableaux de bord, tel quel : tous les fichiers de src/dashboards
# (CONFIGURE_DEPENDS : un nouveau fichier est pris en compte sans effacer build/)
file(GLOB DASHBOARD_SOURCES CONFIGURE_DEPENDS ${ROOT}/src/dashboards/*.cpp)
add_executable(preview preview.cpp ${DASHBOARD_SOURCES})
# compat/ avant Adafruit GFX : son Adafruit_GFX.h remplace celui de la bibliotheque (Arduino)
target_include_directories(preview PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/compat ${GFX_DIR})
target_link_libraries(preview PRIVATE lvgl)
if(MSVC)
  target_compile_options(preview PRIVATE /FIcompat.h /utf-8 /D_CRT_SECURE_NO_WARNINGS)
else()
  target_compile_options(preview PRIVATE -include compat.h)
  target_link_libraries(preview PRIVATE m)
endif()
