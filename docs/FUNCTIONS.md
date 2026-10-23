# Funktionen (generiert aus `re/symbols/*.names.txt`)

Nicht von Hand bearbeiten: `tools/re/gen_functions_md.py > docs/FUNCTIONS.md`.
Adressen: Ghidra-Konvention (Ladebasis 1000), siehe `docs/BINARY.md`.

## XP01 (337 Einträge)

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
| `2C3C:20C1` | `dirty_test` | `int __cdecl16far dirty_test(int x, int y, int w, int h)` | != 0, wenn ein Block markiert |
| `2C3C:20F2` | `dirty_test_spread` | `int __cdecl16far dirty_test_spread(int x, int y, int w, int h)` | markiert ganzes Rechteck (=1), falls ein Block markiert |
| `2C3C:2134` | `dirty_test_spread_or` | `int __cdecl16far dirty_test_spread_or(int x, int y, int w, int h)` |  |
| `2C3C:217A` | `dirty_copy_blocks` | `void __cdecl16far dirty_copy_blocks(void *src, void *dst)` | markierte 4x4-Blöcke kopieren (Zeile 320) |
| `2C3C:21EA` | `dirty_build_spans` | `void __cdecl16far dirty_build_spans(void)` |  |
| `2C3C:226E` | `dirty_copy_spans` | `void __cdecl16far dirty_copy_spans(void *src, void *dst)` |  |
| `2C3C:22B6` | `dirty_copy_age` | `void __cdecl16far dirty_copy_age(void *src, void *dst)` | Flag >>= 1, kopieren falls Bit 0 war gesetzt |
| `2C3C:2326` | `copy_rect_mark` | `void __cdecl16far copy_rect_mark(void *src, void *dst, int x, int y, int w, int h)` |  |
| `2C3C:23C0` | `dirty_to_tilemap` | `int __cdecl16far dirty_to_tilemap(void *map, int tw, int th, int cols, int rows)` | 4x4-Flags -> Kachel-Dirtykarte; UNVERIFIED Parameterreihenfolge |
| `2C3C:23F8` | `dirty_to_tilemap_row` |  | near |

### Modul 27C7: Bildskalierung (Assembler, = XP00 1840). DDA mit 8.8-Faktoren, negativ = gespiegelt.

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `27C7:0038` | `scale_core` |  | near; AX = Zielbreite (vorzeichenbehaftet), BX = Zielhöhe; Zeilen-/Spaltenschritt über Tabellen CS:0018/0028 |
| `27C7:0430` | `scale_block` | `void __cdecl16far scale_block(void *src, void *dst, int sw, int sh, int spitch, int dw, int dh, int dpitch)` | UNVERIFIED Parameter |
| `27C7:0470` | `sprite_scale` | `unsigned __cdecl16far sprite_scale(void *src, void *dst, unsigned max, int sx, int sy)` | neu = (\|s\|*w + 0x7F) >> 8; Rückgabe Größe oder 0; nur Rohbilder |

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
| `13F7:0436` | `anis_check_trigger` |  | near |
| `13F7:0532` | `anis_start_sequence` |  | near; Sequenz n starten (Offset +78[n]) |
| `13F7:05BF` | `anis_jump` |  | near |
| `13F7:05F2` | `anis_run` |  | near; Zustandsmaschine +07 (Tabelle 0C5D), Opcodes über DS:0514 |
| `13F7:0C6B` | `anis_step_linked` |  | near |
| `13F7:0CF9` | `anis_step_parts` |  | near |
| `13F7:0D37` | `ani_op_end` |  | Opcode 00 |
| `13F7:0D7D` | `ani_op_return` |  | Opcode 01 |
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
| `1F48:01A1` | `ani_sprite_reset` | `void __cdecl16far ani_sprite_reset(void *spr, int seg)` |  |
| `1F48:0260` | `ani_room_bind` | `void __cdecl16far ani_room_bind(void *arg)` | ANIS-Objekte prüfen ("ANIS"), mit Sprites verknüpfen |
| `1F48:082B` | `room_kind` | `int __cdecl16far room_kind(void)` | Art (+07) des aktuellen Raums |

### Modul 1EE6: Spielstand/Optionen (C). Doku: docs/formats/savegame.md

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1EE6:000E` | `cfg_checksum` |  | near; rnd_seed(+0A); acc=Seed; 5 Wörter: acc+=w; acc*=0x3E5 |
| `1EE6:0079` | `savegame_load_all` | `void __cdecl16far savegame_load_all(void)` | SAVEGAME.CFG + SAVEGAME.SAV (falls vorhanden und gültig) |
| `1EE6:023F` | `savegame_write` | `void __cdecl16far savegame_write(void)` | nur wenn DS:180E; Seed = BIOS-Ticks |
| `1EE6:0371` | `cfg_write` | `void __cdecl16far cfg_write(void)` | nur wenn DS:1F2E |
| `1EE6:0444` | `savegame_save` | `void __cdecl16far savegame_save(void)` | Zustand nach 3374:0014.. packen, schreiben |
| `1EE6:050F` | `savegame_goto_loaded` | `void __cdecl16far savegame_goto_loaded(void)` | DS:200C = 5Bh, DS:200A = 1 |
| `1EE6:0523` | `savegame_restore` |  | near; Zustand aus 3374 zurück (letzter Block nur 0x3A Byte!) |
| `1EE6:05D3` | `mouse_speed_apply` | `void __cdecl16far mouse_speed_apply(void)` | DS:17CE -> DS:047A/047C |

### Modul 1060: Hauptprogramm (C)

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1060:000A` | `xp01_main` | `void __cdecl16far xp01_main(void)` | Hauptschleife über Raumtabelle 3181 |
| `1060:02CF` | `game_init_resources` |  | near; DIALOG/BFROOM/GLOBAL.ANI laden, Debugflags |
| `1060:04BF` | `main_special_state` |  | Sonderzustände der Raumtabelle (Art 1..5); UNVERIFIED |
| `1060:054A` | `main_room_repeat` |  | near |
| `1060:05A3` | `main_room_back` |  | near |
| `1060:05BA` | `optname_decode` |  | near; Baustein decodieren (a=rückwärts, b=-1, c=Großbuchstabe) |
| `1060:067C` | `optname_check` |  | near; "#"+A+B in argv? -> Flag |
| `1060:06C7` | `debug_flags_from_cmdline` | `int __cdecl16far debug_flags_from_cmdline(void)` | docs/modules/debugflags.md |

### Modul 1000: Turbo-C-Startup (modifiziert "Palladix")

| Adresse | Name | Prototyp | Bemerkung |
|---|---|---|---|
| `1000:0000` | `c0_entry` |  | Startup: PSP/Umgebung, Heap, main() über DS:19BE?, exit |
| `1000:0118` | `c0_exit_dos` |  | INT 21h/4Ch |
| `1000:01C8` | `tc_lxmul` |  | 32-Bit-Multiplikation (LXMUL@) |
| `1000:0290` | `tc_lxlsh` |  | LXLSH@ |
| `1000:02B1` | `tc_lxrsh` |  | LXRSH@ |
| `1000:02D1` | `tc_lxursh` |  | LXURSH@ |
| `1000:02F2` | `tc_ldiv` |  | LDIV@/LUDIV@ UNVERIFIED Variante |
| `1000:055C` | `video_detect_bios` |  | INT 10h, "COMPAQ"-Prüfung (UNVERIFIED Zweck) |

