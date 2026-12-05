#!/usr/bin/env bash
# Сборка Windows .exe кросс-компилятором zig (без установки UE/мингв).
# Требуется: python3, pip install ziglang, git (для клонирования raylib при первом запуске).
# Собирает две игры: ЗАХВАТ (src/) и ПАУТИНЩИК (spider/).
set -euo pipefail
cd "$(dirname "$0")"

PY=${PYTHON:-python3}
ZIG="$PY -m ziglang"
TARGET=x86_64-windows-gnu
RAYLIB_TAG=5.5
RL_DIR=third_party/raylib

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

CXXFLAGS=(-target "$TARGET" -O2 -std=c++17 -DPLATFORM_DESKTOP -DGRAPHICS_API_OPENGL_33
          -I"$RL_SRC" -w)

# линковка: $1 = список объектов игры, $2 = выходной exe (ascii), $3 = кириллическое имя
link_exe() {
  echo ">> линковка $2 ..."
  # shellcheck disable=SC2086
  $ZIG c++ -target "$TARGET" -O2 \
    build/rcore.o build/rshapes.o build/rtextures.o build/rtext.o build/rmodels.o \
    build/raudio.o build/utils.o build/rglfw.o $1 -o "$2" \
    -Wl,--subsystem,windows \
    -lopengl32 -lgdi32 -lwinmm -lshell32 -lole32 -luuid -lwinspool -limm32 -lversion -lgdiplus
  rm -f "${2%.exe}.pdb"
}

# 4) ЗАХВАТ (src/)
echo "== ЗАХВАТ =="
for f in main sim font_data; do
  echo ">> c++ src/$f.cpp"
  # shellcheck disable=SC2086
  $ZIG c++ "${CXXFLAGS[@]}" -Isrc -c "src/$f.cpp" -o "build/z_$f.o"
done
link_exe "build/z_main.o build/z_sim.o build/z_font_data.o" "dist/CaptureZone.exe"
cp dist/CaptureZone.exe "dist/ЗАХВАТ.exe"

# 5) ПАУТИНЩИК (spider/)
echo "== ПАУТИНЩИК =="
for f in main sim; do
  echo ">> c++ spider/$f.cpp"
  # shellcheck disable=SC2086
  $ZIG c++ "${CXXFLAGS[@]}" -Ispider -Isrc -c "spider/$f.cpp" -o "build/w_$f.o"
done
link_exe "build/w_main.o build/w_sim.o build/z_font_data.o" "dist/WebSlinger.exe"
cp dist/WebSlinger.exe "dist/ПАУТИНЩИК.exe"

rm -f dist/*.pdb
echo "Готово:"
du -h dist/*.exe
