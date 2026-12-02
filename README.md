# Bi-Fi 2 – Action in Hollywood: Source Port

Native Neuimplementierung des DOS-Adventures *Bi-Fi 2 – Action in Hollywood* (1994, The Art
Department) in C++20 mit SDL3. Ziel ist exaktes Originalverhalten: Spiellogik, Zeitverhalten,
Zufall, Grafik und Ton werden aus dem Original abgeleitet und per Differenztest gegen den
emulierten Originalcode geprüft ([docs/TESTING.md](docs/TESTING.md)).

Das Repository enthält **keine** Daten des Originals. Zum Spielen wird eine legale Kopie des
Spiels gebraucht; der Port liest die Originaldateien zur Laufzeit.

Stand: Das Spiel ist von Anfang bis Ende spielbar (Intro, Menü, alle Räume, Labyrinth,
Abspann, Speichern/Laden, Musik und Soundeffekte über eine nachgebildete Sound-Blaster-Karte).
Arbeitsstand im Detail: [docs/PROGRESS.md](docs/PROGRESS.md).

## Bauen

Benötigt: CMake ≥ 3.24, Ninja, ein C++20-Compiler (GCC oder Clang; MSVC ist noch nicht
erprobt), Python 3 (nur für Tests). SDL3 wird benutzt, wenn installiert, sonst automatisch
heruntergeladen und mitgebaut (`-DBIFI_FETCH_SDL=OFF` schaltet das ab).

```sh
cmake --preset release
cmake --build --preset release
```

Das Programm liegt dann in `build-release/bifi2`. Weitere Presets: `debug`, `clang`, `asan`
(AddressSanitizer + UBSan). Alle bauen mit Warnungen als Fehler.

Erprobt unter Linux (x86_64) und als Windows-Cross-Build unter Wine (x86_64: Unit-Tests und
Durchspieltest mit derselben Spur wie unter Linux; ARM64 nur übersetzt). macOS ist noch nicht
gebaut worden; der Code ist plattformneutral geschrieben (feste Ganzzahltypen, byteweises
Einlesen, Little-Endian explizit).

### Windows (Cross-Build mit llvm-mingw)

```sh
packaging/windows/zip.sh /pfad/zu/llvm-mingw [x86_64|aarch64]
```

baut ein portables ZIP (`bifi2.exe` mit SDL3 und C++-Laufzeit statisch, README, Lizenzen).
Einstellungen und Spielstand liegen unter `%APPDATA%\bifi2\bifi2\`. Toolchain-Datei:
`cmake/toolchains/llvm-mingw.cmake`.

### AppImage (Linux)

```sh
packaging/linux/appimage.sh /pfad/zu/appimagetool-x86_64.AppImage
```

baut `build-appimage/Bi-Fi_2-<Version>-x86_64.AppImage` (SDL3 statisch, ohne Originaldaten;
Symbol und Desktop-Datei unter `packaging/linux/`). `appimagetool` lädt dabei die
AppImage-Laufzeit von GitHub. Das AppImage läuft nur auf Systemen, deren glibc mindestens so
neu ist wie die des Baurechners; für breite Lauffähigkeit auf einem älteren System bauen.

## Originaldateien bereitstellen

Gebraucht wird die Datei `BIFI.PAK` vom Original-Datenträger (Installationsdateien). Der Port
entpackt sie selbst; eine Installation unter DOS ist nicht nötig, und es wird nichts kopiert.

```sh
build-release/bifi2 --data /pfad/zum/ordner/mit/BIFI.PAK
```

Ohne `--data` nimmt der Port den zuletzt gewählten Ordner. Beim ersten Start (oder wenn die
Daten fehlen) erscheint die **Einrichtung**: Dort wird der Ordner gewählt und geprüft, dazu
Grafik, Ton und Steuerung; „Spielen“ startet das Spiel. Später erreichbar mit `bifi2 --setup`
oder F12 im Spiel. Der Ordner wird in der Konfiguration gemerkt (SDL-Benutzerverzeichnis:
unter Linux `~/.local/share/bifi2/bifi2/`, unter Windows `%APPDATA%\bifi2\bifi2\`, unter macOS
`~/Library/Application Support/bifi2/bifi2/`). Dort liegen auch Spielstand und Soundeinstellung.

### Unterstützte Version

Erkannt wird die deutsche Ausgabe von 1994. Beim Start prüft der Port Größe und CRC-32 jeder
Datei im Archiv gegen diese Liste ([src/data/manifest.cpp](src/data/manifest.cpp)):

| Datei | Größe | CRC-32 |
|---|---|---|
| `XP00.EXE` | 33031 | `34c7034c` |
| `XP01.EXE` | 84727 | `11361bf0` |
| `PSMCFG4.EXE` | 11175 | `c00814b6` |
| `RESOURCE/BFROOM.DAT` | 718078 | `444827f3` |
| `RESOURCE/CMBMOU.DAT` | 2967 | `5bebff97` |
| `RESOURCE/DIALOG.DAT` | 7390 | `c3a0c772` |
| `RESOURCE/INTROS.DAT` | 122331 | `2f091c4c` |
| `RESOURCE/PANELS.DAT` | 14094 | `8ef2f16a` |
| `RESOURCE/PLAYER.DAT` | 5025 | `595dd5d1` |
| `RESOURCE/PRGVER.DAT` | 188 | `9270b264` |
| `RESOURCE/PSMDRV.DAT` | 19235 | `1b86acf9` |
| `RESOURCE/PSMP2L.DAT` | 339076 | `13a396be` |
| `BIFI.DOK`, `LIESMICH.DOK` | 3520, 926 | `6a348688`, `68d02958` |

Andere Fassungen sind nicht bekannt; weicht eine Datei ab, bricht der Port beim Start mit einer
Meldung ab.

## Bedienung

Wie im Original: Maus für Verben, Gegenstände und Orte, `Esc` öffnet das Optionsmenü
(Speichern, Laden, Musik, Textanzeige).

**F12** öffnet die Einstellungen des Ports über dem angehaltenen Spiel (dieselben wie in der
Einrichtung, [docs/modules/settings.md](docs/modules/settings.md)):
- **Spieldaten:** Datenordner mit Prüfung der Fassung, Benutzerordner öffnen.
- **Grafik:** Vollbild, Fenstergröße, Seitenverhältnis 4:3 (wie am Röhrenmonitor) oder
  quadratische Pixel, ganzzahlige Skalierung, Filter (scharf, weich, scharf-weich), Scanlines,
  Bildrate (60, 70, 75, 120, 144 Hz oder Monitor mit VSync).
- **Ton:** Soundkarte, Musik und Digitalton (wie das Original-Setup `PSMCFG4.EXE`).
- **Steuerung:** Mausgeschwindigkeit, zusätzliche Tastenbelegungen, Gamepad (linker Stick
  bewegt den Zeiger; Tasten frei belegbar, Standard A Linksklick, B Rechtsklick, Start Esc,
  Back Einstellungen).

Schalter für einen einzelnen Lauf (`bifi2 --help` zeigt alle):

| Schalter | Wirkung |
|---|---|
| `--setup` | Einrichtung vor dem Spiel zeigen |
| `--no-sound` | ohne Soundkarte, wie im Original ohne Karte (sonst aus den Einstellungen) |
| `--card N` | Soundkarte für diesen Lauf: 0 SB 1.x, 1 SB 2.0, 2 SB Pro, 3 SB16 mono, 4 SB16 stereo (Standard), 5 SB-kompatibel |
| `--mouse-scale F` | Faktor für die Mausbewegung (sonst aus den Einstellungen; 1 = wie der Maustreiber von DOSBox-X) |
| `--arg /JUKEBOX` | Argument an das Spiel wie bei `BIFI.BAT`, hier die Musikbox |

Die Bildrate ist wie im Original an den nachgebildeten Zeitgeber (PIT) gebunden; die Logik läuft
in virtueller Zeit und ist damit deterministisch.

## Tests

```sh
tests/check.sh            # Build, Unit-Tests, Differenztests, Durchspieltest
```

Die Differenztests vergleichen portierte Funktionen mit dem Originalcode im Emulator und
brauchen lokale Analysedaten (`re/private/`, nicht im Repository). Der Durchspieltest spielt das
Spiel mit aufgezeichneten Eingaben vom neuen Spiel bis zum Abspann und braucht die Originaldaten
(`BIFI_DATA=ordner`). Fehlt etwas, wird der jeweilige Teil übersprungen.

## Bekannte Abweichungen

Original-Fehler werden absichtlich nachgebildet (etwa der Heap-Überlauf bei sehr langen
Auswahlmenüs, [docs/modules/dialog.md](docs/modules/dialog.md)). Bekannte Unterschiede zum
Original:

- **DOS- und Laufzeitzustand:** Der Port bildet ein DOS-Speicherabbild nach, aber nicht jeden
  Zustand von DOS und der Turbo-C-Laufzeit. Nach dem Start sind Speicherinhalte bis auf
  Heap-Adressen und solche Reste gleich dem Original unter DOSBox-X
  ([docs/modules/sysinit.md](docs/modules/sysinit.md)).
- **Stapelreste im Hauptmenü (XP00):** Das Original liest nach dem Menü Zonendaten, die auf dem
  Stapel von einer späteren Funktion überschrieben werden; das ist nicht nachgebildet
  ([docs/modules/xp00.md](docs/modules/xp00.md)).
- **Klang:** Die nachgebildete Sound-Blaster-Karte folgt DOSBox-X (Mixer-Register, Lautstärke);
  gegen echte Hardware ist das nicht geprüft. FM über Nuked OPL3.
- Stellen, die nur per Codelesen und nicht gegen das Original geprüft sind, stehen in der
  Doku mit `UNVERIFIED:`.

## Lizenz

Eigener Code: GPL-3.0-or-later ([LICENSE](LICENSE)). Mitgeliefert: Nuked OPL3 unverändert in
`third_party/nuked-opl3/` (LGPL-2.1-or-later), Dear ImGui unverändert in `third_party/imgui/`
(MIT). Das Spiel selbst, seine Grafiken, Töne und Texte
sind nicht Teil dieses Projekts.
