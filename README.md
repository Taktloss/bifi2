# Bi-Fi 2 – Action in Hollywood: Source Port

Native Neuimplementierung des DOS-Adventures *Bi-Fi 2 – Action in Hollywood* (1994, The Art
Department, Programmierung Norbert Schmidt) in C++20 mit SDL3. Ziel ist exaktes
Originalverhalten: Spiellogik, Zeitverhalten, Zufall, Grafik und Ton werden aus dem Original
abgeleitet und gegen den emulierten Originalcode geprüft ([docs/TESTING.md](docs/TESTING.md)).

Das Repository enthält **keine** Daten des Originals. Zum Spielen brauchst du eine legale Kopie
des Spiels; der Port liest die Originaldateien zur Laufzeit (wie OpenRCT2, OpenTTD oder
ScummVM).

**Stand:** Das Spiel ist von Anfang bis Ende spielbar: Intro, Hauptmenü, Musikbox, alle Räume,
Labyrinth, Speichern/Laden, Abspann, Musik und Soundeffekte über eine nachgebildete
Sound-Blaster-Karte. Ein komplettes Durchspiel wurde Bild für Bild mit dem Original unter
DOSBox-X verglichen (931 044 Bilder): Spielbild, Palette und Speicher stimmen überein; die
wenigen Abweichungen im Spielzustand sind erklärt (siehe [Vergleich mit dem
Original](#vergleich-mit-dem-original)). Arbeitsstand im Detail:
[docs/PROGRESS.md](docs/PROGRESS.md).

---

## Download

**Aktuelle Version: [0.2.0](https://github.com/Taktloss/bifi2/releases/latest)** – alle
Versionen unter [Releases](https://github.com/Taktloss/bifi2/releases).

| Datei | System |
|---|---|
| `Bi-Fi_2-0.2.0-x86_64.AppImage` | Linux x86_64: `chmod +x`, dann starten |
| `Bi-Fi_2-0.2.0-windows-x86_64.zip` | Windows x86_64: entpacken, `bifi2.exe` starten |
| `Bi-Fi_2-0.2.0-windows-aarch64.zip` | Windows ARM64 (nur übersetzt, nicht erprobt) |

Die Spieldaten sind nicht enthalten – beim ersten Start im Hauptmenü den Ordner mit `BIFI.PAK` wählen
(siehe [Was du brauchst](#was-du-brauchst)).

---

## Inhalt

1. [Download](#download)
2. [Schnellstart](#schnellstart)
3. [Was du brauchst](#was-du-brauchst)
4. [Installation](#installation)
5. [Hauptmenü und Einrichtung](#hauptmenü-und-einrichtung)
6. [Spielen](#spielen)
7. [Einstellungen (F12)](#einstellungen-f12)
8. [Kommandozeile](#kommandozeile)
9. [Wo liegen meine Dateien?](#wo-liegen-meine-dateien)
10. [Fehlerbehebung](#fehlerbehebung)
11. [Aus dem Quellcode bauen](#aus-dem-quellcode-bauen)
12. [Tests](#tests)
13. [Vergleich mit dem Original](#vergleich-mit-dem-original)
14. [Projektaufbau und Dokumentation](#projektaufbau-und-dokumentation)
15. [Bekannte Abweichungen](#bekannte-abweichungen)
16. [Lizenz](#lizenz)

---

## Schnellstart

Mit dem [Download](#download): Programm starten, „Spieldaten wählen“, den Ordner mit `BIFI.PAK`
nehmen, „Spielen“. Aus dem Quellcode:

```sh
# 1. bauen (Linux; Details unter „Aus dem Quellcode bauen“)
cmake --preset release
cmake --build --preset release

# 2. starten – im Hauptmenü den Ordner mit BIFI.PAK wählen, dann „Spielen“
build-release/bifi2
```

Oder direkt mit Datenordner:

```sh
build-release/bifi2 --data "/pfad/zu/Bi-Fi 2"
```

---

## Was du brauchst

- **Die Original-Installationsdateien**, genauer die Datei **`BIFI.PAK`** vom Datenträger
  (daneben liegen dort üblicherweise `INSTALL.EXE`, `INSTALL.CFG`, `BIFI.DOK`, `LIESMICH.DOK`).
  Eine Installation unter DOS ist nicht nötig: Der Port entpackt `BIFI.PAK` beim Start selbst
  im Speicher (XOR + PKZIP Implode/Stored, eigener Dekoder, CRC-Prüfung) und kopiert nichts.
- Ein Rechner mit Linux (x86_64) oder Windows (x86_64; ARM64 übersetzt, aber nicht erprobt).
  macOS ist noch nicht gebaut worden.

### Unterstützte Fassung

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

Andere Fassungen sind nicht bekannt. Weicht eine Datei ab, sagt das Menü, was nicht passt,
und „Spielen“ erscheint nicht.

---

## Installation

### Linux: AppImage

Ein fertiges AppImage (SDL3 statisch gelinkt, ohne Originaldaten) baust du mit:

```sh
packaging/linux/appimage.sh /pfad/zu/appimagetool-x86_64.AppImage
```

Ergebnis: `build-appimage/Bi-Fi_2-<Version>-x86_64.AppImage`. Ausführbar machen und starten:

```sh
chmod +x Bi-Fi_2-0.2.0-x86_64.AppImage
./Bi-Fi_2-0.2.0-x86_64.AppImage --data "/pfad/zu/Bi-Fi 2"
```

`appimagetool` lädt beim Bauen die AppImage-Laufzeit von GitHub. Das AppImage läuft nur auf
Systemen, deren glibc mindestens so neu ist wie die des Baurechners; für ältere Systeme auf
einem älteren System bauen.

### Linux: aus dem Quellcode

Siehe [Aus dem Quellcode bauen](#aus-dem-quellcode-bauen). Das Programm liegt danach in
`build-release/bifi2` und braucht keine Installation.

### Windows: portables ZIP

Gebaut wird als Cross-Build mit [llvm-mingw](https://github.com/mstorsjo/llvm-mingw):

```sh
packaging/windows/zip.sh /pfad/zu/llvm-mingw x86_64     # oder aarch64
```

Das ZIP enthält `bifi2.exe` (SDL3 und C++-Laufzeit statisch), README und Lizenzen. Entpacken,
`bifi2.exe` starten, im Hauptmenü den Ordner mit `BIFI.PAK` wählen. Erprobt unter Wine
(x86_64: Unit-Tests und Durchspieltest mit derselben Spur wie unter Linux); auf echter
Windows-Hardware noch nicht geprüft.

---

## Hauptmenü und Einrichtung

![Hauptmenü](docs/images/hauptmenue.png)

Ohne Optionen gestartet zeigt das Programm sein Hauptmenü (eigene Zeichnung, nicht aus dem Spiel):

- **Spielen** startet das Spiel wie `BIFI.BAT` im Original: Intro, originales Hauptmenü, dann das
  Spiel. Ist es zu Ende, geht es zurück ins Hauptmenü.
- **Spieldaten wählen** steht dort, solange die Spieldaten fehlen: Ordner mit `BIFI.PAK` suchen und
  „Diesen Ordner nehmen“. Der Port prüft die Fassung und merkt sich den Ordner.
- **Einstellungen**: Bild, Ton, Maus und Tasten, Gamepad (siehe [Einstellungen](#einstellungen-f12)).
- **Einrichtung**: Ordner mit den Spieldaten ändern, Ordner mit dem Spielstand öffnen.

Alles geht mit Maus, Tastatur (Pfeiltasten, Enter, Esc, Q/E für die Seiten) und Gamepad
(Steuerkreuz oder linker Stick, A, B, LB/RB). Das Menü läuft im Fenster; „Vollbild“ gilt ab
„Spielen“. `bifi2 --setup` öffnet gleich die Einrichtung. Mit anderen Optionen, etwa `--data`,
startet das Spiel direkt ohne Hauptmenü und das Programm endet mit dem Spiel.

---

## Spielen

Gespielt wird wie im Original mit der Maus.

| Eingabe | Wirkung |
|---|---|
| Maus | Zeiger bewegen; Verben in der Leiste, Gegenstände im Inventar und Orte im Bild anklicken |
| `Esc` | Optionsmenü (Musik, Maus, Textanzeige, Spielerbewegung, Speichern, Laden, Beenden, Zum Spiel); während einer Aktion: Aktion abbrechen |
| `Tab` | Zeiger zur nächsten anklickbaren Stelle |
| `F12` | Menü des Ports über dem angehaltenen Spiel: Weiterspielen, Einstellungen, Einrichtung, Spiel beenden (nicht original) |
| Gamepad | linker Stick bewegt den Zeiger; Standard: A Linksklick, B Rechtsklick, Start `Esc`, Back Einstellungen (frei belegbar) |

- **Speichern/Laden:** über `Esc` → Speichern bzw. Laden. Wie im Original gibt es **einen**
  Spielstand (`SAVEGAME.SAV`). Ist einer vorhanden, bietet das Hauptmenü „Fortsetzen“ an.
- **Neues Spiel** im Hauptmenü löscht den Spielstand – wie im Original.
- **Musikbox:** `bifi2 --arg /JUKEBOX` startet mit der Musikbox (der Menüpunkt „Beenden“ heißt
  dann „zur Jukebox“), wie der Schalter im Original.
- Die Spielanleitung des Originals liegt als `BIFI.DOK` bei den Originaldateien.

Die Bildrate ist wie im Original an den nachgebildeten Zeitgeber (PIT) gebunden; die Spiellogik
läuft in virtueller Zeit und ist damit deterministisch.

---

## Einstellungen (F12)

Im Hauptmenü unter „Einstellungen“ und im Spiel mit `F12` über dem angehaltenen Bild
([docs/modules/settings.md](docs/modules/settings.md)). `Esc` geht eine Seite zurück, `F12` schließt.

![Einstellungen](docs/images/einstellungen.png)

- **Bild:** Vollbild; Fenstergröße 1–6 × 320×240; Seitenverhältnis 4:3 wie am Röhrenmonitor
  (Standard) oder quadratische Pixel; Darstellung (siehe unten); Röhreneffekt 0–100 %; nur ganze
  Vergrößerung; Bilder je Sekunde 60 (Standard), 70, 75, 120, 144 oder wie der Monitor.
- **Ton:** Soundkarte (keine, SB 1.x, SB 2.0, SB Pro, SB 16 mono, SB 16 stereo – Standard,
  SB-kompatibel), Musik, Sprache und Geräusche an/aus – wie im Original-Setup `PSMCFG4.EXE`, das
  der Port ersetzt. Wirkt ab dem nächsten „Spielen“.
- **Maus & Tasten:** Mausgeschwindigkeit (0,25–4), zusätzliche Tastenbelegungen.
- **Gamepad:** an/aus, Zeigergeschwindigkeit, Belegung jeder Taste.

| Darstellung | Wirkung |
|---|---|
| Gleichmäßige Pixel (Standard) | wie das Original, alle Pixel gleich groß in jeder Fenstergröße |
| Geglättet | runde Kanten statt Treppen |
| Scharf | harte Pixel, je nach Fenstergröße unterschiedlich hoch |
| Weich | das ganze Bild weichgezeichnet |

Das betrifft nur die Anzeige; das Spiel rechnet immer dasselbe Bild. Wer vor dieser Fassung „Scharf“
eingestellt hatte (der frühere Standard), bekommt einmalig „Gleichmäßige Pixel“.

---

## Kommandozeile

Ohne Schalter erscheint das Hauptmenü, mit Schaltern (außer `--setup`) startet das Spiel direkt.

Für Spieler:

| Schalter | Wirkung |
|---|---|
| `--data ORDNER` | Ordner mit `BIFI.PAK` (sonst der gemerkte Ordner oder das Hauptmenü) |
| `--setup` | Hauptmenü mit der Einrichtung öffnen |
| `--no-sound` | ohne Soundkarte (wie im Original ohne Karte) und ohne Tonausgabe |
| `--card N` | Soundkarte für diesen Lauf: 0 SB 1.x, 1 SB 2.0, 2 SB Pro, 3 SB 16 mono, 4 SB 16 stereo, 5 SB-kompatibel |
| `--mouse-scale F` | Faktor für die Mausbewegung (1 = wie der Maustreiber von DOSBox-X) |
| `--arg TEXT` | Argument an das Spiel wie bei `BIFI.BAT`, z. B. `/JUKEBOX`; mehrfach möglich |

Für Entwicklung und Tests (`bifi2 --help` zeigt alle):

| Schalter | Wirkung |
|---|---|
| `--engine` | Engine (XP01) direkt, ohne Intro und Hauptmenü |
| `--engine-room N` | Raum N betreten und spielen (mit `--entry`, `--input`, `--lenient`) |
| `--view-room N` | Raumbetrachter für Eintrag N aus `BFROOM.DAT` |
| `--shot DATEI` | Bild als BMP speichern und beenden; mit `--frame N` oder `--frame end` |
| `--wav DATEI` | mit `--shot`: FM-Ausgabe als WAV speichern |
| `--input DATEI` | Eingabeskript (Zeitpunkte mit Mausbewegung, Klicks, Tasten) |

Umgebungsvariablen für den Bildvergleich mit dem Original (`BIFI_FRAMELOG`, `…_FORCE`,
`…_SNAP`, `…_DEBUG`) beschreibt [docs/TESTING.md](docs/TESTING.md) Abschnitt 5.

---

## Wo liegen meine Dateien?

Einstellungen (`bifi2.cfg`), Spielstand (`SAVEGAME.SAV`, `SAVEGAME.CFG`) und die
Soundeinstellung (`PSMCFG4.DAT`) liegen im Benutzerordner:

| System | Ordner |
|---|---|
| Linux | `~/.local/share/bifi2/bifi2/` |
| Windows | `%APPDATA%\bifi2\bifi2\` |
| macOS | `~/Library/Application Support/bifi2/bifi2/` |

Die Originaldateien bleiben unverändert dort, wo du sie hast.

---

## Fehlerbehebung

| Problem | Lösung |
|---|---|
| „In diesem Ordner liegt keine BIFI.PAK.“ | Den Ordner der Installationsdateien wählen, der `BIFI.PAK` direkt enthält. Ein unter DOS installiertes Spielverzeichnis (mit `XP01.EXE` usw.) reicht nicht, gebraucht wird die Installationsdatei. |
| „BIFI.PAK passt nicht zur bekannten Fassung: …“ | Es muss die `BIFI.PAK` der deutschen Ausgabe von 1994 sein (Prüfsummen oben); die Meldung nennt die abweichende Datei. |
| Hauptmenü überspringen | Mit `--data ORDNER` startet das Spiel direkt. |
| Kein Ton | In den Einstellungen (F12 → Einstellungen → Ton) eine Soundkarte wählen; Musik, Sprache und Geräusche einschalten; wirkt ab dem nächsten „Spielen“. Nicht mit `--no-sound` starten. |
| Maus zu schnell oder zu langsam | F12 → Einstellungen → Maus & Tasten → Mausgeschwindigkeit, oder `--mouse-scale`. |
| Bild verzerrt oder unscharf | F12 → Einstellungen → Bild: Seitenverhältnis, Darstellung, nur ganze Vergrößerung. |
| Ruckeln | F12 → Einstellungen → Bild → Bilder je Sekunde „Wie der Monitor“ wählen. |
| AppImage startet nicht („GLIBC … not found“) | Auf einem älteren System bauen oder aus dem Quellcode bauen. |
| Alles zurücksetzen | Benutzerordner (siehe oben) löschen oder `bifi2.cfg` entfernen; das Hauptmenü fragt dann wieder nach den Spieldaten. Achtung: dort liegt auch der Spielstand. |

---

## Aus dem Quellcode bauen

Benötigt: CMake ≥ 3.24, Ninja, ein C++20-Compiler (GCC oder Clang; MSVC ist noch nicht
erprobt), Python 3 (nur für Tests). SDL3 wird benutzt, wenn installiert, sonst automatisch
heruntergeladen und mitgebaut (`-DBIFI_FETCH_SDL=OFF` schaltet das ab).

```sh
cmake --preset release
cmake --build --preset release
```

Das Programm liegt dann in `build-release/bifi2`. Weitere Presets: `debug`, `clang`, `asan`
(AddressSanitizer + UBSan). Alle bauen mit Warnungen als Fehler.

Erprobt unter Linux (x86_64) und als Windows-Cross-Build unter Wine. Der Code ist
plattformneutral geschrieben (feste Ganzzahltypen, byteweises Einlesen, Little-Endian explizit).

Wird die System-SDL3 aktualisiert, zeigt ein bestehender Build-Ordner noch auf die alte
Bibliothek („…libSDL3.so.0.x… kann nicht gefunden werden“). Dann neu konfigurieren:

```sh
cmake --preset release
```

Windows-Cross-Build: Toolchain-Datei `cmake/toolchains/llvm-mingw.cmake`, Bauskript
`packaging/windows/zip.sh` (siehe [Installation](#windows-portables-zip)).

---

## Tests

```sh
tests/check.sh            # Build, Unit-Tests, Differenztests, Durchspieltest
tests/check.sh asan       # dasselbe mit AddressSanitizer
```

- **Unit-Tests** (`bifi_tests`): Kernfunktionen; mit `BIFI_DATA=ordner` auch die Datentests.
- **Differenztests** vergleichen portierte Funktionen mit dem Originalcode im Emulator. Sie
  brauchen lokale Analysedaten (`re/private/`, nicht im Repository).
- **Durchspieltest** ([tests/playthrough/](tests/playthrough/)): spielt das Spiel mit
  aufgezeichneten Eingaben vom neuen Spiel bis zum Abspann (284 Haltepunkte) und vergleicht
  Raum und Inventar an jedem Haltepunkt. Braucht die Originaldaten (`BIFI_DATA=ordner`).

Fehlt etwas, wird der jeweilige Teil übersprungen.

---

## Vergleich mit dem Original

Neben den Funktionstests wird der Port als Ganzes gegen das Original geprüft
([docs/TESTING.md](docs/TESTING.md) Abschnitt 5): Das Original läuft in einem gepatchten
DOSBox-X und zeichnet bei jedem Spielbild seinen Zustand auf (Datensegment, Zufallsgenerator,
Maus- und Tasteneingaben, Speicherabbilder samt Palette). Der Port spielt diese Aufzeichnung
nach, vergleicht seinen Zustand Bild für Bild und übernimmt danach den des Originals, sodass
jeder Unterschied genau das Bild zeigt, in dem er entsteht.

Ergebnis für das ganze Durchspiel bis zum Spielende (`framelog18`, 931 044 Bilder, 931
Speicherabbilder):

- Spielbild in allen 931 Abbildern pixelgleich, Palette gleich.
- Speicher gleich bis auf bewusst nicht nachgebildete Bereiche (z. B. DOS-Zustand, Stapelreste).
- 192 Bilder mit Unterschieden im Spielzustand, im Abspann keiner. Fast alle sind
  Zeitverhalten *innerhalb* eines Bildes, das die Aufzeichnung nicht auflöst: Einige Räume
  prüfen vor jedem Bild einen 1/100-s-Zähler, der im Original per Interrupt mitten im Bild
  weiterläuft. Beim Speichern setzt das Spiel den Zufallsgenerator mit der BIOS-Uhrzeit.
  Ein Einzelfall ist noch offen (`UNVERIFIED`).

Werkzeuge: `tools/dbx/framelog.py` (Aufzeichnung), `tools/dbx/framereplay_force.py`
(Zeitscheiben-Abgleich), `tools/dbx/framereplay_mem.py` (Speicher-, Bild- und Palettenvergleich).

---

## Projektaufbau und Dokumentation

| Ordner | Inhalt |
|---|---|
| `src/core/` | nachgebildeter DOS-Speicher und DOS-Dienste, Heap, virtuelle Zeit (PIT), Zufallsgenerator, PC-Hardware (Sound Blaster, OPL), Dateisystem auf `BIFI.PAK` |
| `src/data/` | `BIFI.PAK` entpacken, Fassung prüfen, Datenformate |
| `src/engine/` | portierte Spiellogik von XP00 (Intro/Menü) und XP01 (Engine), je Original-Modul eine Datei |
| `src/gfx/` | Grafik: Flächen, Sprites, Paletten, Neuzeichnen geänderter Bereiche |
| `src/viewer/` | Raumbetrachter (`--view-room`) |
| `src/platform/` | SDL3: Fenster, Bild, Ton, Eingabe, Hauptmenü und Einstellungen, Konfiguration |
| `tests/` | Unit-Tests, Differenztests, Durchspieltest |
| `tools/` | Analyse- und Testwerkzeuge (Ghidra-Skripte, DOSBox-X-Fernsteuerung, Bildvergleich) |
| `packaging/` | AppImage und Windows-ZIP |
| `third_party/` | Nuked OPL3, Dear ImGui (unverändert) |
| `docs/` | Dokumentation des Originals und des Ports |

Einstieg in die Dokumentation:

- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) – Aufbau des Ports
- [docs/GAMELOGIC.md](docs/GAMELOGIC.md) – Spiellogik des Originals im Überblick
- [docs/FUNCTIONS.md](docs/FUNCTIONS.md) – Funktionen des Originals mit Adressen
- [docs/modules/](docs/modules/) – einzelne Module (Eingabe, Ton, Räume, Dialoge …)
- [docs/formats/](docs/formats/) – Dateiformate
- [docs/TESTING.md](docs/TESTING.md) – Teststrategie und Vergleich mit dem Original
- [docs/SETUP.md](docs/SETUP.md) – Werkzeuge für die Analyse
- [docs/PROGRESS.md](docs/PROGRESS.md) – Arbeitsstand

Konventionen: Portierte Funktionen tragen einen Kommentar `// orig: XP01 SSSS:OOOO Name` mit der
Adresse im entpackten Original. Nicht gegen das Original geprüfte Aussagen sind mit
`UNVERIFIED:` markiert. Original-Fehler werden nachgebildet.

---

## Bekannte Abweichungen

Original-Fehler werden absichtlich nachgebildet (etwa der Heap-Überlauf bei sehr langen
Auswahlmenüs, [docs/modules/dialog.md](docs/modules/dialog.md)). Bekannte Unterschiede zum
Original:

- **DOS- und Laufzeitzustand:** Der Port bildet ein DOS-Speicherabbild nach, aber nicht jeden
  Zustand von DOS und der Turbo-C-Laufzeit ([docs/modules/sysinit.md](docs/modules/sysinit.md)).
- **Stapelreste:** Wo das Original nicht initialisierten Stapelspeicher liest, steht im Port ein
  anderer Wert. Beispiele sind das Hauptmenü von XP00 ([docs/modules/xp00.md](docs/modules/xp00.md))
  und ein Byte im Wegweiser des Labyrinths ([docs/modules/rooms.md](docs/modules/rooms.md)).
  In beiden Fällen hat das keine Auswirkung auf das Spiel.
- **Zeitverhalten innerhalb eines Bildes:** Der Port rechnet ein Bild am Stück; im Original
  zählt der Timer-Interrupt währenddessen weiter. Abfragen eines Zählers mitten im Bild können
  deshalb um ein Bild versetzt greifen (siehe [Vergleich mit dem Original](#vergleich-mit-dem-original)).
- **Klang:** Die nachgebildete Sound-Blaster-Karte folgt DOSBox-X (Mixer-Register, Lautstärke);
  gegen echte Hardware ist das nicht geprüft. FM über Nuked OPL3.

---

## Lizenz

Eigener Code: GPL-3.0-or-later ([LICENSE](LICENSE)). Mitgeliefert: Nuked OPL3 unverändert in
`third_party/nuked-opl3/` (LGPL-2.1-or-later), Dear ImGui unverändert in `third_party/imgui/`
(MIT), Noto Sans verkleinert in `src/platform/fonts/` (OFL 1.1).

*Bi-Fi 2 – Action in Hollywood* und alle Grafiken, Töne und Texte des Spiels gehören ihren
Rechteinhabern und sind nicht Teil dieses Projekts.
