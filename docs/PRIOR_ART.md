# Vorrecherche (Phase 0)

Stand: 2026-10-23.

## Das Spiel
- Titel: **„Bi-Fi 2 – Action in Hollywood“** (auch „Bi-Fi Roll: Action in Hollywood“,
  „BiFi II“). Werbespiel für die Snackmarke Bi-Fi, deutsch, 1994, DOS und Amiga.
  Nachfolger von „Bi-Fi: SnackZone“ (laut Lemon Amiga).
- Point-&-Click-Adventure: Fahrradkurier Lukas liefert ein Drehbuch an ein Filmstudio und
  gerät in eine Entführungs-/Sabotagegeschichte.
- Entwickler: The Art Department (Werbeagentur GmbH, Viktoriastr. 39, Bochum – Adresse aus
  `INSTALL.CFG`) sowie laut MobyGames/MyAbandonware „Freelance Development“.
- Credits (aus `XP00.EXE`): Idee/Projektleitung Thomas Scholl; Programmierung Norbert Schmidt;
  Zusatzprogrammierung Jochen Heß, Ekkehard Heß; Grafik Ingo Mesche; Zusatzgrafik Michael
  Hoffmann; Soundsystem „PSM 2.00 (C) 1988–1994 N. Schmidt & J. Heß“; Amiga-Version Hakan
  Akbiyik, Rudolf Stember. Der Kopierschutz-Stub nennt „PARSEC … Der Autor: N. Schmidt“.
- Installer: „Greenwood Software GmbH, (C) 1994 Peter Sabath, Version 2.1d“ (Borland Pascal).
- Veröffentlichungsdatum laut Adventure-Treff: 31.07.1994; Dateidaten 09./10.05.1994.

## Versionen
Bekannt ist **eine** DOS-Fassung. Die bei archive.org archivierte installierte Kopie
(`bi-fi-action-in-hollywood/bifi2.zip`) enthält dieselben Dateien wie unsere Diskette –
alle SHA-256 identisch (siehe FILES.md). Unterschiedlich sind dort nur die bei der
Installation erzeugten `BIFI.BAT`, `CONFIG.DAT`, `PSMCFG4.DAT`.
Daneben existiert eine Amiga-Fassung (inkl. französischer Fan-Übersetzung) – für diesen
Port nicht relevant, könnte aber bei Formatfragen als Vergleich dienen (gleiche Engine,
„CBM AMIGA VERSION“ in den Credits).

## Vorhandene Ports / Reimplementierungen / Dokumentation
Gesucht wurde nach Source Ports, Engine-Reimplementierungen, ScummVM-Unterstützung,
Formatbeschreibungen, Modding-Wikis und veröffentlichtem Quellcode.

| Quelle | Ergebnis |
|---|---|
| ScummVM (Engine-Liste, Wiki) | keine Unterstützung, keine Erwähnung |
| GitHub/Web allgemein | kein Port, keine Reimplementierung, kein Quellcode |
| Formatdokumentation („RIB“-Container, „PSMLST“, PSM-Soundsystem) | nichts gefunden |
| MobyGames, MyAbandonware, Adventure-Treff, Lemon Amiga, GameFAQs, Werbespielarchiv | nur Spielbeschreibung/Downloads |

**Bewertung:** Es gibt nichts Wiederverwendbares; die Analyse beginnt bei null.

## Wiederverwendbare Fremdkomponenten (Lizenz geprüft bzw. zu prüfen)
| Komponente | Zweck | Lizenz | Bemerkung |
|---|---|---|---|
| PKWARE APPNOTE | Implode-Dekoder für BIFI.PAK | offene Spezifikation | eigene Implementierung |
| Nuked OPL3 | AdLib/OPL-Emulation | LGPL-2.1 | Standard für exakte OPL-Ausgabe |
| SDL3 | Plattformschicht | zlib | |
| deark, Ghidra, capstone, unicorn | nur Analysewerkzeuge | MIT/Apache/BSD/GPL | nicht Teil des Ports |

## Quellen
- MobyGames: https://www.mobygames.com/game/9244/bi-fi-roll-action-in-hollywood/
- MyAbandonware: https://www.myabandonware.com/game/bi-fi-roll-action-in-hollywood-bmp
- Internet Archive (DOS): https://archive.org/details/bi-fi-action-in-hollywood
- Internet Archive (Amiga): https://archive.org/details/bi-fi-roll-action-in-hollywood-amiga
- Adventure-Treff: https://www.adventure-treff.de/spiele-datenbank/14018-bi-fi-roll-action-in-hollywood-bi-fi
- Lemon Amiga: https://www.lemonamiga.com/games/details.php?id=3017
- Werbespielarchiv: https://werbespiel.blogspot.com/2010/09/bifi-2-action-in-hollywood.html
