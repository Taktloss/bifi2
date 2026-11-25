# Wegesystem (XP01 15DC, 12AF:0035)

Port: `src/engine/m15dc.cpp`, dazu `tc_ldiv` (`1000:01E2`, `src/engine/m1000.cpp`).
Graphformat, Wegsuche und Bewegungsformel: [../formats/room.md](../formats/room.md#nod--wegegraphen).

Der aktuelle Graph steht in drei Zeigern:
- `DS:1D3E`: Graph.
- `DS:1D3A`: Kanten, je 16 Byte.
- `DS:1D36`: Knoten, je 16 Byte.

Fast jede Funktion setzt diese Zeiger neu aus Feld `+24` der Figur.

Benutzte Felder der Figur (Objekt-Sprite, 30h Byte):

| Offset | Inhalt |
|---|---|
| +00 | Typ (3 Bildblöcke je Richtung, 6/7 nur Spiegelung) |
| +02 | Flags (Bit 0 sichtbar, 6 gespiegelt, 7 schmutzig) |
| +09/+0A/+0C | Bild |
| +12 | Modus (6 laufen, 0Ah übergehen) |
| +14 | Tempo |
| +15 | Bilder je Richtung |
| +20 | nächste Figur der Ebene |
| +24 | far Graph |
| +28 | Knotenkennung, −1 unterwegs |
| +2A | Ebene |
| +2C | erstes Bild des Richtungsblocks |
| +2E | Zielrichtung |

## Funktionen
- **`walk_start(actor, id, dir)`**: Läuft zum Knoten mit der Kennung id und blickt danach in
  Richtung dir + 3.
  - Steht die Figur schon dort, wendet sie sich nur und liefert 2.
  - Zustand 0/1: volle Wegsuche, dann `walk_next_edge`. Bei einer Richtung 3–6 wird die
    Figur schmutzig markiert, ausgerichtet und die Funktion liefert 2. Sonst gibt sie 0
    (angekommen, keine Kante) oder −1 (Kante gesperrt) zurück.
  - Zustand 2 (läuft schon):
    - Gleiches Ziel: 1.
    - Ziel ist ein Endknoten der laufenden Kante: Bei beiden Endknoten wird `pred` gelöscht.
      Läuft die Figur schon zu diesem Ende hin, ergibt das 1, sonst kehrt sie um.
    - Sonst: neue Wegsuche. Liegt der näher am Ziel gelegene Endknoten in Laufrichtung, ergibt
      das 1, sonst kehrt sie um.
    - Umkehren: Schritt negieren, `actor_face(2)` (gegenüberliegender Bildblock), Rückgabe 2.
- **`walk_update(dt)`** (aus `world_update`): Läuft über alle Ebenen und deren Objektlisten.
  - Übergangen werden unsichtbare Figuren, Figuren ohne Graph und Figuren im Modus 0Ah.
  - **Eigenheit:** Die nächste Figur wird erst nach dem Rumpf gelesen (`+20`). Wechselt eine
    Figur die Ebene, läuft die Schleife in der Liste der neuen Ebene weiter.
  - `DS:1D3E` wird auch für übergangene Figuren gesetzt.
  - Zustand 1 (angekommen):
    - Kennung und Ebene des Knotens werden übernommen.
    - Standbild (Typ 6: Bild +0C, sonst +0C + Bilder je Richtung), Zustand 0.
    - Blick nach `+2E` + 3, falls `+2E` ≥ 0.
  - Zustand 2: `walk_advance`. Am Kantenende kommt die Figur genau auf den Knoten, danach
    folgt `walk_next_edge`:
    - −1: `+2E` = 2 und Zustand 1.
    - 0: Zustand 1.
    - 3…6: Figur ausrichten.
- **`walk_next_edge`**:
  - Schrittweite = `tc_ldiv(0x2A000, (int16)(Tempo·Länge))`. Das Produkt wird als 16 Bit mit
    Vorzeichen erweitert.
  - Tempo kommt aus der Figur in `Graph+0C`, nicht aus dem Parameter.
  - Bei Länge·Tempo = 0 teilt das Original durch 0 (INT 0). Der Port bricht mit einem
    Fehler ab.
- **`walk_to(actor, id, dir)`**: Setzt die Figur ohne Laufen auf den Knoten.
  - Bei dir < 0 kommt die Richtung aus der MBX-Zone mit der Kennung id
    (`(Zone+10 >> 12) & 3`).
    - dir < −2: Richtung wie gefunden.
    - −2 ≤ dir < 0: Richtung ^ 2.
    - Keine Zone: Richtung 2.
  - **Original-Bug:** Gibt es den Knoten nicht, ist die Figur schon aus ihrer Ebene gelöst und
    bleibt ausgehängt (Rückgabe 0).
- **`actor_place_on_graph(actor, graph, id, dir)`**: Löst die Figur vom alten Graphen, bindet
  Graph Nr. graph (`Graph+0C` = Figur), dann `walk_to`.
  - Bei ungültiger Nummer bleibt AX = Segment der NOD.
- **`actor_remove_from_graph`**: Setzt den Graphen der Figur als aktuell, auch wenn sie keinen
  hat. Dann liest das Original die Zeiger aus der Interrupt-Tabelle (0000:0004/0008). `+24`
  bleibt gesetzt.
- **`nod_block` / `nod_unblock`**: Setzen `+8` aller Kanten eines Knotens auf 3FFh bzw. 0.
  - Ein Knoten ohne Kante (Raum 23, Knoten 14: erste Kante −1) liest im Original Kante −1
    und deren Zufallsverweise. Die Schleife endet nur zufällig.
  - Der Port bricht nach 65536 Kanten ab.
- **`walk_stop(actor, dir)`**:
  - Spielt Geräusch 2.
  - Setzt die Animation der Figur **und** der Spielfigur zurück.
  - Richtet die Figur auf dir + 3 aus.
- **`actor_halt(actor)`**: `walk_to` auf den eigenen Knoten mit Richtung `+2C / (+15 + 1)`.
- **`walk_to_node(mode)`** (Name irreführend): Spielt eine Sequenz der Spielfigur `DS:176E`,
  wenn sie auf einem Knoten steht. Geräusch 2.

  | mode | Sequenz |
  |---|---|
  | 1 | 0, nur bei Blickblock 0 |
  | 2 | 1 |
  | 3 | 1, nur bei Blickblock 0 |
  | sonst | 0 |
- **`actor_face(actor, dir)`**:
  - Typ 3: `actor_set_dir_frames`. Block dir − 3; bei dir < 3 der gegenüberliegende Block
    `(+2C / n) ^ 2`. Blöcke über 2n sind gespiegelt.
  - Typ 6/7: `actor_set_mirror`. 3/4 ungespiegelt, 5/6 gespiegelt, sonst umschalten.

## Tests
`tests/re/test_walk_vs_original.py` vergleicht den ganzen Speicher.

Je Raum mit NOD:
- Die Spielfigur kommt per `actor_place_on_graph` auf einen zufälligen Graphen.
- Danach folgen 40 Schritte mit zufälligen Aufrufen: `walk_start`, `walk_update`/
  `sprites_update` mit verschiedenen dt, `walk_stop`, `actor_halt`, `walk_to` mit negativen
  Richtungen, Sperren/Freigeben, Umhängen/Lösen, `walk_to_node`, Graphwechsel und die
  near-Funktionen direkt.
- Dazu kommen `walk_advance` und `tc_ldiv` mit Zufallswerten.

Prüfstand-Korrektur dabei: Der Rücksprung-Wächter des Emulators lag bei `0F00:0000`
(linear F000h), also mitten in XP01 `15DC:1000`. Sein HLT überschrieb ein Codebyte von
`walk_to_node` (`xor ax, ax` wurde `xor si, sp`). Jetzt liegt er im Scratch-Segment
(`D000:0FF0`).

Ergebnis über alle Räume mit NOD: 3534 Fälle. Die 5 Abweichungen kamen aus `2EA0`: Eine Figur
mit Bild −7 zeichnete ein Müllbild, und das Original zählt Breite und Zeilen nur als Byte (siehe
[../formats/sprite.md](../formats/sprite.md)). Nach dem Port der Rohzeilen-Routinen stimmen
alle 5 gesicherten Zustände überein.
- Ein Schritt kehrt im Original nicht zurück: Raum 23, `walk_start` in `nod_relax`, Knoten ohne
  Kante, siehe `nod_block`.
- Abdeckung `15DC`: 201 von 216 Sprungzielen.
- Fehlende Ziele: `00AA…013E` in `sprite_layer_unlink`/`link` (Sonderfälle der Ebenenliste),
  `0335`, `05DD`, `0671`, `0847`, `0896`, `08A2`, `09D8`.
