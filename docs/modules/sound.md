# Klang (Phase 5, Stand der Analyse)

Schichten: Spielcode (`snd_*`, XP01 `1104:069C…0837`) → Stubtabellen in XP01 `2975`
→ nachgeladene Treibermodule aus PSMDRV.DAT ([../formats/psmdrv.md](../formats/psmdrv.md)).
Daten: Musikstücke/Patterns/Samples aus PSMP2L.DAT ([../formats/psmp2l.md](../formats/psmp2l.md)).
Disassembly der Module (lokal): `tools/re/segdis.py --raw re/private/extract/psmdrv/<n>.bin 1000
--size … --auto --sweep --entry …` (Einsprünge aus dem Modulkopf `+18`).

## MUS-Modul = FM-Musikabspieler (OPL2/OPL3)
Belege (Adressen relativ zum entpackten Modul 5, „MUS 1.00“):
- Registerschreiben `07EC`/`0817`: Registernummer an Port `CS:0580`, danach `CS:0586`
  Lesezugriffe als Wartezeit, Wert an Port+1, danach `CS:0588` Lesezugriffe. Schatten der
  256 Register in `CS:05C4`; `07DF` schreibt nur bei geändertem Wert.
- OPL3-Erkennung (`0CD1`): Liegt die Kanalzahl `CS:0582` nicht bei 8, wird über den
  Rückruf `CS:0036` Register `0x105`/`0x103` angesprochen und auf 8 Kanäle umgestellt
  (Einzelheiten UNVERIFIED).
- Beim Start eines Stücks (`0CB4`) werden u. a. die Register 32h, 35h, 52h, 55h, 72h, 75h,
  92h, 95h, A8h, B8h (mit Schatten 1Fh), C8h, F2h, F5h neu geschrieben (Kanal 8).
Für den Port: Nuked OPL3 mit denselben Registerfolgen ansteuern; Wartezeiten entfallen.

### Einsprünge (Stub `2975:021C + 5·i` → Modul-Offset)
| i | Offset | Aufrufer in XP01 | Wirkung (Stand) |
|---|---|---|---|
| 0 | 0F9E | – | Initialisierung (UNVERIFIED) |
| 1 | 10BD | – | UNVERIFIED |
| 2 | 10FC | – | UNVERIFIED |
| 3 | 0282 | – | Tempo-Faktor `CS:0266` setzen (0x10…0x1000, 0x100 = normal), liefert alten |
| 4 | 02BA | – | Lautstärke-Faktor `CS:0268` setzen (0x10…0x1000), liefert alten |
| 5 | 02F9 | `snd_play_music` | Stück wählen (far Zeiger, Kennung „PLX“ geprüft in `0E3B`) |
| 6 | 033D | – | gewähltes Stück abfragen |
| 7 | 034A | – | Einblenden über Zeit (Schrittweite aus `0x4A9·t / CS:0270`) |
| 8 | 03E2 | `snd_fade_music` | Ausblenden über Zeit |
| 9 | 0466 | `snd_fade_music` | aktuelle Blendstufe `CS:0280` (0…0x100) |
| 10 | 0470 | `snd_play_music` | Abspielen starten (Startposition `CS:026C`) |
| 11 | 04C9 | `snd_stop_music`, `fatal_exit`, `1C5E` | Anhalten |
| 12 | 04EE | – | UNVERIFIED |
| 13 | 04F8 | `snd_fade_music` | UNVERIFIED |
| 14 | 0502 | – | UNVERIFIED |

### Tickrate
`CS:0270 = max(0x200, (Stück-Tempo CS:058A · Tempo-Faktor CS:0266 + 0x80) >> 8)`
(Überlauf → 0xFFFF), übergeben an den Timer über den Rückruf `CS:0046` (vermutlich
DTC-Modul) mit Handler `CS:0A71` (`0D29…0DCD`, `0E58`). Einheit UNVERIFIED.

### Stückkopf (Teil „PLX“, `0CB4`, `0E3B`)
`+0 "PLX\0"`, `+4` Byte (`CS:05B0`, −1 → `CS:05B1`), `+5` Wort Tempo (`CS:058A`), danach
8 bzw. 9 Wörter: Offsets der Kanalspuren relativ zum Stückanfang (0 = leer) → `CS:0796`.
Die Bedeutung der Kennung „MTCVTS“ im Kopf aus PSMP2L (Tabelle C) und die Zuordnung der 8
Samples zum FM-Abspieler sind offen (Samples evtl. für digitale Effekte über das
DMA-Modul).

## Offen
- Spurformat (Befehle, Noten, Instrumente) – Interpreter um `0A71` (Timer-Handler).
- DMA-Module (Mischung digitaler Samples, Kartentypen), DTC-Modul (Timer),
  Geräusche (`snd_play_sfx` → SND/DMA?).
- Auswahl des DMA-Moduls nach PSMCFG4.DAT.
