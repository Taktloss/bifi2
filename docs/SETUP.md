# Arbeitsumgebung (reproduzierbar)

Host: Nobara Linux 44 (Fedora-basiert), x86_64. Kein `sudo` nötig – alle
Werkzeuge liegen unter `~/.local` (Stand 2026-10-23).

## Bereits vorhanden (System)

| Werkzeug | Version | Zweck |
|---|---|---|
| git, gcc, g++, clang, cmake | Distribution | Build, Versionierung |
| python3 | 3.14.7 | Analyse-Skripte in `tools/re/` |
| objdump, xxd, file, 7z, unzip | Distribution | Grundanalyse; `unzip` entpackt auch PKZIP-„Implode“ |
| dosbox (dosbox-staging) | 0.82.2 | Referenzlauf (ohne Debugger) |

## Selbst installiert

### Python-Pakete (`pip install --user`)
```sh
pip install --user capstone   # 5.0.7  – 16-Bit-Disassembler für tools/re/mz.py
pip install --user unicorn    # 2.1.4  – CPU-Emulation für tools/re/verify_unpack.py
```
Hinweis: Skripte, die diese Pakete brauchen, **nicht** mit `python3 -I` starten
(das blendet die User-Site aus).

### deark (Entpacker für PKLITE/LZEXE u. v. m.)
```sh
git clone --depth 1 https://github.com/jsummers/deark.git ~/.local/src/deark
make -C ~/.local/src/deark -j16 && cp ~/.local/src/deark/deark ~/.local/bin/
```
Verwendeter Commit: `c19b47c80a5ff8a7b41eb4f578e1afdda99202a2` (deark 1.7.3-1).

### JDK 25 (für Ghidra 12.2, verlangt `application.java.min=25`)
```sh
cd ~/.local/opt
curl -L -o jdk25.tgz "https://api.adoptium.net/v3/binary/latest/25/ga/linux/x64/jdk/hotspot/normal/eclipse"
tar xzf jdk25.tgz && rm jdk25.tgz        # -> ~/.local/opt/jdk-25.0.5+8
```
SHA-256 des verwendeten Archivs: `68982529869257d0ee6b824ec5aa270ff8b118bb438670da0b97ebdab178d7fb`.
Das System-Java (`/usr/bin/java`, nur JRE) reicht nicht.

### Ghidra 12.2
Das installierte Flatpak `org.ghidra_sre.Ghidra` kann **nicht** headless laufen
(„Cannot launch from repo…“), daher das offizielle Release:
```sh
cd ~/.local/opt
curl -L -o ghidra.zip https://github.com/NationalSecurityAgency/ghidra/releases/download/Ghidra_12.2_build/ghidra_12.2_PUBLIC_20261016.zip
unzip -q ghidra.zip && rm ghidra.zip
sed -i "s|^JAVA_HOME_OVERRIDE=.*|JAVA_HOME_OVERRIDE=$HOME/.local/opt/jdk-25.0.5+8|" \
    ghidra_12.2_PUBLIC/support/launch.properties
```
SHA-256 `ghidra.zip`: `2c2cd776db3c1f6a097ba418922378ac3649cadd5e844a6f5f088ae628a7be67`.

Headless-Aufrufe laufen über `re/ghidra.sh <projekt> <programm> <Skript.java> [args]`;
Ghidra-Projekte liegen in `re/private/ghidra/` (nicht versioniert).

### Turbo C 2.01 (nur Bibliotheken für Signaturabgleich)
Von Borland als „Antique Software“ kostenlos freigegeben; der Original-Link bei
Embarcadero ist tot, daher Internet Archive:
```sh
mkdir -p ~/.local/src/tc201 && cd ~/.local/src/tc201
curl -L -o tc201.zip https://archive.org/download/tc201_202505/tc201.zip
unzip -q tc201.zip    # Disk3/CL.LIB, C0L.OBJ, …
```
SHA-1 `tc201.zip`: `e884afd3063ce67b393d4281a40a3b217627d4db` (stimmt mit archive.org-Metadaten überein).
Wird **nicht** ins Repo übernommen.

## DOSBox-X mit Debugger + lokaler Steuer-Erweiterung
Für Laufzeitbeobachtungen am Original (Bilder, Speicher, Haltepunkte, Eingaben).
Benötigte Pakete (waren vorhanden): `sdl2-compat-devel SDL2_net-devel ncurses-devel
libpng-devel freetype-devel autoconf automake libtool`.
```sh
cd ~/.local/src && git clone --depth 1 https://github.com/joncampbell123/dosbox-x.git
cd dosbox-x    # getestet mit Commit 029bd65c5dcc7cdc7f2e14e35278620d9707d969
git apply ~/Projects/Bifi2/tools/dbx/patches/dosbox-x-mcp-erweiterung.patch
./autogen.sh
./configure --prefix=$HOME/.local/opt/dosbox-x --enable-sdl2 --enable-debug=heavy --disable-alsa-midi
make -j$(nproc) && make install
```
Zusätzlich gebraucht: `Xvfb`, Python-Pakete `pillow` (für PNG), `pip install --user pyte pexpect
numpy` (optional). Bedienung: `tools/dbx/README.md`.

## Noch offen / geplant
- Optional `sudo dnf install rizin nasm` (beides in den Nobara-Repos verfügbar) –
  bisher nicht nötig, capstone + Ghidra decken alles ab.

## Spieldaten lokal vorbereiten
Siehe `docs/formats/pak.md`. Kurzfassung (alles landet in `re/private/`, gitignored):
```sh
tools/re/unpak.py "Bi-Fi 2 - Action in Hollywood/BIFI.PAK" re/private/pak/BIFI.ZIP
(cd re/private && mkdir -p game && cd game && unzip -o ../pak/BIFI.ZIP)
for n in XP00 XP01 PSMCFG4; do l=$(echo $n | tr A-Z a-z)
  tools/re/unparsec.py re/private/game/$n.EXE re/private/unpacked/$l.lz91.exe
  deark -m lzexe -od re/private/unpacked -o $l re/private/unpacked/$l.lz91.exe
  mv re/private/unpacked/$l.000.exe re/private/unpacked/$l.unp.exe
  tools/re/verify_unpack.py re/private/game/$n.EXE re/private/unpacked/$l.unp.exe
done
```

## Port bauen und starten
```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release   # lädt SDL3 3.4.16, falls nicht installiert
cmake --build build
BIFI_DATA="/pfad/zum/ordner/mit/BIFI.PAK" ./build/bifi_tests   # ohne BIFI_DATA werden Datentests übersprungen
./build/bifi2 --data "/pfad/zum/ordner/mit/BIFI.PAK"            # oder ohne Angabe: Ordnerdialog
```
Alternativ mit Presets (Warnungen als Fehler): `cmake --preset debug && cmake --build
--preset debug` (Verzeichnis `build-debug/`), ebenso `release`, `clang`, `asan`
(ASan/UBSan mit Clang); `tests/check.sh asan` baut und prüft alles ([TESTING.md](TESTING.md)).
Ohne weitere Optionen startet das Spiel wie `BIFI.BAT`: Intro, Menü, dann die Engine.
`--arg /JUKEBOX` gibt den Jukebox-Schalter mit, `--help` zeigt die Entwicklungsoptionen.
Der gewählte Ordner wird in `bifi2.cfg` im Benutzerverzeichnis gemerkt
(Linux: `~/.local/share/bifi2/bifi2/`). Spieldaten werden nie kopiert.
