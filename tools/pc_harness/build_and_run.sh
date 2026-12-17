#!/bin/bash
# Harness de teste no PC (NAO faz parte do APK). Roda o Renderer e o World reais com Mesa llvmpipe (GLES 3.x por software)
# e salva capturas PNG + roda os testes logicos. Requisitos: g++, libEGL/libGLESv2 (Mesa), headers Khronos GLES3/EGL/KHR
# e stb_image_write.h em $GLES_HEADERS (https://github.com/KhronosGroup/OpenGL-Registry e https://github.com/nothings/stb).
set -e
P="$(cd "$(dirname "$0")/../.." && pwd)"
H="${GLES_HEADERS:-$HOME/gles-headers}"
OUT="${1:-$P/tools/pc_harness/out}"; mkdir -p "$OUT"
export BR_ASSETS="$P/android/app/src/main/assets"; cd "$P/tools/pc_harness"
FLAGS="-std=c++17 -O1 -Wall -Wextra -Wno-unused-parameter -I$H -Ishim -I$P/engine -I$P/game"
SRC=$(find $P/engine $P/game -name '*.cpp' ! -path '*/platform/*')
g++ $FLAGS $SRC shot.cpp /usr/lib/x86_64-linux-gnu/libEGL.so.1 /usr/lib/x86_64-linux-gnu/libGLESv2.so.2 -lpthread -o "$OUT/shot"
LOGIC=$(find $P/game/world $P/game/water $P/game/vegetation $P/game/assets $P/game/player $P/game/character $P/game/gameplay $P/game/camera -name '*.cpp' ! -name 'VegetationRenderer.cpp' ! -name 'LeafParticles.cpp' ! -name 'CharacterRenderer.cpp' ! -name 'TerrainRenderer.cpp' ! -name 'WaterRenderer.cpp')
g++ $FLAGS tests.cpp $P/engine/renderer/MeshBuilder.cpp $P/engine/core/Assets.cpp $P/engine/input/TouchControls.cpp $P/engine/input/Settings.cpp $P/game/lobby/Profile.cpp $P/engine/net/NetClient.cpp $LOGIC -lpthread -o "$OUT/tests"
echo "== testes logicos"; "$OUT/tests"
echo "== capturas (QUALITY=0 baixa, 1 media, 2 alta)"; LIBGL_ALWAYS_SOFTWARE=1 "$OUT/shot" "$OUT"
