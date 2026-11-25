# Funktionen (generiert aus `re/symbols/*.names.txt`)

Nicht von Hand bearbeiten: `tools/re/gen_functions_md.py > docs/FUNCTIONS.md`.
Adressen: Ghidra-Konvention (Ladebasis 1000), siehe `docs/BINARY.md`.

## XP01 (821 Einträge)

### Modul 2FF3: DOS-Datei-I/O (Assembler). Handle-Tabelle CS:0108 (20 Byte, 0 = frei),

Fehler -> Aufruf über Zeiger CS:0125 (Standard 2FF3:0127: speichert -Fehlercode und
INT 21h/59h-Infos in CS:011D..0122).

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `2FF3:0005` | `dos_open` | `int __cdecl16far dos_open(char *name, int mode)` | INT 21h/3Dh; merkt Handle in CS:0108 |
| `2FF3:003A` | `dos_create` | `int __cdecl16far dos_create(char *name, int attr)` | INT 21h/3Ch; merkt Handle |
| `2FF3:0071` | `dos_close` | `int __cdecl16far dos_close(int handle)` | INT 21h/3Eh; trägt Handle aus |
| `2FF3:009F` | `dos_read` | `int __cdecl16far dos_read(int handle, void *buf, unsigned n)` | INT 21h/3Fh |
| `2FF3:00BE` | `dos_write` | `int __cdecl16far dos_write(int handle, void *buf, unsigned n)` | INT 21h/40h; n=0 -> 0 |
| `2FF3:00E1` | `dos_close_all` | `void __cdecl16far dos_close_all(void)` | schließt alle gemerkten Handles |
| `2FF3:0127` | `dos_error_default` |  | Standard-Fehlerroutine (near, über CS:0125) |
| `2FF3:0143` | `dos_reset_error_handler` | `void __cdecl16far dos_reset_error_handler(void)` | CS:0125 := 0127 |
| `2FF3:0150` | `dos_write_line` | `int __cdecl16far dos_write_line(int handle, char *s)` | schreibt s + CR LF; portiert |
| `2FF3:01AA` | `dos_seek` | `long __cdecl16far dos_seek(int handle, long pos)` | INT 21h/4200h (ab Dateianfang) |

### Modul 300F: Zahl aus Text (Assembler)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `300F:001A` | `parse_reset_handlers` | `void __cdecl16far parse_reset_handlers(void)` | setzt Fehlerzeiger CS:0011/0013 auf RET (CS:0019) |
| `300F:0026` | `parse_uint` | `unsigned __cdecl16far parse_uint(char *s)` | dezimal; CS:000A = Anzahl Ziffern, CS:000C/0E = Endzeiger; keine Ziffer -> CS:[0013](), Überlauf -> CS:[0011](); portiert |

### Modul 3017: Dateigröße

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `3017:0015` | `dos_file_size` | `long __cdecl16far dos_file_size(char *name)` | FindFirst (Attr 17h) mit eigener DTA; Größe oder -Fehlercode |

### Modul 302C: Zahl -> Text (statischer Puffer in CS:0080..0093)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `302C:000E` | `utoa_static` | `char * __cdecl16far utoa_static(unsigned v)` | dezimal, Ergebnis in CS-Puffer (nicht reentrant); portiert |
| `302C:0036` | `itoa_static` | `char * __cdecl16far itoa_static(int v)` | wie utoa_static, mit '-'; portiert |

### Modul 3035: Videomodus

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `3035:0004` | `video_set_mode` | `void __cdecl16far video_set_mode(int mode)` | INT 10h/00h; mode 8 = Hercules (CRTC 3B4, Tabelle ab 3035:003D, BIOS 0449=7) |

### Modul 303D: Zufallszahlen (Zustand 32 Bit in CS:0002 (lo) / CS:0004 (hi))

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `303D:0006` | `rnd_seed` | `long __cdecl16far rnd_seed(long seed)` | setzt Zustand, liefert alten |
| `303D:0024` | `rnd_range` | `int __cdecl16far rnd_range(int lo, int hi)` | vorzeichenlos: lo>=hi -> lo (Zustand unverändert); sonst s=s*0x0019660D+0x36191149, Ergebnis lo + (s>>16) % (hi-lo+1) |

### Modul 3044: Strings (Assembler; Achtung: Kopierfunktionen nehmen QUELLE zuerst)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `3044:000C` | `wstrlen` | `int __cdecl16far wstrlen(short *s)` | Anzahl 16-Bit-Wörter bis 0-Wort |
| `3044:0032` | `str_rfind` | `char * __cdecl16far str_rfind(char *s, char c)` | letztes c; nicht gefunden -> s+strlen(s); leer -> s |
| `3044:0062` | `str_find` | `char * __cdecl16far str_find(char *s, char c)` | erstes c; nicht gefunden -> s+strlen(s) |
| `3044:0090` | `str_find_index` | `int __cdecl16far str_find_index(char *s, char c)` | Index von c bzw. strlen(s) |
| `3044:00BA` | `str_copy_n` | `void __cdecl16far str_copy_n(char *src, char *dst, unsigned n)` | kopiert min(strlen+1, n) Bytes |
| `3044:00E8` | `str_copy` | `void __cdecl16far str_copy(char *src, char *dst)` |  |
| `3044:010E` | `str_cmp` | `int __cdecl16far str_cmp(char *a, char *b)` | -1/0/1, vergleicht bis min(Länge+1) |
| `3044:014C` | `str_cat` | `char * __cdecl16far str_cat(char *dst, char *src)` | liefert Zeiger auf neues Ende |
| `3044:0272` | `str_upper` | `char * __cdecl16far str_upper(char *s)` | In-place über Tabelle 3044:0172 (CP437, Umlaute -> Großbuchstaben) |
| `3044:0296` | `str_len` | `int __cdecl16far str_len(char *s)` |  |

### Modul 306F: Speicher

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `306F:0000` | `mem_set` | `void __cdecl16far mem_set(void *dst, char v, unsigned n)` |  |
| `306F:001E` | `mem_copy` | `void __cdecl16far mem_copy(void *src, void *dst, unsigned n)` | Quelle zuerst! |
| `306F:0042` | `mem_cmp_len` | `int __cdecl16far mem_cmp_len(void *a, void *b, int n)` | Länge des gleichen Präfixes (n<0: rückwärts), UNVERIFIED Details |

### Modul 3076: Dateinamen

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `3076:0002` | `path_set_ext` | `char * __cdecl16far path_set_ext(char *path, char *ext)` | ersetzt/ergänzt Endung: schreibt '.' + ext |
| `3076:002A` | `path_find_ext` | `char * __cdecl16far path_find_ext(char *path)` | Zeiger auf '.' der Endung bzw. Stringende (Trenner-Tabelle in CS) |

### Modul 307D: eigener Heap (Assembler). Blöcke in Paragraphen, Kopf mit Kennbyte

(55h/5Ah/8Ah/A8h) bei Offset 0Ah, Größe bei 0Eh; Freilisten nach Größenklasse (CS:0010..);
Fehler -> CS:[0000](), Zeigerprüfung über CS:[0004]. Allokationen werden mit dem Wort
CS:0034 gefüllt (Startwert 0000; ob es geändert wird: UNVERIFIED). Vollständige Beschreibung: `docs/modules/heap.md`.

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `307D:0036` | `heap_setup_internal` |  | near; DOS 4Ah (Programmblock verkleinern), Kopf in DGROUP:0000.. |
| `307D:0081` | `heap_init` | `void __cdecl16far heap_init(void)` | portiert |
| `307D:0110` | `heap_release_internal` |  | near; Block freigeben/verschmelzen |
| `307D:0300` | `heap_alloc_internal` |  | near; DX:AX = Größe in Byte -> AX = 0, ES = Blockkopf (sonst Fehlercode); portiert (`core/heap.cpp`) |
| `307D:0720` | `mem_free` | `int __cdecl16far mem_free(void *p)` | prüft Zeiger, gibt frei; portiert |
| `307D:0750` | `mem_alloc` | `void * __cdecl16far mem_alloc(unsigned size)` | ohne Füllen; Ergebnis seg:0000; portiert |
| `307D:0790` | `mem_alloc_fill` | `void * __cdecl16far mem_alloc_fill(unsigned size)` | füllt mit CS:0034; portiert |
| `307D:07D0` | `mem_alloc_huge_fill` | `void * __cdecl16far mem_alloc_huge_fill(long size)` | > 64 KB möglich, füllt; portiert |
| `307D:0840` | `mem_free2` | `int __cdecl16far mem_free2(void *p)` | wie mem_free, Ergebnis 0 außer bei ungültigem Zeiger; portiert |
| `307D:0870` | `mem_max_free` | `long __cdecl16far mem_max_free(void)` | größter freier DOS-Block in Bytes; portiert |
| `307D:08D4` | `heap_nop` | `void __cdecl16far heap_nop(void)` | nur RETF; Standardziel der exit-Hooks |

### Module 310A..3177: Turbo-C-2.01-Laufzeit (Signaturabgleich re/symbols/xp01.libsig.txt)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `310A:0005` | `tc_exit` | `void __cdecl16far tc_exit(int code)` | atexit-Tabelle DGROUP:2FA8 (32), Zähler 18BC; Hooks 18B0/18B4/18B8; dann _exit |
| `310A:0038` | `tc_atexit` | `int __cdecl16far tc_atexit(void *fn)` |  |
| `3110:0007` | `tc_longtoa` |  | __LONGTOA (pascal, RETF 0Eh) |
| `3110:008B` | `tc_itoa` | `char * __cdecl16far tc_itoa(int v, char *buf, int radix)` |  |
| `3110:00B8` | `tc_ultoa` | `char * __cdecl16far tc_ultoa(unsigned long v, char *buf, int radix)` |  |
| `3110:00D8` | `tc_ltoa` | `char * __cdecl16far tc_ltoa(long v, char *buf, int radix)` |  |
| `3120:0003` | `tc_memcpy` | `void * __cdecl16far tc_memcpy(void *dst, void *src, unsigned n)` |  |
| `3122:0034` | `tc_vprinter` |  | __VPRINTER (printf-Kern), Ausgabe über Rückruf |
| `3177:000B` | `tc_strputn` |  | Rückruf für sprintf |
| `3177:0040` | `tc_sprintf` | `int __cdecl16far tc_sprintf(char *buf, char *fmt, ...)` |  |
| `3177:0068` | `tc_vsprintf` | `int __cdecl16far tc_vsprintf(char *buf, char *fmt, void *args)` |  |

### Modul 29C8: PSM-2.00-Timerkern (Assembler, gemeinsam mit XP00 1B07). Doku: docs/modules/timer.md

Interrupt- und Treiber-Einstiege sind nur über CS-Zeiger erreichbar (Listing: tools/re/segdis.py).

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `29C8:02AC` | `timer_isr` |  | INT-8-Einstieg: CS:019E\|=1, jmp CS:[009C] (Zustandshandler) |
| `29C8:02B8` | `timer_isr_passthrough` |  | nur BIOS-Uhr: Zählstand akkumulieren, alten INT 8 (CS:008A) anspringen |
| `29C8:0A3F` | `timer_isr_counters` |  | Zählerblock fortschreiben (ms/120 Hz/100 Hz/10 Hz), siehe Doku |
| `29C8:0E57` | `timer_reconfigure` |  | near; CX = Feature-Flags -> wählt Handlerkette (CS:009C/009E/00BE/00DC/00E2...) |
| `29C8:0F2E` | `tdrv_set_callback_b6` |  | Treiber-API (Register ES:BX), UNVERIFIED Zweck |
| `29C8:0FE6` | `tdrv_set_dual_callback` |  | Treiber-API (AX,BX,CX,DX,ES:DI), UNVERIFIED Zweck |
| `29C8:1059` | `tdrv_set_periodic` |  | Treiber-API: Rückruf ES:BX alle AX PIT-Takte |
| `29C8:10EE` | `tdrv_set_periodic_stack` |  | Treiber-API: Rückruf ES:BX mit eigenem Stack (CS:00F2) alle AX Takte; portiert |
| `29C8:11BE` | `tdrv_set_stack` |  | Treiber-API: Stack ES:BX für 10EE; portiert |
| `29C8:11CC` | `timer_get_cb_stack` | `long __cdecl16far timer_get_cb_stack(void)` |  |
| `29C8:11DA` | `timer_set_cb_stack` | `long __cdecl16far timer_set_cb_stack(void *stack_top)` | NULL -> Slots löschen |
| `29C8:1236` | `timer_slot_get_rate` | `int __cdecl16far timer_slot_get_rate(int slot)` |  |
| `29C8:1253` | `timer_slot_set_rate` | `int __cdecl16far timer_slot_set_rate(int slot, int rate)` |  |
| `29C8:1289` | `timer_slot_get_callback` | `long __cdecl16far timer_slot_get_callback(int slot)` |  |
| `29C8:12A8` | `timer_slot_clear` | `long __cdecl16far timer_slot_clear(int slot)` |  |
| `29C8:12D0` | `timer_slot_set_internal` |  | near; BX = Slot (10 Byte ab CS:0116), AX = Rate, [BP+8] = Rückruf |
| `29C8:1402` | `timer_slot_set` | `long __cdecl16far timer_slot_set(int slot, void *callback, int rate)` | Rate in 1/100 s (Teiler von 11930 PIT) |
| `29C8:1429` | `timer_set_hook17a` | `long __cdecl16far timer_set_hook17a(void *fn)` | UNVERIFIED Zweck |
| `29C8:1461` | `timer_set_hook188` | `long __cdecl16far timer_set_hook188(void *fn)` | UNVERIFIED Zweck |
| `29C8:14BB` | `timer_catch_up` |  | near; aufgelaufene Takte CS:00CC/00CE auf Zählerblock und Slots verteilen |
| `29C8:15CC` | `tdrv_exclusive_rate` |  | Treiber-API: AX = PIT-Teiler, ES:BX = Rückruf (exklusiv); AX=0 beendet |
| `29C8:1664` | `timer_get_base_rate` | `int __cdecl16far timer_get_base_rate(void)` |  |
| `29C8:166D` | `timer_set_base_rate` | `int __cdecl16far timer_set_base_rate(unsigned pit_divisor)` | < 100 ignoriert, gibt alte Grundrate zurück; portiert |
| `29C8:1703` | `timer_get_counters` | `void * __cdecl16far timer_get_counters(void)` |  |
| `29C8:170F` | `timer_set_counters` | `void * __cdecl16far timer_set_counters(void *block)` | Block: ms, 3x 1/120 s, 4x 1/100 s, 4x 1/10 s (Wörter) |
| `29C8:1753` | `timer_get_flags` | `int __cdecl16far timer_get_flags(void)` | CS:0088 & 0F6Fh |
| `29C8:175F` | `timer_update` | `void __cdecl16far timer_update(void)` | catch_up nur im Exklusivmodus |
| `29C8:1781` | `timer_calib_callback` |  | Rückruf während der Kalibrierung (Binärsuche über CS:177B/177D) |
| `29C8:17F4` | `timer_calib_once` |  | near |
| `29C8:184F` | `timer_calibrate` | `int __cdecl16far timer_calibrate(void)` | Schleifendurchläufe je 0x4000 PIT-Takte (8 Messungen gemittelt) |
| `29C8:1883` | `timer_init` | `void __cdecl16far timer_init(void)` | BIOS-Tick-Schleife (CS:019F), INT 8 umbiegen, kalibrieren -> CS:00AA, CS:0092 = /2 |
| `29C8:18FB` | `timer_shutdown` | `int __cdecl16far timer_shutdown(void)` | PIT0 = 65536, INT 8 zurück, Lautsprecher aus |
| `29C8:1958` | `timer_is_installed` | `int __cdecl16far timer_is_installed(void)` |  |
| `29C8:1965` | `timer_watchdog` | `int __cdecl16far timer_watchdog(void)` | IRQ ausgeblieben + PIT steht -> PIT neu laden |
| `29C8:19E9` | `timer_set_watchdog_mode` | `int __cdecl16far timer_set_watchdog_mode(int mode)` |  |
| `29C8:1A20` | `cpu_speed_index` | `int __cdecl16far cpu_speed_index(int bios_ticks)` | von XP01 nicht aufgerufen |

### Modul 2819: Eingabe/Cursor (Assembler, = XP00 1888). Doku: docs/modules/input.md

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `2819:0000` | `cursor_set_pos` | `void __cdecl16far cursor_set_pos(int x, int y)` | begrenzt auf DS:03AA..03B0, zeichnet neu |
| `2819:00C0` | `cursor_anim_reset` |  | near |
| `2819:00DB` | `input_build_event` |  | near; füllt Ereignis DS:19A6 (Typ), 19A8 (Shift), 19AA (Code), 19AC.. (Pos/Hotspot), 19B8 (Zone) |
| `2819:01A2` | `input_peek_event` | `void * __cdecl16far input_peek_event(void)` | -> DS:19A6 |
| `2819:01B0` | `input_get_event` | `void * __cdecl16far input_get_event(void)` | inkl. Tastaturübersetzung, BIOS 0040:0017 & 1F |
| `2819:0210` | `zone_remove` | `void __cdecl16far zone_remove(void *zone)` | trotz Name: Zone (neu) vorn einhängen (zone_push_front); Port m2819.cpp |
| `2819:0233` | `zone_drop_first` | `void __cdecl16far zone_drop_first(int n)` | n Einträge vom Listenkopf DS:0496 entfernen |
| `2819:0270` | `cursor_save_bg` |  | near; aus A000 in Puffer [DS:045A + (DS:0458^4)] |
| `2819:02B6` | `cursor_clip` |  | near |
| `2819:0338` | `cursor_draw` |  | near; Farbe 0 transparent |
| `2819:037F` | `cursor_restore_bg` |  | near |
| `2819:03B8` | `cursor_restore_bg_cur` |  | near |
| `2819:03CA` | `cursor_save_bg_from` | `void __cdecl16far cursor_save_bg_from(void *dst, void *src)` | UNVERIFIED Parameter |
| `2819:0409` | `cursor_draw_to` | `void __cdecl16far cursor_draw_to(void *shape, void *dst)` | UNVERIFIED Parameter |
| `2819:04C1` | `kbd_hook_int9` |  | near; AX=1 einhängen (Handler 050A) / AX=0 aushängen |
| `2819:050A` | `kbd_isr_gamekeys` |  | INT 9: Tabelle CS:0462 Scancode->Spieltaste 1..12, Zustand CS:0456+n; sonst alter INT 9 |
| `2819:053E` | `kbd_isr_chain` |  | jmp alter INT 9 (CS:0450) |
| `2819:0544` | `kbd_restore` | `void __cdecl16far kbd_restore(void)` |  |
| `2819:055F` | `kbd_set_keymap` | `void __cdecl16far kbd_set_keymap(unsigned char *scancodes12)` |  |
| `2819:0590` | `kbd_gamekeys_mode` | `int __cdecl16far kbd_gamekeys_mode(int on)` | <0 nur abfragen |
| `2819:05C2` | `kbd_cursor_keys` |  | near; Cursor per Tasten (8 Richtungen, Beschleunigung DS:0468/046A/046C) |
| `2819:0720` | `kbd_isr_buffered` |  | INT 9: blockt Pause/Strg+Pause/Strg+Alt+Entf, ruft BIOS, holt BIOS-Puffer in CS:06D0 (32 Wörter) |
| `2819:07A1` | `kbd_buffered_install` |  | near |
| `2819:07B3` | `kbd_buffered_flush` |  | near |
| `2819:07CA` | `kbd_peek_near` |  | near |
| `2819:07E9` | `kbd_peek` | `int __cdecl16far kbd_peek(void)` |  |
| `2819:07ED` | `kbd_wait` | `int __cdecl16far kbd_wait(void)` | blockierend |
| `2819:0818` | `kbd_get_near` |  | near |
| `2819:0843` | `kbd_get` | `int __cdecl16far kbd_get(void)` | 0 = keine Taste |
| `2819:0847` | `kbd_flush` | `void __cdecl16far kbd_flush(void)` |  |
| `2819:0850` | `kbd_scancode_table` |  | Daten: Scancodes für Tastenübersetzung |
| `2819:0891` | `key_next_event` |  | near; Taste holen und übersetzen: AH = Klasse, AL = Code |
| `2819:0899` | `key_peek_event` |  | near |
| `2819:08A1` | `key_translate` |  | near; ESC/Enter/Strg-Enter/Rück/Entf/Tab, F-Tasten, Ziffernblock ... |
| `2819:0987` | `key_peek_event_far` | `int __cdecl16far key_peek_event_far(void)` |  |
| `2819:098D` | `key_next_event_far` | `int __cdecl16far key_next_event_far(void)` |  |
| `2819:0993` | `key_wait_event` | `int __cdecl16far key_wait_event(void)` |  |
| `2819:099D` | `kbd_flush2` | `void __cdecl16far kbd_flush2(void)` |  |
| `2819:09A1` | `key_translate_far` | `int __cdecl16far key_translate_far(int key)` |  |
| `2819:09B0` | `zone_remove_checked` | `int __cdecl16far zone_remove_checked(void *zone)` |  |
| `2819:09E0` | `zone_find_prev` |  | near |
| `2819:0A07` | `zone_unlink` |  | near |
| `2819:0A20` | `zone_push_front` |  | near |
| `2819:0A35` | `zone_append` |  | near |
| `2819:0A67` | `zone_insert_after` |  | near; tatsächlich: Zone dx:bx VOR Knoten cx:di einfügen (nicht gefunden: vorn) |
| `2819:0A8E` | `zone_replace` |  | near; tatsächlich: Zone dx:bx NACH Knoten cx:di einfügen |
| `2819:0AB0` | `cursor_show` | `int __cdecl16far cursor_show(void)` |  |
| `2819:0B02` | `cursor_hide` | `int __cdecl16far cursor_hide(void)` |  |
| `2819:0B2A` | `cursor_hide_in_rect` | `int __cdecl16far cursor_hide_in_rect(int x, int y, int w, int h)` |  |
| `2819:0B8A` | `cursor_freeze` | `int __cdecl16far cursor_freeze(void)` |  |
| `2819:0B9A` | `cursor_unfreeze` | `int __cdecl16far cursor_unfreeze(void)` |  |
| `2819:0BE0` | `cursor_define_shape` | `void __cdecl16far cursor_define_shape(void *src, void *dst)` | 32 Byte Formdefinition |
| `2819:0C80` | `input_init` | `int __cdecl16far input_init(void)` | Maus da? (INT-33h-Vektor, Reset), Rückgabe DS:0394 |
| `2819:0CEE` | `input_shutdown` | `void __cdecl16far input_shutdown(void)` |  |
| `2819:0D10` | `input_timer_slot` | `void __cdecl16far input_timer_slot(int ticks)` | Timer-Slot 0 (50 Hz) |
| `2819:0D32` | `input_tick` |  | near |
| `2819:0D79` | `mouse_read_accel` |  | near; INT 33h/0Bh + 05h, Beschleunigung, Teiler DS:047A/047C, Grenzen DS:03AA..03B0 |
| `2819:0E9B` | `input_zones_and_anim` |  | near; Zonen-Treffertest (Liste DS:0496), Cursorform/Animation |
| `2819:1198` | `cursor_anim_random` |  | near; s = s*0x3E5 + 0x3F1 (+Übertrag), Zustand DS:19BC |
| `2819:11F8` | `cursor_select_shape` |  | near |
| `2819:1297` | `cursor_refresh_shape` | `void __cdecl16far cursor_refresh_shape(void)` |  |
| `2819:12C3` | `cursor_move_overlap` |  | near; Neuzeichnen bei überlappender Bewegung |
| `2819:1547` | `input_reset` |  | near |
| `2819:15B1` | `input_reset_far` | `void __cdecl16far input_reset_far(void)` |  |

### Modul 2B72: Zeichenfläche/Grafikprimitive (Assembler, = XP00 19D4). Aktuelle Fläche:

CS:02EE (far Basis), CS:02F2 Breite (= Zeilenabstand), CS:02F4 Höhe. Bild = {w, h, Pixel}.

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `2B72:0008` | `surf_get_image` | `void __cdecl16far surf_get_image(int x, int y, int w, int h, void *dst)` | schreibt w,h + Pixel |
| `2B72:0048` | `surf_put_image` | `void __cdecl16far surf_put_image(int x, int y, void *img)` | deckend |
| `2B72:0082` | `surf_put_image_part` | `void __cdecl16far surf_put_image_part(int x, int y, void *img, int sx, int sy, int w, int h)` |  |
| `2B72:00D2` | `surf_fill_rect` | `void __cdecl16far surf_fill_rect(int x, int y, int w, int h, int color)` |  |
| `2B72:010A` | `surf_clear` | `void __cdecl16far surf_clear(int color)` |  |
| `2B72:0130` | `vga_wait_vretrace` | `void __cdecl16far vga_wait_vretrace(void)` | 3DAh Bit 3: Ende abwarten, dann Beginn |
| `2B72:0140` | `surf_hline` | `void __cdecl16far surf_hline(int x, int y, int len, int color)` |  |
| `2B72:0170` | `surf_vline` | `void __cdecl16far surf_vline(int x, int y, int len, int color)` |  |
| `2B72:019A` | `surf_get` | `void __cdecl16far surf_get(void *desc)` | {w, h, far ptr} |
| `2B72:01BA` | `surf_blit_to_screen` | `void __cdecl16far surf_blit_to_screen(int sx, int sy, int w, int h, int dx, int dy)` | nach A000, Zeile 320 |
| `2B72:020E` | `video_set_mode13` | `int __cdecl16far video_set_mode13(void)` | liefert alten Modus |
| `2B72:0224` | `surf_set` | `void __cdecl16far surf_set(void *desc)` | NULL -> A000:0000, 320x200 |
| `2B72:026A` | `surf_frame_rect` | `void __cdecl16far surf_frame_rect(int x, int y, int w, int h, int color)` |  |
| `2B72:02AC` | `vga_detect` | `int __cdecl16far vga_detect(void)` | INT 10h/1Bh; <0 = keine VGA |
| `2B72:031A` | `glyph_row_jumptab` |  | 256 near-Zeiger auf Schnipsel 051B..0C91 (8 Pixel je Bitmuster setzen) |

### Modul 10D7: Palette, Großblock-I/O, Zeiger-Relokation (Assembler, = XP00 11E8)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `10D7:0008` | `vga_set_palette` | `void __cdecl16far vga_set_palette(void *rgb, int start, int count)` | 3C8h/3C9h, 6-Bit-Werte |
| `10D7:002B` | `pal_scale` | `void __cdecl16far pal_scale(void *src, void *dst, int count, unsigned factor)` | min(63, (v*f>>8) + Bit7(v*f)); f=0 -> 0 |
| `10D7:0073` | `file_read_huge` | `int __cdecl16far file_read_huge(int handle, void *buf, long n)` | Stücke <= 0x7E00; 1 = alles gelesen |
| `10D7:00DD` | `file_write_huge` | `int __cdecl16far file_write_huge(int handle, void *buf, long n)` |  |
| `10D7:0147` | `reloc_offset_list` | `int __cdecl16far reloc_offset_list(long *table)` | 0-terminierte uint32-Offsets (rel. zur Tabelle) -> Far-Zeiger; Anzahl |
| `10D7:018C` | `reloc_offsets` | `void __cdecl16far reloc_offsets(void *base, long *table, int n)` | n Offsets rel. zu base -> Far-Zeiger |
| `10D7:01C9` | `reloc_offsets_nz` | `void __cdecl16far reloc_offsets_nz(void *base, long *table, int n)` | wie oben, 0 bleibt NULL |
| `10D7:020D` | `ptr_normalize` | `void * __cdecl16far ptr_normalize(void *p)` |  |
| `10D7:0220` | `ptr_add` | `void * __cdecl16far ptr_add(void *p, long off)` | normalisiert |
| `10D7:0243` | `mem_copy_huge` | `void __cdecl16far mem_copy_huge(void *src, void *dst, long n)` |  |
| `10D7:02AB` | `video_enable` | `void __cdecl16far video_enable(void)` | INT 10h AX=1200h BL=36h |
| `10D7:02BB` | `video_disable` | `void __cdecl16far video_disable(void)` | INT 10h AX=1201h BL=36h (Bildschirm aus) |
| `10D7:02CB` | `break_handler` |  | setzt DS, ruft fatal_exit(0,0) |

### Modul 1104: Systemdienste (C). Init/Exit, Dateien laden/speichern, FGROUP, Kommandozeile.

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1104:000A` | `sys_init` | `void __cdecl16far sys_init(void)` | DOS>=3.30, VGA, PSMCFG4.DAT, PSMDRV, Timer, Sound, Eingabe; Sprungtabelle 1104:0612 (Soundkarten-Fälle) |
| `1104:061E` | `cursor_set_visible` | `void __cdecl16far cursor_set_visible(int on)` |  |
| `1104:0640` | `cursor_set_select` | `int __cdecl16far cursor_set_select(int set)` | 1..4: Formsatz DS:02D4/0314/0354/0374 -> aktiv DS:03D4; alter Wert DS:19D6 |
| `1104:084E` | `fatal_exit` | `void __cdecl16far fatal_exit(char *fmt, ...)` | alles herunterfahren, Meldung ausgeben (NULL = keine), tc_exit |
| `1104:09C0` | `unpack_in_memory` | `void * __cdecl16far unpack_in_memory(void *src, long srclen, void *dst, long dstmax)` | RIB oder roh; dst NULL -> allozieren |
| `1104:0AE4` | `file_load` | `void __cdecl16far file_load(void *fileinfo)` | {+00 Name[81], +51 Größe, +55 Max, +59 Puffer}; RIB-Dateien werden entpackt |
| `1104:0C81` | `fileinfo_alloc` |  | alloziert Puffer für file_load |
| `1104:0CAB` | `fileinfo_free` |  |  |
| `1104:0CE7` | `path_make` | `void __cdecl16far path_make(char *name, char *dst, int max)` | ohne '*' wird das Programmverzeichnis (argv[0]) vorangestellt, mit '*' bleibt der Name (ohne '*') unverändert |
| `1104:0D58` | `file_load_into` | `long __cdecl16far file_load_into(char *name, void *buf, long max)` |  |
| `1104:0E0D` | `file_save` | `void __cdecl16far file_save(char *name, void *buf, long n)` |  |
| `1104:0E6C` | `cmdline_option` | `char * __cdecl16far cmdline_option(char *name)` | sucht Schalter in argv (Großschreibung); Rest-String |
| `1104:0F42` | `xalloc` | `void * __cdecl16far xalloc(long size)` | mem_alloc_huge_fill oder fatal „Zuwenig Hauptspeicher frei!“ |
| `1104:0F71` | `con_printf` |  | Meldung ausgeben (Formatierung, dann con_puts) |
| `1104:1016` | `con_puts` |  | dos_write(1, s, strlen) |
| `1104:1045` | `file_exists` | `int __cdecl16far file_exists(char *name)` |  |
| `1104:106B` | `file_seek_or_die` | `void __cdecl16far file_seek_or_die(char *name, int handle, long pos)` |  |
| `1104:109C` | `res_load_from_group` |  | ptr_add + unpack_in_memory; UNVERIFIED Parameter |
| `1104:10F1` | `version_check` |  | /VERSION, RESOURCE\PRGVER.DAT |
| `1104:11A9` | `fgroup_open` | `void * __cdecl16far fgroup_open(char *name, void *fg)` | docs/formats/fgroup.md |
| `1104:1556` | `fgroup_load` | `void * __cdecl16far fgroup_load(void *fg, int idx, void *buf, long max)` | lädt + entpackt Eintrag; NULL bei Null-Eintrag |
| `1104:16FC` | `fgroup_close_file` | `void __cdecl16far fgroup_close_file(void *fg)` |  |
| `1104:171B` | `fgroup_header_size` | `long __cdecl16far fgroup_header_size(void *fg)` | n*12 + 8 |
| `1104:172F` | `memgroup_size` | `long __cdecl16far memgroup_size(void *table, int i)` | size[i] einer Speicher-Gruppe |
| `1104:175E` | `memgroup_get` | `void * __cdecl16far memgroup_get(void *table, int i, void *buf, long max)` |  |
| `1104:17A5` | `memgroup_reloc` | `int __cdecl16far memgroup_reloc(void *table)` | Offsets -> Zeiger, "NULLPTR"-Einträge -> NULL |
| `1104:069C` | `snd_play_music` | `void __cdecl16far snd_play_music(void *song, int mode)` | "PLX"-Daten oder Liedstruktur (+10/+14/+34/+38); mode -1 = merken |
| `1104:0798` | `snd_fade_music` | `void __cdecl16far snd_fade_music(int speed)` | <0: warten bis Ende |
| `1104:07E9` | `snd_stop_music` | `void __cdecl16far snd_stop_music(void)` |  |
| `1104:080B` | `snd_play_sfx` | `void __cdecl16far snd_play_sfx(void *sfx, int a2, int arg)` | gibt nur das 4. Argumentwort (`[bp+0Ch]`) an Treiber 2975:0431 weiter; `a2` unbenutzt |
| `1104:0837` | `snd_stop_sfx` | `void __cdecl16far snd_stop_sfx(void)` |  |
| `1104:08D1` | `pal_set` | `void __cdecl16far pal_set(void *rgb, int start, int count)` | VGA + Schattenpalette DS:19E8 |
| `1104:090E` | `pal_load` | `void __cdecl16far pal_load(unsigned char *p)` | {start, count (0=256), rgb[]}; 0..7F zusätzlich transformiert nach 80..FF (12AF:01EF) |
| `1104:097A` | `ptrlist_append` | `int __cdecl16far ptrlist_append(void **list, void *p)` |  |
| `1104:09B0` | `con_printf_wrap` | `void __cdecl16far con_printf_wrap(char *fmt, ...)` |  |

### Modul 12D5: Raum laden/entladen (C)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `12D5:0002` | `room_load_devfiles` |  | near; Entwicklermodus: RESOURCE.TMP\RDAT\ROOMnn.{NOD,ANI,OMP,DLG,MBX,RDO} |
| `12D5:010A` | `room_load` | `void __cdecl16far room_load(void)` | lädt Raum DS:200C (bzw. 25h/26h für Art 2/4) aus BFROOM, verteilt Teile auf Globals |
| `12D5:0D62` | `room_unload` | `void __cdecl16far room_unload(void)` |  |

### Modul 16E3: Raumdarstellung (C)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `16E3:0005` | `sprite_draw_entry` |  | near; Sprite-Eintrag (0x20 Byte) zeichnen: Skalierung +0E/+10 (0x100=1), Anker +03 (1 Mitte, 2 Fuß), Dirty-Test 2C3C:20C1 |
| `16E3:01E1` | `room_redraw` | `void __cdecl16far room_redraw(void)` | je Ebene: Dirty-Kacheln (Typ 1 Byte-Karte, Typ 2 Wort-Maske), statische Sprites (+0C), dynamische Liste (+10) |
| `16E3:047E` | `room_find_layer_sprite` | `void * __cdecl16far room_find_layer_sprite(int id)` | +13 == id |
| `16E3:04EF` | `room_find_object` | `void * __cdecl16far room_find_object(int id)` | Objekte (0x30) bzw. Ebenen-Listen |

### Modul 2C3C: Dirty-Blöcke (Assembler, = XP00 1604). Raster 4x4 Pixel, 80x50 Flagbytes in CS:0000..0F9F,

Spanliste ab CS:0FA0. Doku folgt in docs/modules/render.md

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `2C3C:1FA4` | `dirty_clear_all` | `void __cdecl16far dirty_clear_all(void)` |  |
| `2C3C:1FB5` | `dirty_age` | `void __cdecl16far dirty_age(void)` | jedes Flag >>= 1 |
| `2C3C:1FC4` | `dirty_mark_all` | `void __cdecl16far dirty_mark_all(void)` | alle = 1 |
| `2C3C:1FD6` | `dirty_rect_blocks` |  | near; Pixelrechteck -> Blockbereich (auf 320x200 begrenzt), CF=1 wenn leer |
| `2C3C:2036` | `dirty_mark` | `void __cdecl16far dirty_mark(int x, int y, int w, int h)` | = 1 |
| `2C3C:2063` | `dirty_mark_or` | `void __cdecl16far dirty_mark_or(int x, int y, int w, int h)` | \|= 1 |
| `2C3C:2094` | `dirty_mark3` | `void __cdecl16far dirty_mark3(int x, int y, int w, int h)` | = 3 (zwei Bilder lang) |
| `2C3C:20C1` | `dirty_test` | `int __cdecl16far dirty_test(int x, int y, int w, int h)` | 0 oder Anzahl Blockzeilen ab der ersten markierten bis Rechteckende |
| `2C3C:20F2` | `dirty_test_spread` | `int __cdecl16far dirty_test_spread(int x, int y, int w, int h)` | markiert ganzes Rechteck (=1), falls ein Block markiert |
| `2C3C:2134` | `dirty_test_spread_or` | `int __cdecl16far dirty_test_spread_or(int x, int y, int w, int h)` |  |
| `2C3C:217A` | `dirty_copy_blocks` | `void __cdecl16far dirty_copy_blocks(void *src, void *dst)` | markierte 4x4-Blöcke kopieren (Zeile 320) |
| `2C3C:21EA` | `dirty_build_spans` | `void __cdecl16far dirty_build_spans(void)` |  |
| `2C3C:226E` | `dirty_copy_spans` | `void __cdecl16far dirty_copy_spans(void *src, void *dst)` |  |
| `2C3C:22B6` | `dirty_copy_age` | `void __cdecl16far dirty_copy_age(void *src, void *dst)` | Flag >>= 1, kopieren wenn danach != 0 (also Flag >= 2); per Emulation belegt |
| `2C3C:2326` | `copy_rect_mark` | `void __cdecl16far copy_rect_mark(void *src, void *dst, int x, int y, int w, int h)` | Original-Bug: je "Zeile" w Byte ohne Zeilenvorschub (kopiert w*h zusammenhängende Byte) |
| `2C3C:23C0` | `dirty_to_tilemap` | `int __cdecl16far dirty_to_tilemap(void *map, int tw, int th, int cols, int rows)` | 4x4-Flags -> Kachel-Dirtykarte; UNVERIFIED Parameterreihenfolge |
| `2C3C:23F8` | `dirty_to_tilemap_row` |  | near |

### Modul 27C7: Bildskalierung (Assembler, = XP00 1840). DDA mit 8.8-Faktoren, negativ = gespiegelt.

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `27C7:0038` | `scale_core` |  | near; AX = Zielbreite (vorzeichenbehaftet), BX = Zielhöhe; Zeilen-/Spaltenschritt über Tabellen CS:0018/0028 |
| `27C7:0430` | `scale_block` | `void __cdecl16far scale_block(void *src, void *dst, int sw, int sh, int spitch, int dw, int dh, int dpitch)` | Parameter per Differenztest bestätigt |
| `27C7:0470` | `sprite_scale` | `unsigned __cdecl16far sprite_scale(void *src, void *dst, unsigned max, int sx, int sy)` | neu = (\|s\|*w + 0x7F) >> 8; Rückgabe Größe oder 0; nur Rohbilder |

### Modul 1D84: Abspann nach der Schlussszene (docs/modules/outro.md)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1D84:0008` | `outro_play` | `void __cdecl16far outro_play(void)` | Panel schließt, Raumbild schrumpft in den Rahmen, Schlussbild INTROS 6/7, Rolltext bis Klick/Taste; Differenztest |

### Modul 1DE4: Bildeffekte (Assembler, = XP00 1215)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1DE4:0008` | `vga_wait_retrace_near` |  | near; Register erhalten |
| `1DE4:001C` | `lerp8_clamp` |  | near; AX..BX mit CX/256 (CX>=256 -> BX), gerundet |
| `1DE4:0022` | `lerp8` |  | near |
| `1DE4:004E` | `rect_lerp` | `int __cdecl16far rect_lerp(void *r, int t)` | Felder +0/+2/+4 -> +6/+8/+A, Ergebnis +10..+16; UNVERIFIED Semantik |
| `1DE4:00A0` | `span_image_blit` | `void __cdecl16far span_image_blit(void *img, void *surf)` | nach Retrace; Spanformat UNVERIFIED |
| `1DE4:00D7` | `checker_fill` | `void __cdecl16far checker_fill(int x, int y, int w, int h, void *surf)` | jedes 2. Pixel Farbe 0 |
| `1DE4:0123` | `rect_set_bit7` | `void __cdecl16far rect_set_bit7(int x, int y, int w, int h, void *surf)` | Pixel \|= 80h (obere, transformierte Palettenhälfte) |
| `1DE4:0158` | `image_to_grey` | `void __cdecl16far image_to_grey(void *rgb, int base, void *src, void *dst)` | Index -> base + ((20r+36g+8b)>>8) |
| `1DE4:01B7` | `image_mosaic` | `void __cdecl16far image_mosaic(void *src, void *dst, int bw, int bh)` | Blockmittelwert der Indizes |
| `1DE4:0258` | `image_add_rect` | `void __cdecl16far image_add_rect(void *img, int x, int y, int w, int h, int delta)` |  |
| `1DE4:0289` | `copy_band_interlaced` | `void __cdecl16far copy_band_interlaced(void *src, void *dst, int w)` | 64 Zeilen, Abstand 640, nach Retrace |
| `1DE4:02EA` | `clear_band_interlaced` | `void __cdecl16far clear_band_interlaced(void *dst, int w)` |  |

### Modul 19B6: Raum-Ablaufsteuerung, Bildschleife, Verb-/Inventarzustand (C). Doku: docs/modules/frameloop.md

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `19B6:0004` | `room_enter` | `void __cdecl16far room_enter(void)` | Spieler/Raum laden (12D5:010A), Animation DS:2018+Raum*32 |
| `19B6:0042` | `verb_state_reset` |  | near; DS:2D38..2D64 = 0, DS:2D6E = 2 |
| `19B6:00BB` | `room_show` | `void __cdecl16far room_show(void)` | erster Aufbau, Musik (DS:2D08), Einblendung |
| `19B6:018E` | `room_leave` | `void __cdecl16far room_leave(void)` | Ausblenden; zufälliger Übergang rnd_range(1,6) -> 1B7E:0215 |
| `19B6:01E9` | `game_frame` | `void __cdecl16far game_frame(void)` | dt = DS:1CEA; world_update; zeichnen; present |
| `19B6:0202` | `frame_present` | `void __cdecl16far frame_present(void)` | 180C:15F2, screen_present, dirty_clear_all |
| `19B6:1588` | `world_update` | `int __cdecl16far world_update(int dt)` | dt in 1/120 s |
| `19B6:15DB` | `dlg_say_next` |  | (char far *zaehler, int baum0, ..., -1): Baum [zaehler] sprechen (dlg_say), zaehler++ bis zum letzten; Baum-ID > 0x32 -> Abbruch DS:0615 |
| `19B6:164D` | `dlg_say_next_obj` |  | (int obj, int b, char far *zaehler, int baum0, ..., -1): wie dlg_say_next, Ausgabe über 19B6:16C4(obj, b, baum) |
| `19B6:16C4` | `verb_set_target` |  | (int obj, int dir, int baum): stellt „sprechen mit obj“ ein wie eine Spielerwahl (2D38 = 3, 2D3A = 7, 2D3C = obj, 2D44 = 3, 2D6E = 1; obj >= 0x30 Zone aus Liste DS:2D04, sonst Gegenstand DS:10AA), läuft mit `walk_start` zu obj, dann `dlg_say(baum)`. Ohne Treffer `2D46 \|= 0xFFFE` (sic, vermutlich `\|= 1` gemeint). obj >= 0x100: nur Laufen und Sprechen |
| `19B6:184D` | `sfx_play_id` | `void __cdecl16far sfx_play_id(int id)` | Geräusch aus Tabelle DS:1F4A (far Zeiger) über snd_play_sfx(p, 0) |

### Modul 1B7E: Bildschirmausgabe, Übergänge, Schrift (C, = XP00 1248)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1B7E:000E` | `screen_present` | `void __cdecl16far screen_present(void)` | Dirty-Spans nach A000, Mauszeiger einblenden; kein VSync |

### Modul 13F7: Sprite-Animation und ANI-Interpreter (C). Doku: docs/formats/ani.md

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `13F7:0001` | `sprite_mark_dirty` | `void __cdecl16far sprite_mark_dirty(void *spr)` | Flag 80h, Rechteck (mit Skalierung/Anker) als dirty |
| `13F7:011C` | `sprite_anim_step` |  | near; Bildwechsel je Modus +12 (Tabelle 13F7:02BA) |
| `13F7:02D0` | `sprites_update` | `void __cdecl16far sprites_update(int dt)` | alle Ebenen-Sprites: Wartezeit +16 -= dt |
| `13F7:03A0` | `sprite_set_frame` | `void __cdecl16far sprite_set_frame(void *spr, int frame)` | <0: verstecken |
| `13F7:1CF9` | `sprite_play_seq` | `void __cdecl16far sprite_play_seq(void *spr, int seq)` | nur Sprite-Typ 7/8/9: ANIS-Sequenz seq starten (anis_start_sequence) |
| `13F7:1DAE` | `sprite_play_seq_any` | `int __cdecl16far sprite_play_seq_any(void *spr, int seq)` | wie sprite_play_seq, aber Typ 0 (mit ANIS-Bindung) und 0x0A; liefert Startwert |
| `13F7:0436` | `anis_check_trigger` |  | near |
| `13F7:0532` | `anis_start_sequence` |  | near; Sequenz n starten (Offset +78[n]) |
| `13F7:05BF` | `anis_jump` |  | near |
| `13F7:05F2` | `anis_run` |  | near; Zustandsmaschine +07 (Tabelle 0C5D), Opcodes über DS:0514 |
| `13F7:0C6B` | `anis_step_linked` |  | near |
| `13F7:0D26` | `ani_op_step_linked` |  | near; Opcode-Thunk -> anis_step_linked |
| `13F7:0CF9` | `anis_step_parts` |  | near |
| `13F7:0D37` | `ani_op_end` |  | Opcode 00 |
| `13F7:0D7D` | `ani_op_return` |  | Opcode 01 |
| `13F7:0E66` | `ani_op_loop_end` |  | Opcode 02; Schleifenzähler +58[Tiefe-1], sonst wie 01 |
| `13F7:0F95` | `ani_op_call` |  | Opcode 03 |
| `13F7:0FD0` | `ani_op_call2` |  | Opcode 04 |
| `13F7:1025` | `ani_op_trig0` |  | Opcode 05 |
| `13F7:1039` | `ani_op_trig1` |  | Opcode 06 |
| `13F7:104D` | `ani_op_trig2` |  | Opcode 07 |
| `13F7:1076` | `ani_op_trig3` |  | Opcode 08 |
| `13F7:10A9` | `ani_op_trig4` |  | Opcode 09 |
| `13F7:10DF` | `ani_op_priority` |  | Opcode 0A |
| `13F7:1103` | `ani_op_loop` |  | Opcode 0B |
| `13F7:116C` | `ani_op_call3` |  | Opcode 0C |
| `13F7:11A7` | `ani_op_jump` |  | Opcode 0D |
| `13F7:11C8` | `ani_op_jump_random` |  | Opcode 0E |
| `13F7:1200` | `ani_op_call_random` |  | Opcode 0F |
| `13F7:1279` | `ani_op_duration` |  | Opcode 10 |
| `13F7:129D` | `ani_op_duration_range` |  | Opcode 11 |
| `13F7:12D3` | `ani_op_move_x` |  | Opcode 12 |
| `13F7:130D` | `ani_op_move_y` |  | Opcode 13 |
| `13F7:1347` | `ani_op_pos` |  | Opcode 14 |
| `13F7:1375` | `ani_op_pos2` |  | Opcode 15 |
| `13F7:13A3` | `ani_op_zone` |  | Opcode 16 |
| `13F7:1585` | `ani_op_event` |  | Opcode 17: Rückruf DS:1F3E |
| `13F7:15BE` | `ani_op_mirror` |  | Opcode 18 |
| `13F7:163B` | `ani_seq_end` |  | near |
| `13F7:164C` | `ani_op_end_b` |  | near; Opcode-Thunk -> ani_op_end |
| `13F7:165D` | `ani_op_end_c` |  | near; Opcode-Thunk -> ani_op_end |
| `13F7:166E` | `ani_set_frame_dur` |  | near |
| `13F7:1688` | `ani_set_frame_rnddur` |  | near |
| `13F7:16AE` | `ani_frame_duration` |  | near; Modus +08 (Tabelle 1792) |
| `13F7:179E` | `ani_start_frameseq` |  | near |
| `13F7:181E` | `rnd_between` |  | near; a + rnd_range(0, b-a), a>=b -> a |
| `13F7:1844` | `ani_push_return` |  | near; Aufrufstapel (max 0x20) |
| `13F7:187F` | `ani_move_sprite` |  | near |
| `13F7:18CE` | `anis_update_parts` |  | near; Teil-Sprites positionieren |

### Modul 1F48: ANI laden/verknüpfen (C)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1F48:000E` | `ani_bind_layer_sprite` |  | near |
| `1F48:009F` | `ani_find_for_sprite` | `int __cdecl16far ani_find_for_sprite(void *spr)` |  |
| `1F48:01A1` | `ani_sprite_reset` | `void __cdecl16far ani_sprite_reset(void *spr)` | Gegenstück zu ani_find_for_sprite (Modus 0Ah -> 0) |
| `1F48:0260` | `ani_room_bind` | `void __cdecl16far ani_room_bind(void *arg)` | ANIS-Objekte prüfen ("ANIS"), mit Sprites verknüpfen |
| `1F48:0611` | `ani_save_state` | `void __cdecl16far ani_save_state(void *buf)` | Zustand der Raumanimationen sichern (DS:2018 + 32*Raum, beim Verlassen); UNVERIFIED Einzelheiten |
| `1F48:06B9` | `sprite_sync_zone` | `void __cdecl16far sprite_sync_zone(void *spr)` | Kennung (+13) != 0 und Typ 0 oder >= 5: Klickzone mit gleicher Kennung (DS:2D04) aktiv/inaktiv wie Sichtbarkeit (+2 Bit 0) |
| `1F48:074B` | `layer_is_open` | `int __cdecl16far layer_is_open(int id)` | kein Sprite -> 1; Sprite-Typ 4: Bit 1 von +2 (offen); sonst UNVERIFIED (vermutlich 1) |
| `1F48:0784` | `layer_group_show` | `void * __cdecl16far layer_group_show(int id)` | Ebenen-Sprite id suchen; Typ 8 (Gruppe): Kinder sichtbar (+2 Bit 0); liefert Objekt |
| `1F48:082B` | `room_kind` | `int __cdecl16far room_kind(void)` | Art (+07) des aktuellen Raums |
| `1F48:08AA` | `layer_group_hide` | `void __cdecl16far layer_group_hide(int id)` | Gegenstück zu layer_group_show (Bit 0 löschen); UNVERIFIED Einzelheiten |
| `1F48:096E` | `layer_set_frame` | `void * __cdecl16far layer_set_frame(int id, int frame)` | Ebenen-Sprite sichtbar (+2 Bit 0), Bild setzen (-1 = verstecken, sprite_set_frame) |

### Modul 1EE6: Spielstand/Optionen (C). Doku: docs/formats/savegame.md

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1EE6:000E` | `cfg_checksum` |  | near; rnd_seed(+0A); acc=Seed; 5 Wörter: acc+=w; acc*=0x3E5 |
| `1EE6:0079` | `savegame_load_all` | `void __cdecl16far savegame_load_all(void)` | SAVEGAME.CFG + SAVEGAME.SAV (falls vorhanden und gültig) |
| `1EE6:023F` | `savegame_write` | `void __cdecl16far savegame_write(void)` | nur wenn DS:180E; Seed = BIOS-Ticks |
| `1EE6:0371` | `cfg_write` | `void __cdecl16far cfg_write(void)` | nur wenn DS:1F2E |
| `1EE6:0444` | `savegame_save` | `void __cdecl16far savegame_save(void)` | Zustand nach 3374:0014.. packen, schreiben |
| `1EE6:050F` | `savegame_goto_loaded` | `void __cdecl16far savegame_goto_loaded(void)` | DS:200C = 5Bh, DS:200A = 1 |
| `1EE6:0523` | `savegame_restore` | `void __cdecl16far savegame_restore(void)` | Raumhandler von Raum 91; Zustand aus 3374 zurück (letzter Block nur 0x3A Byte!) |
| `1EE6:05D3` | `mouse_speed_apply` | `void __cdecl16far mouse_speed_apply(void)` | DS:17CE -> DS:047A/047C |

### Modul 1060: Hauptprogramm (C)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1060:000A` | `xp01_main` | `void __cdecl16far xp01_main(void)` | Hauptschleife über Raumtabelle 3181; portiert (docs/modules/mainloop.md) |
| `1060:02CF` | `game_init_resources` |  | near; DIALOG/BFROOM/GLOBAL.ANI laden, Debugflags |
| `1060:04BF` | `main_special_state` | `void __cdecl16far main_special_state(void)` | Raum ohne Handler: nächsten Raum der Art 1–5 wählen; portiert, Differenztest (docs/modules/mainloop.md) |
| `1060:054A` | `main_room_repeat` |  | near; Ausgang in den Ausgängen von DS:200E suchen; portiert |
| `1060:05A3` | `main_room_back` |  | near; DS:200A = erster Ausgang von DS:200E; portiert |
| `1060:05BA` | `optname_decode` |  | near; Baustein decodieren (a=rückwärts, b=-1, c=Großbuchstabe) |
| `1060:067C` | `optname_check` |  | near; "#"+A+B in argv? -> Flag |
| `1060:06C7` | `debug_flags_from_cmdline` | `int __cdecl16far debug_flags_from_cmdline(void)` | docs/modules/debugflags.md |

### Modul 1000: Turbo-C-Startup (modifiziert "Palladix")

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1000:0000` | `c0_entry` |  | Startup: PSP/Umgebung, Heap, main() über DS:19BE?, exit |
| `1000:0118` | `c0_exit_dos` |  | INT 21h/4Ch |
| `1000:01C8` | `tc_lxmul` |  | 32-Bit-Multiplikation (LXMUL@) |
| `1000:01E2` | `tc_ldiv` |  | 32-Bit-Division mit Vorzeichen (LDIV@, räumt ab: retf 8); Divisor 0 -> INT 0 |
| `1000:0290` | `tc_lxlsh` |  | Turbo C LXLSH@: dx:ax <<= cl (cl>=16: shl dx, cl-16 mit 5-Bit-Maske) |
| `1000:02B1` | `tc_lxrsh` |  | LXRSH@ |
| `1000:02D1` | `tc_lxursh` |  | LXURSH@ |
| `1000:0336` | `huge_sub_assign` |  | Turbo C PSBA@: *p -= long (normalisiert) |
| `1000:02F2` | `huge_add_assign` |  | Turbo C PADA@: *p += long (normalisiert); negativ -> Subtraktion |
| `1000:055C` | `video_detect_bios` |  | INT 10h, "COMPAQ"-Prüfung (UNVERIFIED Zweck) |

### Modul 1E5C: PSMP2L.DAT ("PSMLST PSM 2.00") lesen (C, = XP00 147F). Kopf 0x34 Byte nach DS:1EF2:

Kennung[16], dann 3x (uint32 Offset, uint32 Anzahl, uint32 Größe) bei +10/+1C/+28 -> Tabellen DS:1EE6/1EEE/1EEA

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1E5C:0009` | `p2l_open` | `void __cdecl16far p2l_open(int music, int samples)` | öffnet RESOURCE\PSMP2L.DAT, lädt die 3 Tabellen |
| `1E5C:0119` | `p2l_close` | `void __cdecl16far p2l_close(void)` |  |
| `1E5C:0176` | `p2l_free` | `void __cdecl16far p2l_free(void *p)` |  |
| `1E5C:0191` | `p2l_get_b` | `void * __cdecl16far p2l_get_b(long idx, void *buf, long max)` | Tabelle B (PLX), Anzahl Kopf+20 (=0) |
| `1E5C:0210` | `p2l_get_a` | `void * __cdecl16far p2l_get_a(long idx, void *buf, long max)` | Tabelle A (SM8-Samples), Index < Kopf+14 (50) |
| `1E5C:028F` | `p2l_get_song` | `void * __cdecl16far p2l_get_song(long idx, void *buf, long max)` | Tabelle C: Stück + PLX + 8 Samples zusammensetzen |
| `1E5C:049A` | `p2l_get_c2` |  | ohne Samples: nur PLX-Teil des Stücks (Kopf temporär geladen) |
| `1E5C:056C` | `p2l_load_entry` |  | near; Eintrag lesen + ggf. RIB-entpacken (2E84) |
| `1E5C:05E2` | `p2l_read_at` |  | near; seek + read (Fehler "P2L: Kann ...") |

### Modul 2975: PSM-Treiberanbindung (Assembler). Stub-Tabellen (je 5 Byte, zur Laufzeit

durch "jmp far" in den Treiber aus PSMDRV.DAT ersetzt): SND ab 2975:0122, MUS ab 0212,
DTC ab 0302, DMA ab 03D2 (Kennungen im Stubkopf belegt). Nicht verknüpfte Stubs -> 2975:0110 (liefert 0).

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `2975:0060` | `psm_link_module` |  | near; Modulkopf prüfen (5 Wörter + "NS"), relozieren, Stubs patchen; portiert |
| `2975:00F6` | `psm_unlink_stubs` |  | near; Stubs wieder auf 2975:0110; portiert |
| `2975:0110` | `psm_stub_null` | `long __cdecl16far psm_stub_null(void)` | 0 |
| `2975:0006` | `psm_service` |  | Dienstkette: BX = 0 eintragen, 1 austragen, sonst an den Kopf-Handler; Ende 2975:005F (retf); portiert |
| `2975:0194` | `psm_snd_init` | `int __cdecl16far psm_snd_init(void *module, ...)` | UNVERIFIED Parameter; davor (017C) Importtabelle der Stubs |
| `2975:01E5` | `psm_snd_shutdown` | `void __cdecl16far psm_snd_shutdown(void)` |  |
| `2975:0283` | `psm_mus_init` | `int __cdecl16far psm_mus_init(void *module, int port)` | davor (0267) Importtabelle; CS:0210 = DS nach dem Einbinden (= 2975-Segment); portiert |
| `2975:02D4` | `psm_mus_shutdown` | `void __cdecl16far psm_mus_shutdown(void)` | portiert |
| `2975:0358` | `psm_dtc_init` | `int __cdecl16far psm_dtc_init(void *module, ...)` | Stubs DTC 2975:0302 |
| `2975:03A9` | `psm_dtc_shutdown` | `void __cdecl16far psm_dtc_shutdown(void)` |  |
| `2975:0469` | `psm_dma_init` | `int __cdecl16far psm_dma_init(void *module, ...)` | Stubs DMA 2975:03D2; portiert |
| `2975:04BA` | `psm_dma_init2` |  | UNVERIFIED |
| `2975:050B` | `psm_dma_shutdown` | `void __cdecl16far psm_dma_shutdown(void)` | portiert |

### Modul 12AF: NOD-Relokation, Tiefenskalierung, Palettentabellen (Assembler)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `12AF:0000` | `nod_reloc` | `int __cdecl16far nod_reloc(void *nod)` | +0 Anzahl, ab +4 Einträge à 0x2E (Offsets +4/+8 -> far); +2 = Markierung "schon reloziert" |
| `12AF:0035` | `walk_advance` | `int __cdecl16far walk_advance(void *actor, int dt)` | Fortschritt += dt*Schritt (Graph +18/+1A); Ende der Kante -> 1; sonst Position +28/+2A/+2C interpoliert, -1; dt == 0 -> 0 |
| `12AF:01A0` | `pal_ramp_build` | `void __cdecl16far pal_ramp_build(int ramp, int start, int n)` | Tabelle CS:00A0 + 64*ramp (0..3) |
| `12AF:01EF` | `pal_ramp_apply` | `void __cdecl16far pal_ramp_apply(void *src, void *dst, int count)` | RGB über Rampe 0 umsetzen (obere Palettenhälfte) |
| `12AF:0217` | `pal_ramp_apply3` | `void __cdecl16far pal_ramp_apply3(void *src, void *dst, int r, int g, int b, int count)` | je Kanal eigene Rampe |

### Modul 15DC: Spielfigur laufen/Wegesystem über NOD (C). Zustand DS:1D36..1D40. Details UNVERIFIED

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `15DC:05C8` | `walk_start` | `int __cdecl16far walk_start(void *actor, int id, int dir)` | zum Knoten mit Kennung laufen, dann dir+3; 0 nichts, -1 erste Kante gesperrt, 1 schon unterwegs dorthin, 2 gestartet/umgedreht |
| `15DC:0838` | `walk_update` | `void __cdecl16far walk_update(int dt)` | aus world_update |
| `15DC:0AE9` | `actor_sync_step` |  | (void *spr): aus sprite_anim_step; Position aus dem Graphen (+28..+2C) übernehmen, bei Laufbild 1/4 Schrittgeräusch 0/1 |
| `15DC:0B56` | `walk_stop` | `void __cdecl16far walk_stop(void *actor, int dir)` | Schrittgeräusch 2, Animation von Figur und Spieler zurück, dir+3 |
| `15DC:0B92` | `walk_to` | `int __cdecl16far walk_to(void *actor, int id, int dir)` | Figur auf Knoten setzen (Standbild, Ebene des Knotens); dir < 0: Richtung aus MBX-Zone mit Kennung id; 0 = kein Knoten (Figur bleibt ausgehängt) |
| `15DC:0D6A` | `actor_relink` | `void __cdecl16far actor_relink(void *actor)` | Animation zurück, aus Ebenenliste lösen und neu einhängen |
| `15DC:0D95` | `actor_detach` | `void __cdecl16far actor_detach(void *actor)` | Animation zurück, aus Ebenenliste lösen (Figur verschwindet) |
| `15DC:0DB4` | `actor_place_on_graph` | `int __cdecl16far actor_place_on_graph(void *actor, int graph, int id, int dir)` | Graph Nr. graph der NOD binden (Graph +0C = Figur), walk_to(id, dir) |
| `15DC:0EFD` | `nod_block` | `void __cdecl16far nod_block(void *actor, int knoten)` | Knoten-Kennung im Graphen der Figur sperren (15DC:0EAF mit 0x3FF) |
| `15DC:0F57` | `nod_unblock` | `void __cdecl16far nod_unblock(void *actor, int knoten)` | Gegenstück (15DC:0EAF mit 0) |
| `15DC:0E45` | `actor_remove_from_graph` | `void __cdecl16far actor_remove_from_graph(void *actor)` | wie detach, vorher Graph der Figur (Feld +24) als aktuell setzen und neu zeichnen |
| `15DC:0EAF` | `nod_set_edge_flags` |  | near (int knoten, int wert): Kantenfeld +8 aller Kanten des Knotens setzen (0x3FF = gesperrt, 0 = frei) |
| `15DC:0FB0` | `actor_halt` | `void __cdecl16far actor_halt(void *actor)` | walk_to(aktueller Knoten +28, Richtung +2C/(+15+1)): an Ort und Stelle anhalten |
| `15DC:105F` | `player_ani_reset` | `void __cdecl16far player_ani_reset(void)` | ani_sprite_reset(Spielfigur DS:176E) |
| `15DC:0FF2` | `walk_to_node` | `int __cdecl16far walk_to_node(int mode)` | Name irreführend: spielt Sequenz 0/1 der Spielfigur je nach mode und Blickrichtung (+2C), Geräusch 2 |

### Modul 173C: Bedienleiste laden (C)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `173C:0007` | `panels_load` | `void __cdecl16far panels_load(void)` | RESOURCE\PANELS.DAT, Palette |
| `173C:012D` | `panels_palette` | `void __cdecl16far panels_palette(int variant)` | DS:1D42/1D46, aktiv DS:0576 |

### Modul 1B73: Spielfigur laden (C)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1B73:0003` | `player_load` | `void __cdecl16far player_load(int slot, int force)` | RESOURCE\PLAYER.DAT nach DS:2D24[slot]; belegt: nur bei force >= 0 neu |
| `1B73:007F` | `player_free` | `void __cdecl16far player_free(int slot)` |  |

### Modul 1C59: Raummusik

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1C59:002E` | `room_music_get` | `void * __cdecl16far room_music_get(int room)` | über p2l |
| `1EC8:0005` | `sample_file_load` |  | SMP\BFnn.SMP (Entwickler) bzw. P2L |
| `1EC8:00AD` | `sample_get` | `void * __cdecl16far sample_get(int slot)` | Nummer 3336:00A0+slot, P2L A (+2) bzw. SMP-Datei |
| `1EC8:00FA` | `room_samples_load` | `void __cdecl16far room_samples_load(int room)` |  |
| `1EC8:0187` | `room_samples_free` | `void __cdecl16far room_samples_free(void)` |  |
| `1EC8:01CC` | `global_samples_load` | `void __cdecl16far global_samples_load(void)` |  |

### Modul 206F: Ressourcenpfade (C)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `206F:0004` | `res_load_named` |  | near |
| `206F:006C` | `res_load_tmp` | `void * __cdecl16far res_load_tmp(char *name)` | RESOURCE.TMP\ + name |
| `206F:0092` | `res_load` | `void * __cdecl16far res_load(char *name)` |  |

### Modul 1751: Bedienleiste und Inventar (C). Inventar DS:1662 (Anzahl/Liste, UNVERIFIED Layout), Leistenzustand DS:0578..0588

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1751:000D` | `panel_init` | `void __cdecl16far panel_init(void)` |  |
| `1751:0067` | `panel_draw` | `void __cdecl16far panel_draw(void)` | aus game_frame; Layoutdaten Far-Segment 330B |
| `1751:04A2` | `panel_draw_dimmed` | `void __cdecl16far panel_draw_dimmed(void)` | Leiste (Bild bei y 0x8C) + 8 Gegenstände ab DS:1663, Streifen y 0x80..0x8B schwarz, Bereich y 0x80..0xC7 mit Bit 7 (abgedunkelte Palettenhälfte) |
| `1751:057D` | `panel_mode_set` | `void __cdecl16far panel_mode_set(int mask)` | dimmen, Palettenvariante 0 |
| `1751:05D6` | `panel_reset` | `void __cdecl16far panel_reset(int mask)` | dimmen + aussetzen, Palettenvariante 1 |
| `1751:0635` | `panel_hide` | `void __cdecl16far panel_hide(int mask)` |  |
| `1751:0655` | `panel_show` | `void __cdecl16far panel_show(int mask)` | nach 3 Bildern ungedimmt/sichtbar |
| `1751:0673` | `panel_hit` | `int __cdecl16far panel_hit(void)` | Ereignis DS:19A6/19AA auf Leiste abbilden; Tasten setzen Zeiger auf Leistenzonen (docs/modules/panel.md) |
| `1751:089B` | `inv_hit` | `int __cdecl16far inv_hit(void)` | Gegenstand unter Zone DS:19B8 (Code 11Eh..125h), Verb ~(Code-100h) für 101h..113h, sonst 0; -1 wenn gedimmt/versteckt |
| `1751:090E` | `inv_add` | `void __cdecl16far inv_add(int item)` |  |
| `1751:099D` | `inv_remove` | `void __cdecl16far inv_remove(int item)` |  |
| `1751:0A43` | `inv_replace` | `void __cdecl16far inv_replace(int old, int neu)` |  |
| `1751:0A58` | `inv_scroll` | `int __cdecl16far inv_scroll(int item)` | Fächer so verschieben, dass item sichtbar ist |
| `1751:0ACD` | `inv_has` | `int __cdecl16far inv_has(int item)` |  |
| `1751:0B06` | `panel_text` | `char * __cdecl16far panel_text(char *s, int align)` | Statuszeile 330B:0132; align 0 links, 2 rechts, sonst Mitte |

### Modul 1C5E: Optionsmenü (C)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1C5E:0009` | `options_draw_frame` | `void __cdecl16far options_draw_frame(void)` | portiert, Differenztest (docs/modules/options.md) |
| `1C5E:00BD` | `options_confirm` | `int __cdecl16far options_confirm(char far * far *texts)` | Ja/Nein-Abfrage, 1 = Ja; portiert (Stapelreste danach nicht nachgebildet) |
| `1C5E:0436` | `options_menu` | `int __cdecl16far options_menu(void)` | Musik, Maus, Text, Spielerbewegung, Speichern, Laden, Beenden; Rückgabe 1; portiert, Differenztest |
| `1C5E:08C7` | `options_music_toggle` |  | Sprungziel in options_menu (Punkt 1) |
| `1C5E:094E` | `options_save` |  | Sprungziel in options_menu (Punkt 5) -> savegame_save |
| `1C5E:0975` | `options_load` |  | Sprungziel in options_menu (Punkt 6) -> savegame_goto_loaded |
| `1C5E:099A` | `options_quit` |  | Sprungziel in options_menu (Punkt 7) |
| `1C5E:09E0` | `options_key` |  | Sprungziel in options_menu (Taste 100h/105h) |

### Modul 1FE3: allgemeine Spielreaktionen/Verbhandler (C); Handler-Tabelle UNVERIFIED

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|

### Modul 180C (Teil): Dialog/Texte

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `180C:1109` | `dialog_update` | `void __cdecl16far dialog_update(int dt)` | aus world_update |
| `180C:1482` | `dlg_slot_draw` |  | near; Blase von Slot neu zeichnen, wenn markiert (+2E Bit 0) oder Bereich verschmutzt (dirty_test); nicht bei +32 Bit 15 |
| `180C:154C` | `dlg_menu_draw` |  | near; +2E Bit 1: Leiste abgedunkelt (panel_draw_dimmed) + Menü ganz (menu_draw DS:058A); Bit 2: nur Menü (Markierung) neu |
| `180C:15F2` | `dialog_draw` | `void __cdecl16far dialog_draw(void)` | aus game_frame |
| `180C:0006` | `dlg_slot_invalidate` |  | near; Bildbereich des Slots neu zeichnen lassen |
| `180C:003A` | `dlg_dirty_panel` |  | near; dirty_mark(0, 0x80, 0x140, 0x48) – Bereich der Leiste/Auswahl |
| `180C:004D` | `dlg_dirty_choices` |  | near; höchste belegte Option (332F:003C[0..5]) -> dirty_mark(Menürechteck DS:058E.., Höhe DS:0594*(n+1)) |
| `180C:008C` | `dlg_tree_speakers` |  | near; Sprecher-Bitmaske eines Baums, andere Slots beenden |
| `180C:01B6` | `dlg_text_ctrl` |  | near; Steuercodes 01/02/03 bis \0 oder \r auswerten |
| `180C:02A4` | `dlg_bubble_pos` |  | near; Position nach Sprechertabelle DS:1DD0 |
| `180C:048F` | `dlg_bubble_follow` |  | near; Zustand >= 3 und Sprecher-Positionsart (DS:1DD0+6*n, &0F) 1 oder 2: Blase neu positionieren (bewegte Sprecher) |
| `180C:0549` | `dlg_slot_clear` |  | near |
| `180C:0579` | `dlg_start_tree` |  | near; Baum aus Raum-/globaler/DIALOG-Tabelle |
| `180C:05F8` | `dlg_set_mode` |  | near |
| `180C:0616` | `dlg_mode_default` |  | near; dlg_set_mode(DS:1EC0 ? 1 : 2) |
| `180C:0628` | `dlg_slot_stop` |  | near |
| `180C:0666` | `dlg_count_chars` |  | near |
| `180C:069D` | `dlg_next_bubble` |  | near; Sprechblase + Anzeigedauer |
| `180C:086D` | `dlg_prepare_text` |  | near |
| `180C:0932` | `dlg_step` |  | near; Knoten abarbeiten, Auswahlmenü aufbauen |
| `180C:0E47` | `dlg_choose` |  | near; gewählte Option (DS:1EC8) übernehmen |
| `180C:0EAB` | `dlg_init` | `void __cdecl16far dlg_init(int flag)` | DS:1EC0 = flag; Slots 0..1 leeren (nur 2 Slots: Schleifen ab si=2 mit Vordekrement), y-Positionen DS:2BE6 + i*(DS:176C/2); Cursorform DS:1EBA; aus |
| `180C:0F22` | `dlg_input` | `int __cdecl16far dlg_input(void)` | Eingabe während Dialog: 0 kein Dialog, -1, 1 verbraucht, 2 Auswahlmenü; Klick kürzt Restzeit von Slot 0 auf 0x28 (außer Flags 0x8003), Taste 0x403 mit DS:1F38 Bit 1 beendet Slot 0; Menü: Zone 0x200 / Tasten (Tabelle 10C9) wählen Option, Umlauf |

### Modul 1E40: Aktionstabellen (Assembler). Doku: docs/modules/actions.md

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1E40:000C` | `actions_set_global` | `void __cdecl16far actions_set_global(void *table)` |  |
| `1E40:0031` | `actions_set_room` | `void __cdecl16far actions_set_room(void *table)` |  |
| `1E40:005A` | `actions_link` |  | near; Einträge verketten, Standard-Index liefern |
| `1E40:009C` | `actions_dispatch` | `int __cdecl16far actions_dispatch(int events)` |  |
| `1E40:0141` | `actions_match` |  | near; Liste ab SI für Objekt BX durchsuchen |

### Modul 180C (Fortsetzung): Dialog-API

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `180C:164C` | `dlg_say` | `int __cdecl16far dlg_say(int tree)` | tree>=0 Raum-DLG; ~tree<0x4000 DIALOG 1F46; sonst 1F42 |
| `180C:169E` | `dlg_say_queued` | `int __cdecl16far dlg_say_queued(int tree)` | Ring DS:1D70/1D90 (16) |
| `180C:172D` | `dlg_show_text` | `int __cdecl16far dlg_show_text(char *s, int mode, ...)` | Slot 0, Dauer 0x7FFF |
| `180C:17D9` | `dlg_player_text` | `int __cdecl16far dlg_player_text(char *s)` | Figur spricht Text direkt (Zonentexte) |
| `180C:185C` | `dlg_say_slot1` | `int __cdecl16far dlg_say_slot1(int tree, int x)` |  |
| `180C:18B5` | `dlg_say_slot1_random` | `int __cdecl16far dlg_say_slot1_random(int lo, int hi, int x)` | rnd_range! |
| `180C:191F` | `dlg_slot_end` | `int __cdecl16far dlg_slot_end(int slot)` |  |
| `180C:193F` | `dlg_slot_pause` | `void __cdecl16far dlg_slot_pause(int slot)` |  |
| `180C:1950` | `dlg_slot_resume` | `void __cdecl16far dlg_slot_resume(int slot)` |  |
| `180C:1972` | `speaker_set_object` | `void __cdecl16far speaker_set_object(int n, int kind, void *obj)` |  |
| `180C:19B4` | `speaker_set_object2` | `void __cdecl16far speaker_set_object2(int n, int kind, void *obj)` |  |
| `180C:19F8` | `speaker_set` | `void __cdecl16far speaker_set(int n, int flags, int x, int y)` |  |
| `180C:1A24` | `speaker_set_kind` | `void __cdecl16far speaker_set_kind(int n, int kind)` |  |
| `180C:1A39` | `dlg_active_speakers` | `int __cdecl16far dlg_active_speakers(void)` | Sprechermaske von Slot 1, wenn Zustand >= 4 (nur Slot 1 geprüft) |
| `180C:1A5B` | `dlg_set_event_callback` | `void __cdecl16far dlg_set_event_callback(void *fn)` | DS:1EAC |
| `180C:1A6D` | `dlg_enable` | `void __cdecl16far dlg_enable(int on)` | DS:1EBE; bei on sofort dialog_update(0) |
| `180C:1A86` | `dlg_set_1ec2` | `void __cdecl16far dlg_set_1ec2(int v)` | DS:1EC2 = v; war Bit 0 in DS:1E32 gesetzt, löschen und Slot 0 (DS:1E18) beenden; UNVERIFIED Zweck |
| `19B6:0212` | `room_setup` | `void __cdecl16far room_setup(int room, int arg)` | Felder der Raumtabelle übernehmen (Aktionen, Sprecher, Rückrufe) |
| `19B6:0465` | `action_escape` | `int __cdecl16far action_escape(int arg)` | Abbruch-Rückruf DS:2D66 (Esc während Aktion): arg != 0 -> 0; Slot 0 beenden; DS:2D46 Bit 3: außer in Raum 0x24 globaler Baum ~0x4B, Wartebits -> 0x10; sonst options_menu; verb_state_reset, Leiste zeigen; 1 |
| `19B6:13D6` | `seq_pending_reset` | `void __cdecl16far seq_pending_reset(void)` | DS:1F3A != 0: Ebenen-Sprite DS:1F3A Sequenz 0, DS:1F3A = 0 |
| `19B6:13FA` | `status_line_build` |  | near; Statuszeile: Verbformat DS:116A[Verb] mit Objektnamen (fehlend: DS:05D1), Farben nach Modus 2D3A (9/0x0D), bei 2D44 = 5 Objekte vertauscht; ohne Verb und mit DS:1F38 Bit 5: Raumnummer und -name (Debug, Format DS:0606); sonst DS:05D9; -> panel_text |
| `19B6:17D4` | `panel_lock` | `void __cdecl16far panel_lock(void)` | DS:2D46 \|= 2, panel_mode_set(4) |
| `19B6:17E2` | `panel_unlock` | `void __cdecl16far panel_unlock(void)` | DS:2D46 &= ~2, panel_show(4) |
| `19B6:17F0` | `status_text_set` | `void __cdecl16far status_text_set(char far *s, int mode)` | s: panel_text, 2D46 \|= 4; NULL: Bit 2 löschen, Statuszeile neu (2D6E = 1) |
| `19B6:1820` | `action_mark_skippable` | `void __cdecl16far action_mark_skippable(void)` | DS:2D46 \|= 8 (Esc spricht dann statt Optionsmenü) |
| `19B6:1826` | `cursor_disable` | `void __cdecl16far cursor_disable(void)` | DS:1ED6 = 0, Cursor aus; portiert (m19b6.cpp) |
| `19B6:1837` | `cursor_enable` | `void __cdecl16far cursor_enable(void)` | DS:1ED6 = 1, Tastaturpuffer leeren, Cursor zeigen |
| `19B6:186C` | `room_dialog_event` | `int __cdecl16far room_dialog_event(int code, int a, int b)` | Rückruf DS:1EAC, ruft DS:1ECE |
| `19B6:1A75` | `room_ani_event` | `int __cdecl16far room_ani_event(int value)` | ANI-Opcode 17, ruft DS:1ED2 |
| `19B6:1BD2` | `room_handler_null` | `void __cdecl16far room_handler_null(void)` |  |
| `19B6:04CA` | `debug_room_select` |  | near; F2 mit #JumpCheat |
| `19B6:0A2F` | `object_hover` |  | near; Objekt unter Cursor/Inventar -> DS:2D3C.., Aktionen auswerten |
| `19B6:0C7A` | `object_select` |  | near |
| `19B6:0E8E` | `cursor_next_zone` |  | near; Tab |
| `19B6:0FB3` | `input_process` | `int __cdecl16far input_process(void)` | Verb-/Objektauswahl, Tastenkürzel |
| `19B6:064B` | `verb_cancel_running` |  | near; Abbruch-Rückruf DS:2D66 bei Modus >= 4, dann Reset |
| `19B6:068A` | `walk_to_object` |  | near; Zonenwort +10 auswerten, walk_start |
| `19B6:0768` | `verb_check_second` |  | near; Ereignis 8 / 0x2030 |
| `19B6:07EF` | `verb_start_walk` |  | near; Modus 4/5/6 |
| `19B6:085E` | `verb_apply_result` |  | near; Rückgabe 8..12 -> DS:2D46-Bits |
| `19B6:08A7` | `verb_on_arrival` |  | near; Ausführen (Ereignis 4/0x20/0x80) |
| `19B6:098D` | `verb_poll` |  | near; Modus-abhängige Prüfung je Bild |
| `19B6:0DB0` | `room_exit_index` |  | near; Ausgangskennung -> Index+1 in Raumtabelle |
| `19B6:0DE4` | `zone_find_by_id` |  | near; MBX-Zone mit Kennung (\|0x8000) |
| `19B6:0E40` | `zone_next_nonexit` |  | near; für Tab |
| `15DC:000E` | `nod_find_node` |  | near; Knoten mit Kennung suchen (rückwärts) |
| `15DC:0039` | `sprite_layer_unlink` |  | near; Figur aus Ebenenliste RDO+18 lösen |
| `15DC:0164` | `sprite_layer_link` |  | near |
| `15DC:01C3` | `actor_set_dir_frames` |  | near; Bildbereich je Richtung, Spiegelung (Flag 40h) |
| `15DC:025E` | `actor_set_mirror` |  | near |
| `15DC:02C6` | `actor_face` |  | near; Richtung 3..6 setzen |
| `15DC:0300` | `nod_relax` |  | near, rekursiv; Kürzeste-Wege-Baum zum Ziel |
| `15DC:03D1` | `walk_next_edge` |  | near; nächste Kante, Schrittweite, Richtung 3..6 |

### Modul 2746: Labyrinth (C). Doku: docs/modules/rooms.md

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `2746:0016` | `maze_hint` |  | Dialog DS:18AC[Richtung] |
| `2746:006E` | `maze_enter_prison` |  | DS:2BCF/2BCE setzen |
| `2746:00A4` | `maze_relax_exit` |  | near |
| `2746:00F6` | `maze_flood` |  | near, rekursiv |
| `2746:0188` | `maze_compute_dirs` |  | near |
| `2746:01FE` | `maze_init` |  | near |
| `2746:0226` | `maze_room_handler` | `void __cdecl16far maze_room_handler(void)` |  |
| `1FE3:02E6` | `glob_use_exit` | `int __cdecl16far glob_use_exit(void)` | benutzen auf Ausgang: offen (layer_is_open) -> Verb 12, sonst Verb 6 (öffnen); Rückgabe 5 |
| `1FE3:0112` | `glob_act_v1_o28` |  | globale Aktionstabelle 3336:0130: Verb 1, Maske 0004, Objekt 28/0 |
| `1FE3:013E` | `glob_act_v5_o25` |  | globale Aktionstabelle 3336:0130: Verb 5, Maske 0020, Objekt 25/0 |
| `1FE3:014E` | `glob_act_v5_o25_o23` |  | globale Aktionstabelle 3336:0130: Verb 5, Maske 0020, Objekt 25/23 |
| `1FE3:0172` | `glob_act_v4_o16` |  | globale Aktionstabelle 3336:0130: Verb 4, Maske 0002, Objekt 16/0 |
| `1FE3:0180` | `glob_act_v10_o16` |  | globale Aktionstabelle 3336:0130: Verb 10, Maske 0004, Objekt 16/0 |
| `1FE3:0190` | `glob_act_v10_o34` |  | globale Aktionstabelle 3336:0130: Verb 10, Maske 0004, Objekt 34/0 |
| `1FE3:01AC` | `glob_act_v10_o9` |  | globale Aktionstabelle 3336:0130: Verb 10, Maske 0004, Objekt 9/0 |
| `1FE3:01BC` | `glob_act_v5_o6_o9` |  | globale Aktionstabelle 3336:0130: Verb 5, Maske 0020, Objekt 6/9 |
| `1FE3:01D7` | `glob_act_v5_o6_o10` |  | globale Aktionstabelle 3336:0130: Verb 5, Maske 0020, Objekt 6/10 |
| `1FE3:01F3` | `glob_act_v5_o11_o10` |  | globale Aktionstabelle 3336:0130: Verb 5, Maske 0020, Objekt 11/10 |
| `1FE3:020F` | `glob_act_v5_o12_o6` |  | globale Aktionstabelle 3336:0130: Verb 5, Maske 0020, Objekt 12/6 |
| `1FE3:0233` | `glob_act_v5_o11_o7` |  | globale Aktionstabelle 3336:0130: Verb 5, Maske 0020, Objekt 11/7 |
| `1FE3:0257` | `glob_act_v6_g2` |  | globale Aktionstabelle 3336:0130: Verb 6, Maske 0004, Objekt -2/0 |
| `1FE3:02B1` | `glob_act_v6_g3` |  | globale Aktionstabelle 3336:0130: Verb 6, Maske 0004, Objekt -3/0 |
| `1FE3:030A` | `glob_act_v0_g2` |  | globale Aktionstabelle 3336:0130: Verb 0, Maske 0001, Objekt -2/0 |
| `1FE3:0318` | `glob_act_v4_g2` |  | globale Aktionstabelle 3336:0130: Verb 4, Maske 0002, Objekt -2/0 |
| `1FE3:0326` | `glob_act_v0_g8` |  | globale Aktionstabelle 3336:0130: Verb 0, Maske 0001, Objekt -8/0 |
| `1FE3:0334` | `glob_act_v2_g6` |  | globale Aktionstabelle 3336:0130: Verb 2, Maske 0004, Objekt -6/0 |
| `1FE3:037D` | `glob_act_v6_g6` |  | globale Aktionstabelle 3336:0130: Verb 6, Maske 0004, Objekt -6/0 |
| `1FE3:03BB` | `glob_act_v4_g6` |  | globale Aktionstabelle 3336:0130: Verb 4, Maske 0004, Objekt -6/0 |
| `1FE3:0404` | `glob_act_v1_std` |  | globale Aktionstabelle 3336:0130: Verb 1, Maske 0004, Objekt -1/0 |
| `1FE3:04AE` | `glob_act_v3_std` |  | globale Aktionstabelle 3336:0130: Verb 3, Maske 0004, Objekt -1/0 |
| `1FE3:0518` | `glob_act_v2_std` |  | globale Aktionstabelle 3336:0130: Verb 2, Maske 0004, Objekt -1/0 |
| `1FE3:05F6` | `glob_act_v7_std` |  | globale Aktionstabelle 3336:0130: Verb 7, Maske 0004, Objekt -1/0 |
| `1FE3:063F` | `glob_act_v7_g2` |  | globale Aktionstabelle 3336:0130: Verb 7, Maske 0004, Objekt -2/0 |
| `1FE3:068F` | `glob_act_v4_std` |  | globale Aktionstabelle 3336:0130: Verb 4, Maske 0004, Objekt -1/0 |
| `1FE3:06FD` | `glob_act_v5_o6` |  | globale Aktionstabelle 3336:0130: Verb 5, Maske 0020, Objekt 6/0 |
| `1FE3:0718` | `glob_act_v9_std` |  | globale Aktionstabelle 3336:0130: Verb 9, Maske 0020, Objekt -1/-1 |
| `1FE3:0733` | `glob_act_v6_std` |  | globale Aktionstabelle 3336:0130: Verb 6, Maske 0004, Objekt -1/0 |
| `1FE3:07D2` | `glob_act_v12_std` |  | globale Aktionstabelle 3336:0130: Verb 12, Maske 0004, Objekt -1/0 |
| `1FE3:083A` | `glob_act_v0_std` |  | globale Aktionstabelle 3336:0130: Verb 0, Maske 0001, Objekt -1/0 |
| `1FE3:0848` | `exit_walk_cancel` | `int __cdecl16far exit_walk_cancel(int arg)` | Abbruch-Rückruf von exit_walk_start: arg == 0 -> Verb 12 (durchgehen), Modus 4, zu Objekt 2D3C laufen; liefert 0 |
| `1FE3:088A` | `exit_walk_start` | `void __cdecl16far exit_walk_start(int obj)` | automatisch durch Ausgang obj gehen: Rückruf 0848, Wartebits 0x12, Objekt 1 = obj, Modus 7 |
| `207A:0020` | `room01_main` |  | Raum 1 (Raumtabelle) |
| `207A:01AA` | `room01_dialog_event` |  | Raum 1 (Raumtabelle) |
| `209A:0001` | `room02_main` |  | Raum 2 (Raumtabelle) |
| `209A:0097` | `room02_ani_event` |  | Raum 2 (Raumtabelle) |
| `20A7:000A` | `room03_main` |  | Raum 3 (Raumtabelle) |
| `20A7:0106` | `room03_ani_event` |  | Raum 3 (Raumtabelle) |
| `20BC:000E` | `room04_act_v3_o166` |  | Raum 4: Verb 3, Maske 0004, Objekt 166/0 |
| `20BC:009B` | `room04_act_v9_o0_o166` |  | Raum 4: Verb 9, Maske 0020, Objekt 0/166 |
| `20BC:00AB` | `room04_act_v1_o129` |  | Raum 4: Verb 1, Maske 0004, Objekt 129/0 |
| `20BC:00C9` | `room04_act_v3_o129` |  | Raum 4: Verb 3, Maske 0004, Objekt 129/0 |
| `20BC:0120` | `room04_act_v9_o21_o129` |  | Raum 4: Verb 9, Maske 0020, Objekt 21/129 |
| `20BC:0144` | `room04_act_v9_o0_o129` |  | Raum 4: Verb 9, Maske 0020, Objekt 0/129 |
| `20BC:0162` | `room04_act_v4_o21` |  | Raum 4: Verb 4, Maske 0004, Objekt 21/0 |
| `20BC:0173` | `room04_act_v4_std` |  | Raum 4: Verb 4, Maske 0004, Objekt -1/0 |
| `20BC:0196` | `room04_main` |  | Raum 4 (Raumtabelle) |
| `20BC:02F7` | `room04_ani_event` |  | Raum 4 (Raumtabelle) |
| `20BC:030C` | `room04_dialog_event` |  | Raum 4 (Raumtabelle) |
| `2117:0001` | `room05_act_v5_o14_o134` |  | Raum 5: Verb 5, Maske 0020, Objekt 14/134 |
| `2117:0029` | `room05_act_v5_o134` |  | Raum 5: Verb 5, Maske 0020, Objekt 134/0 |
| `2117:007B` | `room05_act_v3_o133` |  | Raum 5: Verb 3, Maske 0004, Objekt 133/0 |
| `2117:009D` | `room05_act_v10_o16` |  | Raum 5: Verb 10, Maske 0004, Objekt 16/0 |
| `2117:00B3` | `room05_act_v4_o131_m2` |  | Raum 5: Verb 4, Maske 0002, Objekt 131/0 |
| `2117:00CD` | `room05_act_v8_o131` |  | Raum 5: Verb 8, Maske 0004, Objekt 131/0 |
| `2117:00FD` | `room05_act_v4_o131` |  | Raum 5: Verb 4, Maske 0004, Objekt 131/0 |
| `2117:0131` | `room05_act_v5_o1_o131` |  | Raum 5: Verb 5, Maske 0020, Objekt 1/131 |
| `2117:017B` | `room05_act_v1_o130` |  | Raum 5: Verb 1, Maske 0004, Objekt 130/0 |
| `2117:01A5` | `room05_act_v6_o132` |  | Raum 5: Verb 6, Maske 0004, Objekt 132/0 |
| `2117:01C7` | `room05_act_v7_o132` |  | Raum 5: Verb 7, Maske 0004, Objekt 132/0 |
| `2117:01E9` | `room05_act_v1_o132` |  | Raum 5: Verb 1, Maske 0004, Objekt 132/0 |
| `2117:0212` | `room05_act_v1_o131` |  | Raum 5: Verb 1, Maske 0004, Objekt 131/0 |
| `2117:024B` | `room05_act_v0_o132` |  | Raum 5: Verb 0, Maske 0080, Objekt 132/0 |
| `2117:025B` | `room05_act_v0_o131` |  | Raum 5: Verb 0, Maske 0080, Objekt 131/0 |
| `2117:026B` | `room05_act_v0_o134` |  | Raum 5: Verb 0, Maske 0080, Objekt 134/0 |
| `2117:027B` | `room05_act_v0_o0` |  | Raum 5: Verb 0, Maske 0080, Objekt 0/0 |
| `2117:028B` | `room05_act_v5_o1` |  | Raum 5: Verb 5, Maske 0020, Objekt 1/0 |
| `2117:02A6` | `room05_main` |  | Raum 5 (Raumtabelle) |
| `2117:048F` | `room05_ani_event` |  | Raum 5 (Raumtabelle) |
| `2117:050A` | `room05_dialog_event` |  | Raum 5 (Raumtabelle) |
| `2187:0005` | `room06_main` |  | Raum 6 (Raumtabelle) |
| `2187:017A` | `room06_ani_event` |  | Raum 6 (Raumtabelle) |
| `21B0:000F` | `room07_act_v5_o20_o135` |  | Raum 7: Verb 5, Maske 0020, Objekt 20/135 |
| `21B0:0043` | `room07_act_v5_o44_o135` |  | Raum 7: Verb 5, Maske 0020, Objekt 44/135 |
| `21B0:007D` | `room07_act_v5_o44_o240` |  | Raum 7: Verb 5, Maske 0020, Objekt 44/240 |
| `21B0:00FA` | `room07_act_v5_o41_o135` |  | Raum 7: Verb 5, Maske 0020, Objekt 41/135 |
| `21B0:012A` | `room07_act_v5_o42_o135` |  | Raum 7: Verb 5, Maske 0020, Objekt 42/135 |
| `21B0:0152` | `room07_act_v5_o42_o240` |  | Raum 7: Verb 5, Maske 0020, Objekt 42/240 |
| `21B0:0172` | `room07_act_v5_o46_o26` |  | Raum 7: Verb 5, Maske 0020, Objekt 46/26 |
| `21B0:0192` | `room07_act_v5_o46_o27` |  | Raum 7: Verb 5, Maske 0020, Objekt 46/27 |
| `21B0:01A2` | `room07_act_v5_o240` |  | Raum 7: Verb 5, Maske 0020, Objekt 240/0 |
| `21B0:01BD` | `room07_act_v5_o42` |  | Raum 7: Verb 5, Maske 0020, Objekt 42/0 |
| `21B0:01CD` | `room07_act_v5_o41` |  | Raum 7: Verb 5, Maske 0020, Objekt 41/0 |
| `21B0:01DD` | `room07_act_v5_o44` |  | Raum 7: Verb 5, Maske 0020, Objekt 44/0 |
| `21B0:01ED` | `room07_act_v5_o20` |  | Raum 7: Verb 5, Maske 0020, Objekt 20/0 |
| `21B0:0208` | `room07_act_v5_o26` |  | Raum 7: Verb 5, Maske 0020, Objekt 26/0 |
| `21B0:0223` | `room07_main` |  | Raum 7 (Raumtabelle) |
| `21B0:0662` | `room07_ani_event` |  | Raum 7 (Raumtabelle) |
| `21B0:06B4` | `room07_dialog_event` |  | Raum 7 (Raumtabelle) |
| `2258:0005` | `room08_main` |  | Raum 8 (Raumtabelle) |
| `2258:0252` | `room08_ani_event` |  | Raum 8 (Raumtabelle) |
| `2258:035E` | `room08_dialog_event` |  | Raum 8 (Raumtabelle) |
| `22C1:0007` | `room09_act_v3_o136` |  | Raum 9: Verb 3, Maske 0004, Objekt 136/0 |
| `22C1:003F` | `room09_act_v3_o137` |  | Raum 9: Verb 3, Maske 0004, Objekt 137/0 |
| `22C1:0077` | `room09_act_v3_o138` |  | Raum 9: Verb 3, Maske 0004, Objekt 138/0 |
| `22C1:00AF` | `room09_act_v3_o139` |  | Raum 9: Verb 3, Maske 0004, Objekt 139/0 |
| `22C1:00E7` | `room09_act_v3_o140` |  | Raum 9: Verb 3, Maske 0004, Objekt 140/0 |
| `22C1:011F` | `room09_act_v5_o19_o128` |  | Raum 9: Verb 5, Maske 0020, Objekt 19/128 |
| `22C1:0134` | `room09_act_v1_o128` |  | Raum 9: Verb 1, Maske 0004, Objekt 128/0 |
| `22C1:0152` | `room09_act_v5_o19` |  | Raum 9: Verb 5, Maske 0020, Objekt 19/0 |
| `22C1:0162` | `room09_main` |  | Raum 9 (Raumtabelle) |
| `22C1:060B` | `room09_dialog_event` |  | Raum 9 (Raumtabelle) |
| `2340:0008` | `room10_act_v0_o0` |  | Raum 10: Verb 0, Maske 0080, Objekt 0/0 |
| `2340:0018` | `room10_main` |  | Raum 10 (Raumtabelle) |
| `2340:012A` | `room10_dialog_event` |  | Raum 10 (Raumtabelle) |
| `2379:0005` | `room11_act_v0_o0` |  | Raum 11: Verb 0, Maske 0080, Objekt 0/0 |
| `2379:0015` | `room11_main` |  | Raum 11 (Raumtabelle) |
| `2379:0175` | `room11_ani_event` |  | Raum 11 (Raumtabelle) |
| `2379:01CE` | `room11_dialog_event` |  | Raum 11 (Raumtabelle) |
| `23CD:0009` | `room12_main` |  | Raum 12 (Raumtabelle) |
| `23CD:00FF` | `room12_ani_event` |  | Raum 12 (Raumtabelle) |
| `23CD:0172` | `room12_dialog_event` |  | Raum 12 (Raumtabelle) |
| `23FA:0008` | `room13_main` |  | Raum 13 (Raumtabelle) |
| `23FA:008F` | `room13_ani_event` |  | Raum 13 (Raumtabelle) |
| `2407:000F` | `room14_act_v3_o143` |  | Raum 14: Verb 3, Maske 0004, Objekt 143/0 |
| `2407:002D` | `room14_act_v3_o144` |  | Raum 14: Verb 3, Maske 0004, Objekt 144/0 |
| `2407:005B` | `room14_act_v2_o21` |  | Raum 14: Verb 2, Maske 0004, Objekt 21/0 |
| `2407:00AE` | `room14_act_v11_o30` |  | Raum 14: Verb 11, Maske 0004, Objekt 30/0 |
| `2407:00D7` | `room14_act_v4_o30` |  | Raum 14: Verb 4, Maske 0002, Objekt 30/0 |
| `2407:00E5` | `room14_main` |  | Raum 14 (Raumtabelle) |
| `2407:0205` | `room14_ani_event` |  | Raum 14 (Raumtabelle) |
| `2407:02C0` | `room14_dialog_event` |  | Raum 14 (Raumtabelle) |
| `245B:000D` | `room15_act_v9_o32_o145` |  | Raum 15: Verb 9, Maske 0020, Objekt 32/145 |
| `245B:006E` | `room15_act_v3_o145` |  | Raum 15: Verb 3, Maske 0004, Objekt 145/0 |
| `245B:00C0` | `room15_act_v4_o32` |  | Raum 15: Verb 4, Maske 0004, Objekt 32/0 |
| `245B:00D1` | `room15_act_v1_o64` |  | Raum 15: Verb 1, Maske 0004, Objekt 64/0 |
| `245B:00F1` | `room15_main` |  | Raum 15 (Raumtabelle) |
| `245B:019E` | `room15_dialog_event` |  | Raum 15 (Raumtabelle) |
| `2485:000B` | `room16_act_v9_o18_o146` |  | Raum 16: Verb 9, Maske 0020, Objekt 18/146 |
| `2485:0020` | `room16_act_v3_o146` |  | Raum 16: Verb 3, Maske 0004, Objekt 146/0 |
| `2485:0056` | `room16_act_v3_o147` |  | Raum 16: Verb 3, Maske 0004, Objekt 147/0 |
| `2485:00BF` | `room16_act_v4_o18` |  | Raum 16: Verb 4, Maske 0004, Objekt 18/0 |
| `2485:00D0` | `room16_main` |  | Raum 16 (Raumtabelle) |
| `2485:0255` | `room16_ani_event` |  | Raum 16 (Raumtabelle) |
| `2485:02C8` | `room16_dialog_event` |  | Raum 16 (Raumtabelle) |
| `24DE:0000` | `room17_act_v3_o66` |  | Raum 17: Verb 3, Maske 0004, Objekt 66/0 |
| `24DE:001B` | `room17_act_v1_o240` |  | Raum 17: Verb 1, Maske 0004, Objekt 240/0 |
| `24DE:0027` | `room17_act_v3_o148` |  | Raum 17: Verb 3, Maske 0004, Objekt 148/0 |
| `24DE:0059` | `room17_main` |  | Raum 17 (Raumtabelle) |
| `24DE:0133` | `room17_dialog_event` |  | Raum 17 (Raumtabelle) |
| `24F9:0003` | `room18_act_v6_o120` |  | Raum 18: Verb 6, Maske 0004, Objekt 120/0 |
| `24F9:0035` | `room18_act_v5_o3_o120` |  | Raum 18: Verb 5, Maske 0020, Objekt 3/120 |
| `24F9:007A` | `room18_act_v5_g5_o120` |  | Raum 18: Verb 5, Maske 0020, Objekt -5/120 |
| `24F9:0095` | `room18_act_v5_o1_o120` |  | Raum 18: Verb 5, Maske 0020, Objekt 1/120 |
| `24F9:00A5` | `room18_act_v5_g4_o120` |  | Raum 18: Verb 5, Maske 0020, Objekt -4/120 |
| `24F9:00B5` | `room18_act_v5_o13_o120` |  | Raum 18: Verb 5, Maske 0020, Objekt 13/120 |
| `24F9:00D0` | `room18_act_v5_o13` |  | Raum 18: Verb 5, Maske 0020, Objekt 13/0 |
| `24F9:00EB` | `rooms18_main` |  | Raum 18,19,30,31,32,33,34,35 (Raumtabelle) |
| `24F9:01E8` | `rooms18_ani_event` |  | Raum 18,19,30,31,32,33,34,35 (Raumtabelle) |
| `2523:0053` | `room20_act_v3_o150` |  | Raum 20: Verb 3, Maske 0004, Objekt 150/0 |
| `2523:00AF` | `room20_act_v4_o17` |  | Raum 20: Verb 4, Maske 0004, Objekt 17/0 |
| `2523:00C0` | `room20_main` |  | Raum 20 (Raumtabelle) |
| `2523:01DA` | `room20_dialog_event` |  | Raum 20 (Raumtabelle) |
| `254F:0005` | `room21_act_v0_o0` |  | Raum 21: Verb 0, Maske 0080, Objekt 0/0 |
| `254F:0059` | `room21_act_v3_o151` |  | Raum 21: Verb 3, Maske 0004, Objekt 151/0 |
| `254F:00BD` | `room21_main` |  | Raum 21 (Raumtabelle) |
| `254F:0146` | `room21_dialog_event` |  | Raum 21 (Raumtabelle) |
| `256B:000A` | `room22_act_v1_o149` |  | Raum 22: Verb 1, Maske 0004, Objekt 149/0 |
| `256B:0052` | `room22_act_v6_o149` |  | Raum 22: Verb 6, Maske 0004, Objekt 149/0 |
| `256B:00CA` | `room22_act_v7_o149` |  | Raum 22: Verb 7, Maske 0004, Objekt 149/0 |
| `256B:011B` | `room22_act_v5_o13_o149` |  | Raum 22: Verb 5, Maske 0020, Objekt 13/149 |
| `256B:013B` | `room22_act_v5_g4_o149` |  | Raum 22: Verb 5, Maske 0020, Objekt -4/149 |
| `256B:0165` | `room22_act_v5_g5_o149` |  | Raum 22: Verb 5, Maske 0020, Objekt -5/149 |
| `256B:018C` | `room22_act_v3_o141` |  | Raum 22: Verb 3, Maske 0004, Objekt 141/0 |
| `256B:01AC` | `room22_act_v1_o68` |  | Raum 22: Verb 1, Maske 0004, Objekt 68/0 |
| `256B:01D4` | `room22_act_v1_o67` |  | Raum 22: Verb 1, Maske 0004, Objekt 67/0 |
| `256B:0202` | `room22_act_v2_o23` |  | Raum 22: Verb 2, Maske 0004, Objekt 23/0 |
| `256B:0254` | `room22_act_v5_o13` |  | Raum 22: Verb 5, Maske 0020, Objekt 13/0 |
| `256B:026F` | `room22_act_v5_o25_o23` |  | Raum 22: Verb 5, Maske 0020, Objekt 25/23 |
| `256B:0289` | `room22_act_v4_o149` |  | Raum 22: Verb 4, Maske 0004, Objekt 149/0 |
| `256B:02A5` | `room22_main` |  | Raum 22 (Raumtabelle) |
| `256B:0379` | `room22_dialog_event` |  | Raum 22 (Raumtabelle) |
| `25A5:0006` | `room23_act_v3_o152` |  | Raum 23: Verb 3, Maske 0004, Objekt 152/0 |
| `25A5:0055` | `room23_act_v3_o240` |  | Raum 23: Verb 3, Maske 0004, Objekt 240/0 |
| `25A5:0093` | `room23_main` |  | Raum 23 (Raumtabelle) |
| `25A5:0254` | `room23_dialog_event` |  | Raum 23 (Raumtabelle) |
| `25EB:000F` | `room24_act_v3_o154` |  | Raum 24: Verb 3, Maske 0004, Objekt 154/0 |
| `25EB:0064` | `room24_act_v1_o155` |  | Raum 24: Verb 1, Maske 0004, Objekt 155/0 |
| `25EB:008A` | `room24_act_v1_o157` |  | Raum 24: Verb 1, Maske 0004, Objekt 157/0 |
| `25EB:00B8` | `room24_main` |  | Raum 24 (Raumtabelle) |
| `25EB:0226` | `room24_ani_event` |  | Raum 24 (Raumtabelle) |
| `25EB:0243` | `room24_dialog_event` |  | Raum 24 (Raumtabelle) |
| `2624:0007` | `room25_act_v6_o121` |  | Raum 25: Verb 6, Maske 0004, Objekt 121/0 |
| `2624:004C` | `room25_act_v3_o121` |  | Raum 25: Verb 3, Maske 0004, Objekt 121/0 |
| `2624:0072` | `room25_act_v5_o4_o121` |  | Raum 25: Verb 5, Maske 0020, Objekt 4/121 |
| `2624:0098` | `room25_act_v5_g4_o121` |  | Raum 25: Verb 5, Maske 0020, Objekt -4/121 |
| `2624:00C7` | `room25_act_v5_g5_o121` |  | Raum 25: Verb 5, Maske 0020, Objekt -5/121 |
| `2624:00FB` | `room25_act_v5_o13_o121` |  | Raum 25: Verb 5, Maske 0020, Objekt 13/121 |
| `2624:0121` | `room25_act_v3_o158` |  | Raum 25: Verb 3, Maske 0004, Objekt 158/0 |
| `2624:013C` | `room25_act_v5_o13` |  | Raum 25: Verb 5, Maske 0020, Objekt 13/0 |
| `2624:0157` | `room25_main` |  | Raum 25 (Raumtabelle) |
| `2624:0281` | `room25_ani_event` |  | Raum 25 (Raumtabelle) |
| `2624:032D` | `room25_dialog_event` |  | Raum 25 (Raumtabelle) |
| `267B:0003` | `room26_act_v1_o159` |  | Raum 26: Verb 1, Maske 0004, Objekt 159/0 |
| `267B:0029` | `room26_act_v5_o31_o159` |  | Raum 26: Verb 5, Maske 0020, Objekt 31/159 |
| `267B:004F` | `room26_act_v5_o159` |  | Raum 26: Verb 5, Maske 0020, Objekt 159/0 |
| `267B:006A` | `room26_act_v5_o31` |  | Raum 26: Verb 5, Maske 0020, Objekt 31/0 |
| `267B:0085` | `room26_main` |  | Raum 26 (Raumtabelle) |
| `267B:015B` | `room26_seq_event` |  | Raum 26 (Raumtabelle) |
| `267B:01FE` | `room26_dialog_event` |  | Raum 26 (Raumtabelle) |
| `26A0:000C` | `room27_act_v3_o161` |  | Raum 27: Verb 3, Maske 0004, Objekt 161/0 |
| `26A0:0027` | `room27_act_v3_o242` |  | Raum 27: Verb 3, Maske 0004, Objekt 242/0 |
| `26A0:0042` | `room27_act_v13_o240` |  | Raum 27: Verb 13, Maske 0004, Objekt 240/0 |
| `26A0:0084` | `room27_act_v4_o240` |  | Raum 27: Verb 4, Maske 0002, Objekt 240/0 |
| `26A0:0092` | `room27_act_v6_o123` |  | Raum 27: Verb 6, Maske 0004, Objekt 123/0 |
| `26A0:00C9` | `room27_act_v7_o123` |  | Raum 27: Verb 7, Maske 0004, Objekt 123/0 |
| `26A0:00E9` | `room27_main` |  | Raum 27 (Raumtabelle) |
| `26A0:025C` | `room27_ani_event` |  | Raum 27 (Raumtabelle) |
| `26A0:0271` | `room27_dialog_event` |  | Raum 27 (Raumtabelle) |
| `26D7:0009` | `room28_act_v5_o5_o160` |  | Raum 28: Verb 5, Maske 0020, Objekt 5/160 |
| `26D7:0033` | `room28_act_v5_g5_o160` |  | Raum 28: Verb 5, Maske 0020, Objekt -5/160 |
| `26D7:0059` | `room28_act_v1_o114` |  | Raum 28: Verb 1, Maske 0004, Objekt 114/0 |
| `26D7:0074` | `room28_act_v0_o114` |  | Raum 28: Verb 0, Maske 0001, Objekt 114/0 |
| `26D7:0082` | `room28_act_v4_o160` |  | Raum 28: Verb 4, Maske 0004, Objekt 160/0 |
| `26D7:00AA` | `room28_main` |  | Raum 28 (Raumtabelle) |
| `26D7:0130` | `room28_dialog_event` |  | Raum 28 (Raumtabelle) |
| `26EB:000D` | `room29_act_v1_o162` |  | Raum 29: Verb 1, Maske 0004, Objekt 162/0 |
| `26EB:0028` | `room29_act_v5_o38_o162` |  | Raum 29: Verb 5, Maske 0020, Objekt 38/162 |
| `26EB:003D` | `room29_act_v5_o38` |  | Raum 29: Verb 5, Maske 0020, Objekt 38/0 |
| `26EB:0058` | `room29_main` |  | Raum 29 (Raumtabelle) |
| `26EB:010B` | `room29_ani_event` |  | Raum 29 (Raumtabelle) |
| `26EB:014B` | `room29_dialog_event` |  | Raum 29 (Raumtabelle) |
| `2715:0007` | `room36_act_v13_g9` |  | Raum 36: Verb 13, Maske 0004, Objekt -9/0 |
| `2715:0079` | `room36_act_v4_g9` |  | Raum 36: Verb 4, Maske 0002, Objekt -9/0 |
| `2715:0087` | `room36_act_v0_g9` |  | Raum 36: Verb 0, Maske 0001, Objekt -9/0 |
| `2715:0095` | `room36_main` |  | Raum 36 (Raumtabelle) |
| `2715:0164` | `room36_ani_event` |  | Raum 36 (Raumtabelle) |
| `272B:0009` | `room39_main` |  | Raum 39 (Raumtabelle) |
| `272B:0118` | `room39_ani_event` |  | Raum 39 (Raumtabelle) |
| `2746:0006` | `rooms40_act_v1_o26` |  | Raum 40,42,43,44,45,47,48,49…: Verb 1, Maske 0004, Objekt 26/0 |
| `2746:02DE` | `room79_dialog_event` |  | Raum 79 (Raumtabelle) |
| `2776:0002` | `room41_act_v1_o26` |  | Raum 41: Verb 1, Maske 0004, Objekt 26/0 |
| `2776:0012` | `room41_act_v1_o27` |  | Raum 41: Verb 1, Maske 0004, Objekt 27/0 |
| `2776:0022` | `room41_main` |  | Raum 41 (Raumtabelle) |
| `2776:01C0` | `room41_dialog_event` |  | Raum 41 (Raumtabelle) |
| `27A9:0005` | `room46_act_v6_o115` |  | Raum 46: Verb 6, Maske 0004, Objekt 115/0 |
| `27A9:004A` | `room46_act_v4_o249` |  | Raum 46: Verb 4, Maske 0004, Objekt 249/0 |
| `27A9:008F` | `room46_main` |  | Raum 46 (Raumtabelle) |
| `27A9:0192` | `room46_dialog_event` |  | Raum 46 (Raumtabelle) |

### Modul 2EA0 (Ergänzung): Schrift. Doku: docs/formats/resources.md (Schriftsatz)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `2EA0:00F0` | `clip_compute` |  | near (AX=x, BX=w, CX=y, DX=h): gegen Clip CS:00D4..00DA schneiden, CF=1 wenn außerhalb; CS:00CE Bits 8 links/0x10 rechts/2 oben/4 unten beschnitten |
| `2EA0:039B` | `blit_rows` |  | near; BL Bytes x BH Zeilen von DS:SI nach ES:DI kopieren (wortweise), BP = Zeilenrest; Breite/Zeilen nur Bytes |
| `2EA0:03C3` | `blit_rows_skip` |  | near; wie blit_rows, dazu SI += DX je Zeile |
| `2EA0:04E1` | `blit_rows_tr` |  | near; Rohzeilen, Farbe 0 durchsichtig, CX = BL je Zeile (0 = 65536) |
| `2EA0:0505` | `blit_rows_tr_skip` |  | near; wie blit_rows_tr, dazu SI += DX je Zeile |
| `2EA0:0E1E` | `sprite_target_state` | `void * __cdecl16far sprite_target_state(void)` | Zeiger auf Zielbeschreibung CS:00D4 |
| `2EA0:0E24` | `sprite_set_target` | `void __cdecl16far sprite_set_target(int cx, int cy, int cw, int ch, int pitch, int u, void *dst)` |  |
| `2EA0:0E5F` | `sprite_draw_clip` | `void __cdecl16far sprite_draw_clip(int x, int y, void *spr)` |  |
| `2EA0:0EC3` | `sprite_draw_clip_tr` | `int __cdecl16far sprite_draw_clip_tr(int x, int y, void *spr)` | Typ 0 durchsichtig, sonst gepackt |
| `2EA0:0F16` | `sprite_draw` | `void __cdecl16far sprite_draw(int x, int y, void *spr)` | ohne Clipping |
| `2EA0:0F74` | `text_draw_char` | `void __cdecl16far text_draw_char(int x, int y, char c)` |  |
| `2EA0:0F8F` | `text_draw` | `void __cdecl16far text_draw(int x, int y, char *s)` |  |
| `2EA0:100D` | `text_width` | `int __cdecl16far text_width(char *s)` |  |
| `2EA0:1062` | `char_width` | `int __cdecl16far char_width(int c)` |  |
| `2EA0:108C` | `font_state` | `void * __cdecl16far font_state(void)` | CS:0F6A |
| `2EA0:1143` | `sprite_recolor_near` |  | near |
| `2EA0:1175` | `sprite_recolor` | `void __cdecl16far sprite_recolor(void *spr, int delta)` |  |

### Modul 1E17: Textaufbereitung (Assembler)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1E17:000A` | `text_len_codes` |  | near; Länge ohne/mit Steuercodes 01/03 (2 Byte) |
| `1E17:002D` | `text_expand` | `int __cdecl16far text_expand(void *table, char *src, char *dst, int max)` | Code 02 n -> table[n] |
| `1E17:00B5` | `text_copy_to_cr` | `int __cdecl16far text_copy_to_cr(char *src, char *dst, int max)` |  |
| `1E17:0100` | `text_copy_line` | `int __cdecl16far text_copy_line(char *src, char *dst, int max)` | bis \0 \n \r |
| `1E17:014F` | `text_copy_word` | `int __cdecl16far text_copy_word(char *src, char *dst, int max)` | bis Leerzeichen |
| `1E17:01A0` | `text_measure` | `long __cdecl16far text_measure(char *s, int n, int spacing)` | ax=Zeichen, dx=Breite |
| `1E17:01FB` | `text_flatten` | `void __cdecl16far text_flatten(char *s)` | \n, \r, Code 03 x -> Leerzeichen, Mehrfach-Leerzeichen zusammenfassen (in place); Stringverweis in funcsum war Zufallstreffer (0x0D0A) |

### Modul 1D22: Sprechblasen und Auswahlmenü (C)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1D22:0008` | `rect_clamp_into` | `void __cdecl16far rect_clamp_into(int x0, int y0, int x1, int y1, void *rect)` | Rechteck +2/+4 (Pos), +6/+8 (Größe) in Grenzen schieben |
| `1D22:0082` | `bubble_layout` |  | Parameter: Text, x, y, …, Modus, Rechteck; Breite = max. Zeile + 8, Höhe = Zeilen·Zeilenhöhe + 6; Lage nach mode 0..3 |
| `1D22:01AF` | `bubble_draw` | `void __cdecl16far bubble_draw(void *rect)` | Hintergrund, Zeilen zentriert; Farbe colours[0] einmal am Anfang, 01 n wechselt (wirkt über Zeilen hinweg) |
| `1D22:0303` | `menu_clear` | `void __cdecl16far menu_clear(void *menu)` | Auswahlmenü DS:058A |
| `1D22:0345` | `menu_draw` | `void __cdecl16far menu_draw(void *menu)` | Optionen zeichnen, markierte (+2) mit Farbversatz +3 |
| `1D22:048B` | `menu_add_option` | `void __cdecl16far menu_add_option(void *menu, char *text)` | text_flatten + Umbruch |
| `1D22:0558` | `text_wrap_len` | `int __cdecl16far text_wrap_len(char *s, int width)` | Länge des Textstücks, das in width passt (Wortumbruch; Wortpuffer 200 Byte auf dem Stapel); aus menu_add_option |

### Modul 1B7E: Bildübergänge, Textboxen, Speicherhandles (C)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1B7E:0186` | `draw_frame_bars` |  | 4 Balken vom Rand (surf_put_image_part) |
| `1B7E:0215` | `room_transition` | `void __cdecl16far room_transition(int colormask)` | docs/modules/frameloop.md |
| `1B7E:0570` | `text_draw_centered` | `void __cdecl16far text_draw_centered(int x, int y, char far *s)` | x − Breite/2; portiert |
| `1B7E:059C` | `text_draw_centered_xy` | `void __cdecl16far text_draw_centered_xy(int x, int y, char far *s)` | zusätzlich y − Schrifthöhe/2; portiert |
| `1B7E:00F0` | `gfx_state_save` | `void __cdecl16far gfx_state_save(void *buf)` | 32 Byte: Zeichenfläche (surf_get), Bildpuffer-Deskriptor DS:1D24, Clip DS:19E4 |
| `1B7E:013B` | `gfx_state_restore` | `void __cdecl16far gfx_state_restore(void *buf)` |  |
| `1B7E:039F` | `screen_curtain_in` | `void __cdecl16far screen_curtain_in(void)` | Einblendung 'Vorhang', 24 Schritte je >= 4/100 s (DS:1CF6); docs/modules/frameloop.md |
| `1B7E:04E2` | `screen_reset` | `void __cdecl16far screen_reset(void)` | in XP01 nicht aufgerufen; Bild aus, löschen, Palette schwarz, Palette DS:19DC laden, Clip voll |
| `1B7E:053C` | `clip_reset_full` | `void __cdecl16far clip_reset_full(void)` | Clip DS:19E4 = 0,0,320,200, Ziel A000:0000 |
| `1B7E:059C` | `text_draw_centered_xy` | `void __cdecl16far text_draw_centered_xy(int x, int y, char *s)` | waagrecht und senkrecht (Schrifthöhe/2) zentriert |
| `1B7E:05D5` | `text_list_max_width` | `int __cdecl16far text_list_max_width(char **list)` | max text_width(s+1) über NULL-terminierte Liste |
| `1B7E:0624` | `text_list_height` | `int __cdecl16far text_list_height(char **list, int lineh)` | leere Zeile zählt lineh/2 |
| `1B7E:0666` | `text_draw_formatted` |  | (x, y, char far *s, int breite, int *ox, *oy, *ow, *oh): 1. Zeichen Format: C/c zentriert, F/f Blocksatz (Leerzeichen verteilen; Breite < 0 = von rechts), u/zu breit = linksbündig; liefert Rechteck |
| `1B7E:09B9` | `text_block_draw` |  | in XP01 nicht aufgerufen; (x, y, char far **zeilen, int breite, int zeilenhöhe, int dirty): Block mittig, Zeilen mit text_draw_formatted, Seite des Blocksatzes wechselt je Zeile; dirty 1/2 = dirty_mark/dirty_mark3 |
| `1B7E:0A70` | `palette_fade_out` | `void __cdecl16far palette_fade_out(void)` | aufgerufen vom Abspann `1D84:0008`; 32 Schritte: Schattenpalette in place * (di/256), di = 0x100..0x84 (multipliziert sich auf!), je 4 vretrace; dann schwarz |
| `1B7E:0AF1` | `input_reset_all` | `void __cdecl16far input_reset_all(void)` | in XP01 nicht aufgerufen; Tastaturpuffer, Eingabe zurück, Cursor zeigen |
| `1B7E:0B01` | `input_wait_any` | `void __cdecl16far input_wait_any(void)` | in XP01 nicht aufgerufen; bis ein Ereignis (DS:19A6 != 0) |
| `1B7E:0B13` | `alloc_track_set` | `void * __cdecl16far alloc_track_set(void **list)` | in XP01 nicht aufgerufen; Liste der verfolgten Blöcke setzen (geleert), liefert alte |
| `1B7E:0B48` | `alloc_track_add` | `void * __cdecl16far alloc_track_add(void *p)` | an Liste anhängen; ohne Liste fatal DS:1422 |
| `1B7E:0BA7` | `alloc_track_free` | `void __cdecl16far alloc_track_free(unsigned n)` | die letzten n Blöcke freigeben (n > Anzahl -> alle) |
| `1B7E:0C1C` | `alloc_track_restore` | `void __cdecl16far alloc_track_restore(void **old)` | in XP01 nicht aufgerufen; alle freigeben, alte Liste wieder setzen |
| `1B7E:0C35` | `xalloc_tracked` | `void * __cdecl16far xalloc_tracked(long n)` | in XP01 nicht aufgerufen |
| `1B7E:0C51` | `alloc_huge_tracked` | `void * __cdecl16far alloc_huge_tracked(long n)` | in XP01 nicht aufgerufen; mem_alloc_huge_fill, NULL erlaubt |
| `1B7E:0C80` | `screen_bands_in` | `void __cdecl16far screen_bands_in(void)` | Einblendung 'Bänder', 32 Schritte je >= 2/100 s |
| `1B7E:0D39` | `screen_bands_out` |  | in XP01 nicht aufgerufen; UNVERIFIED: Gegenstück zu 0C80 (gleicher Aufbau mit DS:02C4) |

### Modul 1284: Rolltext im Fenster (nur Raum 26, 267B). Doku: docs/modules/textroll.md

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1284:0001` | `roll_seek` | `int __cdecl16far roll_seek(int pos)` | aktuelle Zeile vorrücken bis Zeile.y > pos; Summe der Pausen ('*' 0x50, '+' 0x28, '-' 0x14); DS:1D28 = pos |
| `1284:0079` | `roll_draw` | `void __cdecl16far roll_draw(void)` | sichtbare Zeilen ab DS:1D2A zeichnen, Clip 0x67..0xD9 / 0x11..0x46 |
| `1284:015E` | `roll_build` | `int __cdecl16far roll_build(void)` | Zeilentabelle aus Texttabelle DS:0BCE aufbauen ({x, y, far text}), liefert Gesamthöhe |
| `1284:029A` | `roll_free` | `void __cdecl16far roll_free(void)` |  |

## XP00 (142 Einträge)

### Module (aus XP01 übertragen)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1000:02AD` | `tc_lxursh` |  | = XP01 1000:02D1; LXURSH@ |
| `1000:0511` | `video_detect_bios` |  | = XP01 1000:055C; INT 10h, "COMPAQ"-Prüfung (UNVERIFIED Zweck) |
| `1076:065A` | `snd_play_music` | `void __cdecl16far snd_play_music(void *song, int mode)` | = XP01 1104:069C; "PLX"-Daten oder Liedstruktur (+10/+14/+34/+38); mode -1 = merken |
| `1076:0756` | `snd_fade_music` | `void __cdecl16far snd_fade_music(int speed)` | = XP01 1104:0798; <0: warten bis Ende |
| `1076:07A7` | `snd_stop_music` | `void __cdecl16far snd_stop_music(void)` | = XP01 1104:07E9 |
| `1076:07F5` | `snd_stop_sfx` | `void __cdecl16far snd_stop_sfx(void)` | = XP01 1104:0837 |
| `1076:080C` | `fatal_exit` | `void __cdecl16far fatal_exit(char *fmt, ...)` | = XP01 1104:084E; alles herunterfahren, Meldung ausgeben (NULL = keine), tc_exit |
| `1076:088F` | `pal_set` | `void __cdecl16far pal_set(void *rgb, int start, int count)` | = XP01 1104:08D1; VGA + Schattenpalette DS:19E8 |
| `1076:0907` | `ptrlist_append` | `int __cdecl16far ptrlist_append(void **list, void *p)` | = XP01 1104:097A |
| `1076:093D` | `con_printf_wrap` | `void __cdecl16far con_printf_wrap(char *fmt, ...)` | = XP01 1104:09B0 |
| `1076:094D` | `unpack_in_memory` | `void * __cdecl16far unpack_in_memory(void *src, long srclen, void *dst, long dstmax)` | = XP01 1104:09C0; RIB oder roh; dst NULL -> allozieren |
| `1076:0C0E` | `fileinfo_alloc` |  | = XP01 1104:0C81; alloziert Puffer für file_load |
| `1076:0CE5` | `file_load_into` | `long __cdecl16far file_load_into(char *name, void *buf, long max)` | = XP01 1104:0D58 |
| `1076:0DF9` | `cmdline_option` | `char * __cdecl16far cmdline_option(char *name)` | = XP01 1104:0E6C; sucht Schalter in argv (Großschreibung); Rest-String |
| `1076:0ECF` | `xalloc` | `void * __cdecl16far xalloc(long size)` | = XP01 1104:0F42; mem_alloc_huge_fill oder fatal „Zuwenig Hauptspeicher frei!“ |
| `1076:0FA3` | `con_puts` |  | = XP01 1104:1016; dos_write(1, s, strlen) |
| `1076:0FD2` | `file_exists` | `int __cdecl16far file_exists(char *name)` | = XP01 1104:1045 |
| `1076:0FF8` | `file_seek_or_die` | `void __cdecl16far file_seek_or_die(char *name, int handle, long pos)` | = XP01 1104:106B |
| `1076:1029` | `res_load_from_group` |  | = XP01 1104:109C; ptr_add + unpack_in_memory; UNVERIFIED Parameter |
| `1076:107E` | `version_check` |  | = XP01 1104:10F1; /VERSION, RESOURCE\PRGVER.DAT |
| `1076:161E` | `fgroup_close_file` | `void __cdecl16far fgroup_close_file(void *fg)` | = XP01 1104:16FC |
| `1076:163D` | `fgroup_header_size` | `long __cdecl16far fgroup_header_size(void *fg)` | = XP01 1104:171B; n*12 + 8 |
| `1076:1651` | `memgroup_size` | `long __cdecl16far memgroup_size(void *table, int i)` | = XP01 1104:172F; size[i] einer Speicher-Gruppe |
| `1076:1680` | `memgroup_get` | `void * __cdecl16far memgroup_get(void *table, int i, void *buf, long max)` | = XP01 1104:175E |
| `1076:16C7` | `memgroup_reloc` | `int __cdecl16far memgroup_reloc(void *table)` | = XP01 1104:17A5; Offsets -> Zeiger, "NULLPTR"-Einträge -> NULL |
| `11E8:0004` | `vga_set_palette` | `void __cdecl16far vga_set_palette(void *rgb, int start, int count)` | = XP01 10D7:0008; 3C8h/3C9h, 6-Bit-Werte |
| `11E8:0027` | `pal_scale` | `void __cdecl16far pal_scale(void *src, void *dst, int count, unsigned factor)` | = XP01 10D7:002B; min(63, (v*f>>8) + Bit7(v*f)); f=0 -> 0 |
| `11E8:0143` | `reloc_offset_list` | `int __cdecl16far reloc_offset_list(long *table)` | = XP01 10D7:0147; 0-terminierte uint32-Offsets (rel. zur Tabelle) -> Far-Zeiger; Anzahl |
| `11E8:01C5` | `reloc_offsets_nz` | `void __cdecl16far reloc_offsets_nz(void *base, long *table, int n)` | = XP01 10D7:01C9; wie oben, 0 bleibt NULL |
| `11E8:021C` | `ptr_add` | `void * __cdecl16far ptr_add(void *p, long off)` | = XP01 10D7:0220; normalisiert |
| `11E8:023F` | `mem_copy_huge` | `void __cdecl16far mem_copy_huge(void *src, void *dst, long n)` | = XP01 10D7:0243 |
| `1215:0006` | `vga_wait_retrace_near` |  | = XP01 1DE4:0008; near; Register erhalten |
| `1215:0256` | `image_add_rect` | `void __cdecl16far image_add_rect(void *img, int x, int y, int w, int h, int delta)` | = XP01 1DE4:0258 |
| `1215:0287` | `copy_band_interlaced` | `void __cdecl16far copy_band_interlaced(void *src, void *dst, int w)` | = XP01 1DE4:0289; 64 Zeilen, Abstand 640, nach Retrace |
| `1215:02E8` | `clear_band_interlaced` | `void __cdecl16far clear_band_interlaced(void *dst, int w)` | = XP01 1DE4:02EA |
| `147F:0004` | `p2l_open` | `void __cdecl16far p2l_open(int music, int samples)` | = XP01 1E5C:0009; öffnet RESOURCE\PSMP2L.DAT, lädt die 3 Tabellen |
| `147F:0171` | `p2l_free` | `void __cdecl16far p2l_free(void *p)` | = XP01 1E5C:0176 |
| `147F:028A` | `p2l_get_c` | `void * __cdecl16far p2l_get_c(long idx, ...)` | = XP01 1E5C:028F; Tabelle DS:1EEA (16-Byte-Einträge); UNVERIFIED Parameter |
| `147F:0567` | `p2l_load_entry` |  | = XP01 1E5C:056C; near; Eintrag lesen + ggf. RIB-entpacken (2E84) |
| `147F:05DD` | `p2l_read_at` |  | = XP01 1E5C:05E2; near; seek + read (Fehler "P2L: Kann ...") |
| `1604:1FD6` | `dirty_rect_blocks` |  | = XP01 2C3C:1FD6; near; Pixelrechteck -> Blockbereich (auf 320x200 begrenzt), CF=1 wenn leer |
| `1604:226E` | `dirty_copy_spans` | `void __cdecl16far dirty_copy_spans(void *src, void *dst)` | = XP01 2C3C:226E |
| `1604:2326` | `copy_rect_mark` | `void __cdecl16far copy_rect_mark(void *src, void *dst, int x, int y, int w, int h)` | = XP01 2C3C:2326 |
| `1840:0430` | `scale_block` | `void __cdecl16far scale_block(void *src, void *dst, int sw, int sh, int spitch, int dw, int dh, int dpitch)` | = XP01 27C7:0430; UNVERIFIED Parameter |
| `1888:0000` | `cursor_anim_reset` |  | = XP01 2819:00C0; near |
| `1888:001B` | `input_build_event` |  | = XP01 2819:00DB; near; füllt Ereignis DS:19A6 (Typ), 19A8 (Shift), 19AA (Code), 19AC.. (Pos/Hotspot), 19B8 (Zone) |
| `1888:00F0` | `input_get_event` | `void * __cdecl16far input_get_event(void)` | = XP01 2819:01B0; inkl. Tastaturübersetzung, BIOS 0040:0017 & 1F |
| `1888:0150` | `zone_remove` | `void __cdecl16far zone_remove(void *zone)` | = XP01 2819:0210 |
| `1888:01B0` | `cursor_save_bg` |  | = XP01 2819:0270; near; aus A000 in Puffer [DS:045A + (DS:0458^4)] |
| `1888:01F6` | `cursor_clip` |  | = XP01 2819:02B6; near |
| `1888:0278` | `cursor_draw` |  | = XP01 2819:0338; near; Farbe 0 transparent |
| `1888:02BF` | `cursor_restore_bg` |  | = XP01 2819:037F; near |
| `1888:02F8` | `cursor_restore_bg_cur` |  | = XP01 2819:03B8; near |
| `1888:0349` | `cursor_draw_to` | `void __cdecl16far cursor_draw_to(void *shape, void *dst)` | = XP01 2819:0409; UNVERIFIED Parameter |
| `1888:049F` | `kbd_set_keymap` | `void __cdecl16far kbd_set_keymap(unsigned char *scancodes12)` | = XP01 2819:055F |
| `1888:04D0` | `kbd_gamekeys_mode` | `int __cdecl16far kbd_gamekeys_mode(int on)` | = XP01 2819:0590; <0 nur abfragen |
| `1888:06E1` | `kbd_buffered_install` |  | = XP01 2819:07A1; near |
| `1888:06F3` | `kbd_buffered_flush` |  | = XP01 2819:07B3; near |
| `1888:0758` | `kbd_get_near` |  | = XP01 2819:0818; near |
| `1888:08F0` | `zone_find_prev` |  | = XP01 2819:09E0; near |
| `1888:0917` | `zone_unlink` |  | = XP01 2819:0A07; near |
| `1888:0930` | `zone_push_front` |  | = XP01 2819:0A20; near |
| `1888:09C0` | `cursor_show` | `int __cdecl16far cursor_show(void)` | = XP01 2819:0AB0 |
| `1888:0A12` | `cursor_hide` | `int __cdecl16far cursor_hide(void)` | = XP01 2819:0B02 |
| `1888:0A3A` | `cursor_hide_in_rect` | `int __cdecl16far cursor_hide_in_rect(int x, int y, int w, int h)` | = XP01 2819:0B2A |
| `1888:0AAA` | `cursor_unfreeze` | `int __cdecl16far cursor_unfreeze(void)` | = XP01 2819:0B9A |
| `1888:0B90` | `input_init` | `int __cdecl16far input_init(void)` | = XP01 2819:0C80; Maus da? (INT-33h-Vektor, Reset), Rückgabe DS:0394 |
| `1888:0BFE` | `input_shutdown` | `void __cdecl16far input_shutdown(void)` | = XP01 2819:0CEE |
| `1888:0C42` | `input_tick` |  | = XP01 2819:0D32; near |
| `1888:0C89` | `mouse_read_accel` |  | = XP01 2819:0D79; near; INT 33h/0Bh + 05h, Beschleunigung, Teiler DS:047A/047C, Grenzen DS:03AA..03B0 |
| `1888:0DAB` | `input_zones_and_anim` |  | = XP01 2819:0E9B; near; Zonen-Treffertest (Liste DS:0496), Cursorform/Animation |
| `1888:1108` | `cursor_select_shape` |  | = XP01 2819:11F8; near |
| `1888:11D3` | `cursor_move_overlap` |  | = XP01 2819:12C3; near; Neuzeichnen bei überlappender Bewegung |
| `1888:1457` | `input_reset` |  | = XP01 2819:1547; near |
| `19D4:000A` | `surf_get_image` | `void __cdecl16far surf_get_image(int x, int y, int w, int h, void *dst)` | = XP01 2B72:0008; schreibt w,h + Pixel |
| `19D4:004A` | `surf_put_image` | `void __cdecl16far surf_put_image(int x, int y, void *img)` | = XP01 2B72:0048; deckend |
| `19D4:0084` | `surf_put_image_part` | `void __cdecl16far surf_put_image_part(int x, int y, void *img, int sx, int sy, int w, int h)` | = XP01 2B72:0082 |
| `19D4:010C` | `surf_clear` | `void __cdecl16far surf_clear(int color)` | = XP01 2B72:010A |
| `19D4:0132` | `vga_wait_vretrace` | `void __cdecl16far vga_wait_vretrace(void)` | = XP01 2B72:0130; 3DAh Bit 3: Ende abwarten, dann Beginn |
| `19D4:01E0` | `video_set_mode13` | `int __cdecl16far video_set_mode13(void)` | = XP01 2B72:020E; liefert alten Modus |
| `19D4:01F6` | `surf_set` | `void __cdecl16far surf_set(void *desc)` | = XP01 2B72:0224; NULL -> A000:0000, 320x200 |
| `19D4:023C` | `vga_detect` | `int __cdecl16far vga_detect(void)` | = XP01 2B72:02AC; INT 10h/1Bh; <0 = keine VGA |
| `1AB4:0060` | `psm_link_module` |  | = XP01 2975:0060; near; Modulkopf prüfen (5 Wörter + "NS"), relozieren, Stubs patchen |
| `1AB4:00F6` | `psm_unlink_stubs` |  | = XP01 2975:00F6; near; Stubs wieder auf 2975:0110 |
| `1B07:0E57` | `timer_reconfigure` |  | = XP01 29C8:0E57; near; CX = Feature-Flags -> wählt Handlerkette (CS:009C/009E/00BE/00DC/00E2...) |
| `1B07:11DA` | `timer_set_cb_stack` | `long __cdecl16far timer_set_cb_stack(void *stack_top)` | = XP01 29C8:11DA; NULL -> Slots löschen |
| `1B07:12A8` | `timer_slot_clear` | `long __cdecl16far timer_slot_clear(int slot)` | = XP01 29C8:12A8 |
| `1B07:12D0` | `timer_slot_set_internal` |  | = XP01 29C8:12D0; near; BX = Slot (10 Byte ab CS:0116), AX = Rate, [BP+8] = Rückruf |
| `1B07:1402` | `timer_slot_set` | `long __cdecl16far timer_slot_set(int slot, void *callback, int rate)` | = XP01 29C8:1402; Rate in 1/100 s (Teiler von 11930 PIT) |
| `1B07:1429` | `timer_set_hook17a` | `long __cdecl16far timer_set_hook17a(void *fn)` | = XP01 29C8:1429; UNVERIFIED Zweck |
| `1B07:1461` | `timer_set_hook188` | `long __cdecl16far timer_set_hook188(void *fn)` | = XP01 29C8:1461; UNVERIFIED Zweck |
| `1B07:14BB` | `timer_catch_up` |  | = XP01 29C8:14BB; near; aufgelaufene Takte CS:00CC/00CE auf Zählerblock und Slots verteilen |
| `1B07:15CC` | `tdrv_exclusive_rate` |  | = XP01 29C8:15CC; Treiber-API: AX = PIT-Teiler, ES:BX = Rückruf (exklusiv); AX=0 beendet |
| `1B07:166D` | `timer_set_base_rate` | `int __cdecl16far timer_set_base_rate(unsigned pit_divisor)` | = XP01 29C8:166D; < 100 ignoriert |
| `1B07:170F` | `timer_set_counters` | `void * __cdecl16far timer_set_counters(void *block)` | = XP01 29C8:170F; Block: ms, 3x 1/120 s, 4x 1/100 s, 4x 1/10 s (Wörter) |
| `1B07:17F4` | `timer_calib_once` |  | = XP01 29C8:17F4; near |
| `1B07:184F` | `timer_calibrate` | `int __cdecl16far timer_calibrate(void)` | = XP01 29C8:184F; Schleifendurchläufe je 0x4000 PIT-Takte (8 Messungen gemittelt) |
| `1B07:1883` | `timer_init` | `void __cdecl16far timer_init(void)` | = XP01 29C8:1883; BIOS-Tick-Schleife (CS:019F), INT 8 umbiegen, kalibrieren -> CS:00AA, CS:0092 = /2 |
| `1B07:18FB` | `timer_shutdown` | `int __cdecl16far timer_shutdown(void)` | = XP01 29C8:18FB; PIT0 = 65536, INT 8 zurück, Lautsprecher aus |
| `1B07:1965` | `timer_watchdog` | `int __cdecl16far timer_watchdog(void)` | = XP01 29C8:1965; IRQ ausgeblieben + PIT steht -> PIT neu laden |
| `1B07:1A20` | `cpu_speed_index` | `int __cdecl16far cpu_speed_index(int bios_ticks)` | = XP01 29C8:1A20; von XP01 nicht aufgerufen |
| `1CEC:0003` | `dos_open` | `int __cdecl16far dos_open(char *name, int mode)` | = XP01 2FF3:0005; INT 21h/3Dh; merkt Handle in CS:0108 |
| `1CEC:0038` | `dos_create` | `int __cdecl16far dos_create(char *name, int attr)` | = XP01 2FF3:003A; INT 21h/3Ch; merkt Handle |
| `1CEC:006F` | `dos_close` | `int __cdecl16far dos_close(int handle)` | = XP01 2FF3:0071; INT 21h/3Eh; trägt Handle aus |
| `1CEC:009D` | `dos_read` | `int __cdecl16far dos_read(int handle, void *buf, unsigned n)` | = XP01 2FF3:009F; INT 21h/3Fh |
| `1CEC:00BC` | `dos_write` | `int __cdecl16far dos_write(int handle, void *buf, unsigned n)` | = XP01 2FF3:00BE; INT 21h/40h; n=0 -> 0 |
| `1CEC:00DF` | `dos_close_all` | `void __cdecl16far dos_close_all(void)` | = XP01 2FF3:00E1; schließt alle gemerkten Handles |
| `1CEC:014C` | `dos_seek` | `long __cdecl16far dos_seek(int handle, long pos)` | = XP01 2FF3:01AA; INT 21h/4200h (ab Dateianfang) |
| `1D03:0007` | `dos_file_size` | `long __cdecl16far dos_file_size(char *name)` | = XP01 3017:0015; FindFirst (Attr 17h) mit eigener DTA; Größe oder -Fehlercode |
| `1D1A:000C` | `video_set_mode` | `void __cdecl16far video_set_mode(int mode)` | = XP01 3035:0004; INT 10h/00h; mode 8 = Hercules (CRTC 3B4, Tabelle ab 3035:003D, BIOS 0449=7) |
| `1D22:000A` | `wstrlen` | `int __cdecl16far wstrlen(short *s)` | = XP01 3044:000C; Anzahl 16-Bit-Wörter bis 0-Wort |
| `1D22:0030` | `str_rfind` | `char * __cdecl16far str_rfind(char *s, char c)` | = XP01 3044:0032; letztes c; nicht gefunden -> s+strlen(s); leer -> s |
| `1D22:0060` | `str_find_index` | `int __cdecl16far str_find_index(char *s, char c)` | = XP01 3044:0090; Index von c bzw. strlen(s) |
| `1D22:008A` | `str_copy_n` | `void __cdecl16far str_copy_n(char *src, char *dst, unsigned n)` | = XP01 3044:00BA; kopiert min(strlen+1, n) Bytes |
| `1D22:00B8` | `str_copy` | `void __cdecl16far str_copy(char *src, char *dst)` | = XP01 3044:00E8 |
| `1D22:00DE` | `str_cmp` | `int __cdecl16far str_cmp(char *a, char *b)` | = XP01 3044:010E; -1/0/1, vergleicht bis min(Länge+1) |
| `1D22:021C` | `str_upper` | `char * __cdecl16far str_upper(char *s)` | = XP01 3044:0272; In-place über Tabelle 3044:0172 (CP437, Umlaute -> Großbuchstaben) |
| `1D22:0240` | `str_len` | `int __cdecl16far str_len(char *s)` | = XP01 3044:0296 |
| `1D47:000A` | `mem_set` | `void __cdecl16far mem_set(void *dst, char v, unsigned n)` | = XP01 306F:0000 |
| `1D47:0028` | `mem_copy` | `void __cdecl16far mem_copy(void *src, void *dst, unsigned n)` | = XP01 306F:001E; Quelle zuerst! |
| `1D47:004C` | `mem_cmp_len` | `int __cdecl16far mem_cmp_len(void *a, void *b, int n)` | = XP01 306F:0042; Länge des gleichen Präfixes (n<0: rückwärts), UNVERIFIED Details |
| `1D4F:0036` | `heap_setup_internal` |  | = XP01 307D:0036; near; DOS 4Ah (Programmblock verkleinern), Kopf in DGROUP:0000.. |
| `1D4F:0300` | `heap_alloc_internal` |  | = XP01 307D:0300; near; AX = Größe (Einheit UNVERIFIED, vermutlich Bytes) -> ES = Blockkopf |
| `1D4F:0720` | `mem_free` | `int __cdecl16far mem_free(void *p)` | = XP01 307D:0720; prüft Zeiger, gibt frei |
| `1D4F:0750` | `mem_alloc` | `void * __cdecl16far mem_alloc(unsigned size)` | = XP01 307D:0750; ohne Füllen; Ergebnis seg:0000 |
| `1D4F:0790` | `mem_alloc_huge_fill` | `void * __cdecl16far mem_alloc_huge_fill(long size)` | = XP01 307D:07D0; > 64 KB möglich, füllt |
| `1D4F:0800` | `mem_free2` | `int __cdecl16far mem_free2(void *p)` | = XP01 307D:0840; wie mem_free (zweiter Einstieg, Unterschied UNVERIFIED) |
| `1DD1:000A` | `tc_exit` | `void __cdecl16far tc_exit(int code)` | = XP01 310A:0005; atexit-Tabelle DGROUP:2FA8 (32), Zähler 18BC; Hooks 18B0/18B4/18B8; dann _exit |
| `1DD1:003D` | `tc_atexit` | `int __cdecl16far tc_atexit(void *fn)` | = XP01 310A:0038 |

### Modul 105C: XP00-Hauptprogramm (C)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `105C:0008` | `xp00_main` | `void __cdecl16far xp00_main(void)` | Schalter /JUKEBOX und /?; mit SAVEGAME.SAV zusätzlicher Menüpunkt Fortsetzen |
| `105C:00BF` | `xp00_exit` |  | UNVERIFIED |
| `105C:00E4` | `xp00_load_cfg` |  | SAVEGAME.CFG lesen |

### Modul 1311: Intro, Hauptmenü, Jukebox (C)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1311:0002` | `intro_poll_abort` |  | Taste/Klick -> Abbruch |
| `1311:001E` | `intro_fade_step` |  | pal_scale + Retrace + pal_set |
| `1311:0056` | `intro_fade` |  | UNVERIFIED Richtung/Parameter |
| `1311:0134` | `intro_show_image` |  | INTROS-Eintrag laden, Palette, einblenden |
| `1311:0342` | `main_menu` | `int __cdecl16far main_menu(void)` | Hauptmenü: Neu / Fortsetzen / Beenden |
| `1311:059D` | `intro_sequence` | `void __cdecl16far intro_sequence(void)` | Logos, Musik, Titel, Menü |
| `1311:0789` | `jukebox` | `void __cdecl16far jukebox(void)` | versteckte Musikauswahl |
| `1311:0BB5` | `outro_sequence` |  | UNVERIFIED |
| `1311:0DBF` | `dev_load_panel_idc` |  | Entwickler: RESOURCE.TMP\PANEL0.IDC/BOX |
| `1311:0E38` | `credits_sequence` |  | UNVERIFIED (INTROS-Eintrag 8) |

