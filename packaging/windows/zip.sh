#!/bin/sh
# Portables Windows-ZIP per Cross-Build mit llvm-mingw (SDL3 und C++-Laufzeit statisch).
# Aufruf: packaging/windows/zip.sh /pfad/zu/llvm-mingw [x86_64|aarch64]
# Ergebnis: build-win-<arch>/Bi-Fi_2-<Version>-windows-<arch>.zip. Enthält keine Originaldaten.
# SDL3: FetchContent; mit -DFETCHCONTENT_SOURCE_DIR_SDL3=… in CMAKE_ARGS eine vorhandene Quelle.
set -e
cd "$(dirname "$0")/../.."
[ -d "$1" ] || { echo "Aufruf: $0 LLVM_MINGW [x86_64|aarch64]"; exit 2; }
arch=${2:-x86_64}
b=build-win-$arch
cmake -S . -B "$b" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBIFI_WERROR=ON \
    -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/llvm-mingw.cmake -DLLVM_MINGW="$1" \
    -DBIFI_MINGW_ARCH="$arch" $CMAKE_ARGS
cmake --build "$b" --target bifi2
ver=$(sed -n 's/^project(bifi2 VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
name=Bi-Fi_2-$ver-windows-$arch
d="$b/$name"
rm -rf "$d" "$b/$name.zip"
mkdir -p "$d/licenses"
cp "$b/bifi2.exe" "$d/"
"$1/bin/llvm-strip" "$d/bifi2.exe"
cp README.md "$d/README.md"
cp LICENSE "$d/licenses/LICENSE.bifi2"
cp third_party/nuked-opl3/LICENSE "$d/licenses/LICENSE.nuked-opl3"
cp third_party/imgui/LICENSE.txt "$d/licenses/LICENSE.imgui"
cp src/platform/fonts/OFL.txt "$d/licenses/LICENSE.noto-sans"
sdl=$(find "$b/_deps" -maxdepth 2 -name LICENSE.txt -path '*sdl3-src*' | head -1)
[ -z "$sdl" ] && sdl=$(sed -n 's/^FETCHCONTENT_SOURCE_DIR_SDL3:PATH=//p' "$b/CMakeCache.txt")/LICENSE.txt
cp "$sdl" "$d/licenses/LICENSE.SDL3"
(cd "$b" && 7z a -tzip -bso0 "$name.zip" "$name")
echo "$b/$name.zip"
