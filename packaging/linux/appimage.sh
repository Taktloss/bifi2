#!/bin/sh
# AppImage bauen: Release-Build mit statisch eingebundenem SDL3 (FetchContent), AppDir,
# dann appimagetool. Aufruf: packaging/linux/appimage.sh [APPIMAGETOOL]
# Ergebnis: build-appimage/Bi-Fi_2-<Version>-x86_64.AppImage. Enthält keine Originaldaten.
# Hinweis: Das AppImage läuft nur mit einer glibc mindestens so neu wie die des Baurechners.
set -e
cd "$(dirname "$0")/../.."
tool=${1:-${APPIMAGETOOL:-appimagetool}}
b=build-appimage
cmake -S . -B "$b" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBIFI_WERROR=ON \
    -DCMAKE_DISABLE_FIND_PACKAGE_SDL3=ON -DBIFI_FETCH_SDL=ON
cmake --build "$b" --target bifi2
ver=$(sed -n 's/^project(bifi2 VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
app="$b/AppDir"
rm -rf "$app"
mkdir -p "$app/usr/bin" "$app/usr/lib" "$app/usr/share/applications" \
    "$app/usr/share/icons/hicolor/256x256/apps" "$app/usr/share/doc/bifi2"
cp "$b/bifi2" "$app/usr/bin/"
strip "$app/usr/bin/bifi2"
cp packaging/linux/AppRun "$app/"
cp packaging/linux/bifi2.desktop "$app/"
cp packaging/linux/bifi2.desktop "$app/usr/share/applications/"
cp packaging/linux/bifi2.png "$app/"
cp packaging/linux/bifi2.png "$app/usr/share/icons/hicolor/256x256/apps/"
cp README.md LICENSE "$app/usr/share/doc/bifi2/"
cp third_party/nuked-opl3/LICENSE "$app/usr/share/doc/bifi2/LICENSE.nuked-opl3"
cp third_party/imgui/LICENSE.txt "$app/usr/share/doc/bifi2/LICENSE.imgui"
cp src/platform/fonts/OFL.txt "$app/usr/share/doc/bifi2/LICENSE.noto-sans"
sdl=$(find "$b/_deps" -maxdepth 2 -name LICENSE.txt -path '*sdl3-src*' | head -1)
[ -n "$sdl" ] && cp "$sdl" "$app/usr/share/doc/bifi2/LICENSE.SDL3"
if ldd "$app/usr/bin/bifi2" | grep -q libSDL3; then
    echo "bifi2 hängt noch an libSDL3.so (statisches SDL3 erwartet)" >&2
    exit 1
fi
ARCH=x86_64 "$tool" "$app" "$b/Bi-Fi_2-$ver-x86_64.AppImage"
