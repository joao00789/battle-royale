#!/bin/bash
# Compila e roda o teste offscreen no PC (precisa de: g++, libgles-dev, libegl-dev, Mesa). Uso: tools/offscreen/build.sh [saida_prefixo]
set -e
cd "$(dirname "$0")/../.."
mkdir -p /tmp/brtest
g++ -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter \
  -Itools/offscreen/fake -Iengine -Igame \
  tools/offscreen/offscreen_test.cpp \
  engine/renderer/Renderer.cpp engine/renderer/Mesh.cpp engine/renderer/MeshBuilder.cpp engine/renderer/Shader.cpp \
  $(ls engine/renderer/Texture.cpp 2>/dev/null) $(ls engine/platform/Assets*.cpp 2>/dev/null | grep -v android || true) \
  game/world/World.cpp game/world/MapEdit.cpp game/world/TerrainMesh.cpp game/assets/ProceduralModels.cpp game/camera/OrbitCamera.cpp game/player/Player.cpp \
  -lEGL -lGLESv2 -o /tmp/brtest/offscreen_test
MESA_GL_VERSION_OVERRIDE=3.0 /tmp/brtest/offscreen_test "${1:-/tmp/brtest/shot}" ${2:-1280} ${3:-720}
