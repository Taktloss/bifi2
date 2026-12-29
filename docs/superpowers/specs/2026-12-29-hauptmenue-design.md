# Hauptmenü, Einrichtung und besseres Bild – Entwurf (vom Nutzer bestätigt, 2026-12-29)

**Wunsch:** Hauptmenü und Einrichtung „so wie die anderen Spiele“, dazu ein besseres Spielbild.

## Verhalten
- Start ohne Optionen: Hauptmenü (Spielen, Einstellungen, Einrichtung, Beenden). Ohne gültige Daten
  steht statt „Spielen“ „Spieldaten wählen“. Nach dem Spielende geht es zurück ins Hauptmenü.
- `--setup` öffnet die Einrichtung. Jede andere Option startet wie bisher direkt; das Menü erscheint
  dann nur, wenn Daten fehlen oder nie eingerichtet wurde.
- F12 im Spiel: dasselbe Menü über dem angehaltenen Bild (Weiterspielen, Einstellungen, Einrichtung,
  Spiel beenden mit Rückfrage). Alle bisherigen Einstellungen bleiben.
- Ordnerwahl in einer eigenen Liste. Alles mit Maus, Tastatur und Gamepad, ein gemeinsamer Zeiger.
- Vor dem Spiel im Fenster, Vollbild erst mit „Spielen“.
- Bild: „Gleichmäßige Pixel“ wird Standard (gespeichertes „Scharf“ einmalig umgestellt), neu
  „Geglättet“, Scanlines werden zum Röhreneffekt. Nur die Anzeige ändert sich.

## Wege
1. **Eigene Menüzeilen auf dem vorhandenen Dear ImGui (gewählt):** freier Look, eine Markierung für
   alle Geräte, keine neue Abhängigkeit.
2. ImGui-Fenster nur umfärben: weniger Arbeit, sieht aber nicht aus wie die anderen Spiele.
3. Das Originalmenü erweitern: veränderte das Spiel und bräuchte die Daten schon vor der Einrichtung.

## Nicht-Ziele
Kein Original-Logo und keine Spielgrafik im Menü; keine Änderung an `src/engine`, `src/core`, `src/gfx`.

## Aufbau
`platform/menu.*` (Bedienung, Zeilen), `platform/menu_look.*` (Schriften, Klappe, Filmstreifen),
`platform/setup_ui.*` (Seiten), `platform/folder_list.*` (Ordner), `platform/upscale.*` (Glättung),
`platform/display.*` (Bild, Röhreneffekt), `main.cpp` (Ablauf). Prüfung: `tests/test_menu.cpp`.
