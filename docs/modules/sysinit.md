# Systemstart XP01 (`1104:000A sys_init`)

Port: `Xp01::sys_init` (`src/engine/m1104.cpp`). Aufrufer: `xp01_main` (`1060:000A`).

## Ablauf (aus dem Listing)
1. DOS-Version prüfen (`DS:0071/0072`; < 3.30 → Fehler `DS:0691`).
2. `argv[0]` (`DS:0061`) hinter dem letzten `\` abschneiden. Das ergibt das Programmverzeichnis
   für `path_make` (`1104:0CE7`).
3. `heap_init` (`307D:0081`). Danach `2FB8:0270(400h)`: INT-1Bh/23h/24h-Handler, Strg-Pause.
4. `version_check` (`1104:10F1`): Kommandozeilenoption `DS:0644`, Meldung `DS:0B26`
   (XOR-Kette) über DOS-Ausgabe, danach Fehler `DS:04C0`.
5. VGA prüfen (`2B72:02AC`, sonst Fehler `DS:06C1`), Modus 13h, alter Modus → `DS:02BE`.
6. Paletten-Rampen `pal_ramp_build(0,0,[2BA])`, `(1,0,8)`, `(2,1,19h)`, `(3,3,1Eh)`.
7. Rückpuffer `xalloc(FFDCh)` → `DS:1D24`, Kopf 320 × 200, Zeiger auf +8.
8. `PSMCFG4.DAT` (`DS:0AF1`) nach `DS:1D00` laden (24h Byte). Die ersten 16h Byte müssen
   gleich `DS:04A2` sein, sonst Fehler `DS:070A`.
9. `PSMDRV.DAT` (`DS:0AFE`) in den Rückpuffer laden (höchstens FFDCh). Danach
   `ptrlist_append(back, Größe)`, Timer einrichten, Erkennungsmodul 0 laden, Karte
   erkennen (`2975:0343`) → `DS:02AE`, Modul freigeben.
10. Callback-Stapel `xalloc(7D0h)`, Timer-Grundtakt `0952h` (500 Hz), Zählerblock `DS:1CE8`.
11. Bei Karte (`DS:02AE > 0`): `DS:02AE` wird wieder 0 (`1104:024D`, die Erkennung bestimmt
    danach nichts mehr). Musikmodul, wenn `DS:1D16 = 1`: `psm_mus_init(Modul 5, DS:1D18)`,
    Fehlschlag → Fehler `DS:075E`, sonst `DS:02AC = 1`. DMA-Modul, wenn `DS:1D1A = 1`: Modul
    nach Kartentyp `DS:1D22` (Sprungtabelle `1104:0612`, Typ > 5 → Fehler `DS:070A`),
    `2975:0469`-Init (Fehler `DS:07DC`), bei Typ 0 zusätzlich `2975:0454(46h)`, dann
    `2975:044A(50h)`, `DS:02B0 = 1`.
12. `CMBMOU.DAT` (`DS:0B12`) laden und relozieren:
    - Palette `DS:19DC`, `DS:19D2 = cmb+4`, `DS:19D8`.
    - Sprite-Ziel `DS:19E4`, Schrift `DS:19E0` (aus `cmb+3C`).
    - `pal_load`.
13. Cursortabelle aufbauen:
    - Formen `DS:02D4…041A` mit Hotspots, größte Form → `DS:19D0`.
    - Puffer `DS:045A/045E`.
    - `mem_copy 02D4 → 03D4` (20h Byte), `DS:0454 = DS:02F4`, `DS:03CC`.
14. Eingabe-Timerslot `timer_slot_set([3B2], 2819:0D10, [3B4])`, dann `input_init`,
    `cursor_hide` und `input_get_event`. Zum Schluss `DS:19D6 = 1` und
    `kbd_set_keymap(DS:02C8)`.

## Plattformersatz im Port
| Original | Port |
|---|---|
| `2FB8:0270` (DOS-Handler) | entfällt |
| Video-BIOS (VGA-Test, Modus setzen) | Haken `hw_vga_present`, `hw_set_mode13` (Standard: VGA da, alter Modus 3) |
| Kartenerkennung (DTC-Modul, `2975:0343`) | Haken `hw_card_detect`; Runner: Karte vorhanden, mit `--no-sound` keine. Das DTC-Modul wird wie im Original geladen und freigegeben (Heap gleich), aber nicht ausgeführt |
| Musikmodul (MUS) | wie im Original geladen und eingebunden (`psm_mus_init`), läuft portiert |
| DMA-Modul (Samples) | portiert wie im Original (Kartentyp → Modul, `psm_dma_init`, Einsprünge 24/22, `DS:02B0 = 1`). **Abweichung:** Nur Modul 3 (Kartentyp 4, SB 16 stereo) ist portiert und braucht die nachgebildete Karte (Runner mit Ton). Bei anderen Kartentypen oder ohne Karte verhält sich der Port wie eine Konfiguration ohne Digitalausgabe (`DS:02B0` bleibt 0). |
| INT-8-Timer | `core::VirtualPit` (`pit`), Zähler direkt im DOS-Speicher bei `DS:1CE8` |
| Fileinfo `bp−72h` auf dem Stapel | Scratch `9F00:0E00` |

## Belege (DOSBox-X, XP01 direkt gestartet, SB16 eingerichtet)
- `PSP = 0814h`, `DS:005F argc = 1`, `DS:0061 argv = 3031:1FF8`.
- `DS:006F = 0814h`, `DS:0071/0072 = 5/0` (DOS 5.0).
- `DS:02BE = 3` (alter Videomodus).
- `DS:02AC = 1`, `DS:02B0 = 1` (mit SB16), `DS:03B2 = 0`, `DS:03B4 = 2`.
- `DS:1D00` = Inhalt von PSMCFG4.DAT, `DS:19D0 = 176h`.

Die zeigerfreien Werte nach `sys_init` im Port sind noch nicht vollständig gegen diese
Beobachtung abgeglichen (offen, siehe PROGRESS).

## Offene Punkte
- UNVERIFIED: Heap-Anfang des Originals. argv liegt im Original bei `3031:1FF8` (linear
  32308h). Das ist oberhalb des Heap-Anfangs des Ports (`core::kHeapStartSeg = 3060h`).
  Vermutlich legt der Turbo-C-Start den Heap hinter einen größeren Stapel. Der Runner
  legt argv deshalb in den PSP ([runner.md](runner.md)).
