# Dialoge, Sprechblasen und Textfunktionen (XP01 180C, 1D22, 1E17)

Port:
- `src/engine/m180c.cpp`: Dialogmaschine und `1104:0640 cursor_set_select`.
- `src/engine/m1d22.cpp`: Sprechblasen, Auswahlmenü und `text_wrap_len`.
- `src/engine/m1e17.cpp`: Textfunktionen in Assembler mit eigener Registerkonvention.

Weitere Doku:
- Format der Dialogbäume und Steuercodes: [../formats/resources.md](../formats/resources.md).
- Ereignisse an die Räume: [dialog_events.md](dialog_events.md).

## Slots
Es gibt nur **zwei** Sprechblasen-Slots, 0 und 1, ab `DS:1E18` mit je 4Ah Byte.
- Slot 0 gehört der Spielfigur und dem Auswahlmenü.
- Slot 1 ist für andere Sprecher (`dlg_say_slot1`).

Beleg für zwei Slots: Alle Schleifen über die Slots beginnen mit `mov si, 2` und dekrementieren
zuerst, zum Beispiel `180C:15F5`. Ein dritter Slot läge auf `DS:1EAC`, dem Ereignisrückruf.

`dlg_init` teilt den Textpuffer `DS:2BE6` (`DS:176C` = 1000 Byte) in zwei Hälften auf.
Ältere Notizen mit „Slots 0..2“ waren falsch.

| Offset | Inhalt |
|---|---|
| 00 | Restzeit der Blase (`dialog_update` zählt herunter), 7FFFh = unbegrenzt |
| 02 | Zustand: 0 frei, 2 Pause, 3/4 Sprechen, 5 Auswahlmenü |
| 04 | Sprecher (Index in `DS:1DD0`) |
| 06/08 | Ankerpunkt x/y der Blase |
| 0A | ausstehende Aktion (Tabelle `180C:146E`) |
| 0C | feste Anzeigedauer (≠ 0 ersetzt die berechnete) |
| 0E/10 | vorgemerkte Position |
| 12 | Lagemodus der Blase (0 über, 1 über/Modus 1, 2 unter, 3 Mitte) |
| 14 | Pause |
| 16 | Neuzeichnen: Bit 0 Blase, Bit 1 Menü ganz, Bit 2 Menümarkierung |
| 18 | Sprecher-Bitmaske des Baums |
| 1A | Flags (Bit 15: kein Kürzen per Klick; 8003h siehe `dlg_input`) |
| 1C/1E | Baumbereich für die Wiederholung (`dlg_say_slot1[_random]`) |
| 20 | far Textpuffer (Slothälfte von `DS:2BE6`) |
| 24 | far Farbtabelle `332F:(9 + 3·Sprecher)` |
| 28 | far aktuelle Stelle im Text |
| 2C | far Baum |
| 30 | Blasenrechteck (12h Byte: Modus, x, y, w, h, far Farben, far Text) |
| 42 | far aktueller Knoten |
| 46 | far Folgeliste |

## Sprechertabelle `DS:1DD0` (6 Byte je Sprecher)
`+0` Art: Bits 0–3 Ankerart, Bits 4/5 Lage (Tabelle `180C:0477`). Danach folgen 4 Byte mit
Position oder Objektzeiger.

| Art | Anker |
|---|---|
| 0 | feste Position x/y |
| 1, 2 | Sprite (oben Mitte, Skalierung +0E/+10 und Anker +03 berücksichtigt) |
| 3 | Mausposition `DS:19AC/19AE` |
| > 3 | **undefiniert**, siehe unten |

| Bits 4/5 | Lage |
|---|---|
| 00h | über dem Anker, Modus 0 |
| 10h | unter dem Sprite (y += h), Modus 2 |
| 20h | Modus 1 |
| 30h | Mitte (y += h/2), Modus 3 |

`speaker_set_object` speichert die Art `kind + 1` mit Objekt, sonst `kind + 3`.
`speaker_set_object2` speichert `kind + 2` bzw. `kind + 3`. Alle bekannten Aufrufer übergeben
nur Lagebits, deshalb entstehen nur die Arten 0–3.

Bei Art > 3 überspringt `dlg_bubble_pos` (`180C:02BC`) die Berechnung. Dann gelten:
- x = das uninitialisierte Local `[bp-6]`,
- y = DI und h = SI des Aufrufers.

`UNVERIFIED:` Der Port nimmt dafür die Werte des vorigen Aufrufs. Der Test schließt diesen Fall aus.

## Ablauf
1. `dlg_say` / `dlg_say_queued` / `dlg_say_slot1` starten einen Baum.
   - `dlg_start_tree` erzeugt die Sprechermaske.
   - Slots mit gemeinsamem Sprecher werden beendet (Ereignis 6).
   - Danach folgt Ereignis 0.
2. `dlg_step` (`0932`) arbeitet Knoten ab, bis eine Blase oder ein Menü erscheint.
   - Ereigniswerte gehen als Ereignis 4 an den Raum.
   - Ein Auswahlknoten bietet die Optionen der vorigen Folgeliste `DS:1EB0` an.
   - Verbrauchte Optionen (Bit 15) entfallen.
   - Optionen mit 1000h, deren Merker `DS:2BEA[id]` gesetzt ist, werden ausgeblendet und als
     verbraucht markiert.
   - Bei genau einer Option wird sie ohne Menü genommen. Das Ereignis 4 kommt dann zweimal.
3. `dialog_update(dt)` (`1109`) zählt die Restzeiten herunter.
   - Abgelaufene Blasen führen die Aktion der Tabelle `146E` aus.
   - Das Zeitverhalten steuert die Tabelle `1476`.
4. `dialog_draw` (`15F2`) zeichnet die Blasen von Slot 1, dann Slot 0, und das Menü.
5. `dlg_input` (`0F22`) verarbeitet die Eingabe während eines Dialogs.
   - Leertaste/101h wählen die Option, 105h/106h blättern (Tabelle `10C9`).
   - Ein Klick kürzt Slot 0.
   - Die Menüzone ist `332F:002A`.

Anzeigedauer (`dlg_next_bubble`, `069D`):
`t = DS:175E·b + DS:175C + (DS:1760·n) >> 5`.
- b = Bytes der Blase (Rückgabe von `bubble_layout`).
- n = Zeichenzahl laut `dlg_count_chars`, höchstens 1000.
- Bei Geschwindigkeit v > −8 (aus `03 x`, `dlg_text_ctrl`) wird `t = t·(v + 8) >> 3`,
  sonst `t = DS:175C`.
- Danach wird t auf `DS:175C` (120) … `DS:1762` (1000) begrenzt.
- Eine feste Dauer (+0C) ersetzt t.
- `\r` allein erzeugt eine leere Pausenblase der Dauer `DS:175C`.

## Befunde
- **Original-Bug (Auswahlmenü, `dlg_step`):** Jede Option wird mit
  `max = DS:1EC4 − used` in den Slotpuffer expandiert, und jede Option verbraucht n + 1 Byte.
  - Sind die Optionstexte zusammen länger als `DS:1EC4` (500 Byte), wird `max` FFFFh.
  - `text_expand` schreibt dann über den Puffer hinaus in den Heap.
  - Die echten Bäume bleiben weit darunter. Der Port bildet das Verhalten nach.
- **`bubble_draw`** setzt die Farbe `colours[0]` nur einmal am Anfang, denn die
  Zeilenschleife springt hinter das Setzen (`0224`). Ein Farbwechsel `01 n` gilt deshalb bis
  zum Ende der Blase.
- **`dlg_active_speakers`** prüft nur Slot 1.
- **`dlg_bubble_follow`** gilt für Zustand ≥ 3 und Ankerart 1/2. Er baut die Blase neu ab dem
  Pufferanfang auf, nicht ab der aktuellen Blase (Eigenheit des Originals).
- **Blase 0×0:** Zeichnet `dialog_draw` einen Slot im Zustand ≥ 3, dessen Rechteck noch leer
  ist, ruft `bubble_draw` `rect_set_bit7` mit w = h = 0 auf. Die Zählschleifen (`dec; jne`)
  laufen dann je 65536-mal. Bit 7 wird im ganzen 64-KB-Segment des Ziels gesetzt, nach etwa
  4·10⁹ Runden. Der Port bildet das nach.
  - Ein solcher Zustand entstand im Test durch zufällige Aufrufreihenfolge (Zustand 4 mit
    leerem Text in Slot 1).
  - Im Bildablauf legt `dialog_update` die Blase vorher an.
  - `UNVERIFIED:` ob der Fall im Spiel erreichbar ist.
- **`1D22:0558`** ist `text_wrap_len` und wird von `menu_add_option` benutzt (früher als
  „ungenutzt“ notiert). Der Wortpuffer liegt im Original auf dem Stapel. Der Port nutzt
  dafür Scratch `D000:0A00`.

## Tests
`tests/re/test_dialog_vs_original.py` vergleicht den ganzen Speicher einschließlich
Rückpuffer.

Aufbau:
- Spielressourcen und `room_enter`.
- Eigene Schrift und eigener Rückpuffer wie im Leistentest.
- `dlg_init`.
- Ereignisrückruf ist `room_kind`, eine portierte Funktion ohne Nebenwirkung.

Je Raum laufen 100 Schritte mit zufälligen Aufrufen:
- Sprecher setzen.
- `dlg_say*` auf echte Bäume (Raum-DLG, DIALOG 0/1), bevorzugt Bäume mit Auswahlknoten.
- `dialog_update` mit verschiedenen dt.
- `dialog_draw`.
- Eingaben, Pause/Ende/Freigabe.
- Direkte Aufrufe der Textfunktionen.

Räume 1, 4, 5, 7, 8, 9, 14, 15, 16, 17, 20, 23, 24, 27. In drei Läufen von Raum 30 ersetzen
**synthetische Bäume** die Raumtabelle. Sie haben Zufallsflags (8000h, 1000h/2000h mit
Kennung, 1FF0h, 9FF0h), Ereignisse und nur vorwärts gerichtete Folgelisten. Die
Optionstexte bleiben unter der 500-Byte-Grenze.

Prüfstand-Korrekturen dabei:
- **Stapel:** Der Emulatorstapel begann bei `9000:FFF0` und lag damit im Scratch-Segment des
  Ports. Tiefe Aufrufe wie der Wortpuffer von `text_wrap_len` überschrieben das Mausmodell.
  Jetzt beginnt der Stapel bei `STACK_TOP = 0xEFF0` (`tools/re/emu.py`).
- **Befehlsgrenze:** Ein Originalaufruf, der die Befehlsgrenze des Emulators erreicht (etwa die
  Blase 0×0), kehrte bisher stillschweigend mit halbem Zustand zurück. Jetzt meldet der
  Prüfstand „Original kehrt nicht zurück“, setzt den Speicher zurück und zählt den Schritt
  getrennt.
