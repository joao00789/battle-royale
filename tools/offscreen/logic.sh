#!/bin/bash
# Testes de logica no PC (sem GPU): colisao, entrada nas casas, piso, camera. Uso: tools/offscreen/logic.sh
set -e
cd "$(dirname "$0")/../.."
mkdir -p /tmp/brtest
g++ -std=c++17 -O2 -Wall -Wextra -Itools/offscreen/fake -Iengine -Igame tools/offscreen/logic_test.cpp \
  game/world/World.cpp game/world/MapEdit.cpp game/assets/ProceduralModels.cpp engine/renderer/MeshBuilder.cpp game/player/Player.cpp game/camera/OrbitCamera.cpp \
  -o /tmp/brtest/logic_test
/tmp/brtest/logic_test
