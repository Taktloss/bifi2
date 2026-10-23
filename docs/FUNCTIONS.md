# Funktionen (generiert aus `re/symbols/*.names.txt`)

Nicht von Hand bearbeiten: `tools/re/gen_functions_md.py > docs/FUNCTIONS.md`.
Adressen: Ghidra-Konvention (Ladebasis 1000), siehe `docs/BINARY.md`.

## XP01 (218 Einträge)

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
| `2FF3:0150` | `dos_write_line` | `int __cdecl16far dos_write_line(int handle, char *s)` | schreibt s + CR LF |
| `2FF3:01AA` | `dos_seek` | `long __cdecl16far dos_seek(int handle, long pos)` | INT 21h/4200h (ab Dateianfang) |

### Modul 300F: Zahl aus Text (Assembler)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `300F:001A` | `parse_reset_handlers` | `void __cdecl16far parse_reset_handlers(void)` | setzt Fehlerzeiger CS:0011/0013 auf RET (CS:0019) |
| `300F:0026` | `parse_uint` | `unsigned __cdecl16far parse_uint(char *s)` | dezimal; CS:000A = Anzahl Ziffern, CS:000C/0E = Endzeiger; keine Ziffer -> CS:[0013](), Überlauf -> CS:[0011]() |

### Modul 3017: Dateigröße

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `3017:0015` | `dos_file_size` | `long __cdecl16far dos_file_size(char *name)` | FindFirst (Attr 17h) mit eigener DTA; Größe oder -Fehlercode |

### Modul 302C: Zahl -> Text (statischer Puffer in CS:0080..0093)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `302C:000E` | `utoa_static` | `char * __cdecl16far utoa_static(unsigned v)` | dezimal, Ergebnis in CS-Puffer (nicht reentrant) |
| `302C:0036` | `itoa_static` | `char * __cdecl16far itoa_static(int v)` | wie utoa_static, mit '-' |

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
CS:0034 gefüllt (Startwert 0000; ob es geändert wird: UNVERIFIED).

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `307D:0036` | `heap_setup_internal` |  | near; DOS 4Ah (Programmblock verkleinern), Kopf in DGROUP:0000.. |
| `307D:0081` | `heap_init` | `void __cdecl16far heap_init(void)` |  |
| `307D:0110` | `heap_release_internal` |  | near; Block freigeben/verschmelzen |
| `307D:0300` | `heap_alloc_internal` |  | near; AX = Größe (Einheit UNVERIFIED, vermutlich Bytes) -> ES = Blockkopf |
| `307D:0720` | `mem_free` | `int __cdecl16far mem_free(void *p)` | prüft Zeiger, gibt frei |
| `307D:0750` | `mem_alloc` | `void * __cdecl16far mem_alloc(unsigned size)` | ohne Füllen; Ergebnis seg:0000 |
| `307D:0790` | `mem_alloc_fill` | `void * __cdecl16far mem_alloc_fill(unsigned size)` | füllt mit CS:0034 |
| `307D:07D0` | `mem_alloc_huge_fill` | `void * __cdecl16far mem_alloc_huge_fill(long size)` | > 64 KB möglich, füllt |
| `307D:0840` | `mem_free2` | `int __cdecl16far mem_free2(void *p)` | wie mem_free (zweiter Einstieg, Unterschied UNVERIFIED) |
| `307D:0870` | `mem_max_free` | `long __cdecl16far mem_max_free(void)` | größter freier DOS-Block in Bytes |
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
| `29C8:10EE` | `tdrv_set_periodic_stack` |  | Treiber-API: Rückruf ES:BX mit eigenem Stack (CS:00F2) alle AX Takte |
| `29C8:11BE` | `tdrv_set_stack` |  | Treiber-API: Stack ES:BX für 10EE |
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
| `29C8:166D` | `timer_set_base_rate` | `int __cdecl16far timer_set_base_rate(unsigned pit_divisor)` | < 100 ignoriert |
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
| `2819:0210` | `zone_remove` | `void __cdecl16far zone_remove(void *zone)` |  |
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
| `2819:0A67` | `zone_insert_after` |  | near |
| `2819:0A8E` | `zone_replace` |  | near |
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
| `1104:0CE7` | `path_make` | `void __cdecl16far path_make(char *name, char *dst, int max)` | '*' am Anfang = Programmverzeichnis (argv[0]); UNVERIFIED Detail |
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
| `1104:080B` | `snd_play_sfx` | `void __cdecl16far snd_play_sfx(void *sfx, int arg)` |  |
| `1104:0837` | `snd_stop_sfx` | `void __cdecl16far snd_stop_sfx(void)` |  |
| `1104:08D1` | `pal_set` | `void __cdecl16far pal_set(void *rgb, int start, int count)` | VGA + Schattenpalette DS:19E8 |
| `1104:090E` | `pal_load` | `void __cdecl16far pal_load(unsigned char *p)` | {start, count (0=256), rgb[]}; 0..7F zusätzlich transformiert nach 80..FF (12AF:01EF) |
| `1104:097A` | `ptrlist_append` | `int __cdecl16far ptrlist_append(void **list, void *p)` |  |
| `1104:09B0` | `con_printf_wrap` | `void __cdecl16far con_printf_wrap(char *fmt, ...)` |  |

