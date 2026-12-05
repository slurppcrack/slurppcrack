#!/usr/bin/env bash
# Сборка Windows .exe кросс-компилятором zig (без установки UE/мингв).
# Требуется: python3, pip install ziglang, git (для клонирования raylib при первом запуске).
set -euo pipefail
cd "$(dirname "$0")"

PY=${PYTHON:-python3}
ZIG="$PY -m ziglang"
TARGET=x86_64-windows-gnu
RAYLIB_TAG=5.5
RL_DIR=third_party/raylib
OUT=dist/ЗАХВАТ.exe
OUT_ASCII=dist/CaptureZone.exe

mkdir -p build "$RL_DIR" dist

# 1) font_data.cpp (встроенный шрифт с кириллицей)
if [ ! -f src/font_data.cpp ] || [ tools/gen_font.py -nt src/font_data.cpp ]; then
  "$PY" tools/gen_font.py
fi

# 2) raylib (только src, без лишнего)
if [ ! -f "$RL_DIR/src/raylib.h" ]; then
  echo ">> клонирую raylib $RAYLIB_TAG..."
  rm -rf "$RL_DIR"
  git clone --depth 1 --branch "$RAYLIB_TAG" https://github.com/raysan5/raylib.git "$RL_DIR"
fi

# 3) объекты raylib
RL_SRC="$RL_DIR/src"
CFLAGS=(-target "$TARGET" -O2 -std=c99 -DPLATFORM_DESKTOP -DGRAPHICS_API_OPENGL_33
        -I"$RL_SRC" -I"$RL_SRC/external/glfw/include" -w)
for f in rcore rshapes rtextures rtext rmodels raudio utils rglfw; do
  if [ ! -f "build/$f.o" ] || [ "$RL_SRC/$f.c" -nt "build/$f.o" ]; then
    echo ">> cc $f.c"
    # shellcheck disable=SC2086
    $ZIG cc "${CFLAGS[@]}" -c "$RL_SRC/$f.c" -o "build/$f.o"
  fi
done

# 4) объекты игры (C++)
CXXFLAGS=(-target "$TARGET" -O2 -std=c++17 -DPLATFORM_DESKTOP -DGRAPHICS_API_OPENGL_33
          -I"$RL_SRC" -Isrc -w)
for f in main sim font_data; do
  echo ">> c++ $f.cpp"
  # shellcheck disable=SC2086
  $ZIG c++ "${CXXFLAGS[@]}" -c "src/$f.cpp" -o "build/$f.o"
done

# 5) линковка (GUI-подсистема, без консоли)
echo ">> линковка..."
# shellcheck disable=SC2086
$ZIG c++ -target "$TARGET" -O2 \
  build/*.o -o "$OUT_ASCII" \
  -Wl,--subsystem,windows \
  -lopengl32 -lgdi32 -lwinmm -lshell32 -lole32 -luuid -lwinspool -limm32 -lversion -lgdiplus
rm -f dist/*.pdb

cp "$OUT_ASCII" "$OUT"
echo "Готово: $OUT_ASCII ($(du -h "$OUT_ASCII" | cut -f1))"
