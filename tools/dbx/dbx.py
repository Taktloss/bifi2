#!/usr/bin/env python3
"""Steuerung des Originalspiels in DOSBox-X (lokal gepatcht, siehe tools/dbx/README.md).

DOSBox-X läuft unsichtbar unter Xvfb und verbindet sich über `mcp_server` mit diesem Skript.
Protokoll: Zeile `REQ <id> <CMD> [args]`, Antwort `BEGIN <id> OK|ERR` … `END <id>`.
CMD = EXEC <Debuggerbefehl> | BREAK | PING | STATE | TICKS | MOUSE dx dy | BTN n 0|1 |
      KEY name 0|1 | VGADUMP pfad | PSP | REGS | PEEK seg off len | POKE seg off hex
      (Zahlen bei PEEK/POKE hexadezimal)

Als Bibliothek:
    with Dbx(game_dir, out_dir) as d:
        d.start("xp00.exe"); d.wait(10); d.png("menu")

Als Dauerprozess (eine Zeile pro Aktion über FIFO, Antworten in OUT/ctl.log):
    tools/dbx/dbx.py serve --game DIR --out DIR --run xp00.exe
    tools/dbx/dbx.py send DIR "png menu" "click 160 179" ...
Aktionen im Dauerbetrieb: wait SEK | png NAME | mouse DX DY | moveto X Y | click [N] |
    key NAME | hold NAME 0|1 | type TEXT | exec DEBUGGERBEFEHL | state | ticks | regs | psp |
    peek SSSS:OOOO LEN (Ghidra-Adresse, relativ zum Ladesegment) | quit
"""
import argparse
import itertools
import os
import pty
import socket
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
DOSBOX = os.path.expanduser("~/.local/opt/dosbox-x/bin/dosbox-x")

VGA_DUMP_SIZE = 768 + 64000 + 256 * 1024 + 4

# Cursorposition des Spiels (eigene Mausroutine, liest Mickeys über INT 33h/0Bh):
# Ghidra-Adresse der Wörter x, y im jeweiligen Programm.
CURSOR_VARS = {
    "XP00": (0x1DD7, 0x0270),  # XP00 1888:0C89 schreibt DGROUP:0270/0272
    "XP01": (0x350A, 0x0486),  # XP01 2819:0D79 (gleiche Routine, DGROUP:0486/0488)
}


def start_xvfb():
    """Xvfb auf einem freien Display starten (Nummer wählt Xvfb selbst)."""
    rfd, wfd = os.pipe()
    proc = subprocess.Popen(["Xvfb", "-displayfd", str(wfd), "-screen", "0", "1024x768x24",
                             "-nolisten", "tcp"], pass_fds=(wfd,),
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    os.close(wfd)
    with os.fdopen(rfd) as f:
        num = f.readline().strip()
    if not num:
        raise SystemExit("Xvfb startet nicht")
    return proc, ":" + num


class Dbx:
    def __init__(self, game, out, conf=None, extra_args=()):
        self.game = os.path.abspath(game)
        self.out = os.path.abspath(out)
        self.conf = conf or os.path.join(HERE, "bifi.conf")
        self.extra_args = list(extra_args)
        self.ids = itertools.count(1)
        self.box = self.xvfb = self.conn = None
        self.buf = b""
        # Mauszeigerposition des Spiels, soweit von uns gesetzt (siehe mouse_to).
        self.cursor = None

    # --- Lebenszyklus -------------------------------------------------------
    def start(self, *dos_commands):
        os.makedirs(self.out, exist_ok=True)
        srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        srv.bind(("127.0.0.1", 0))
        srv.listen(1)
        port = srv.getsockname()[1]
        self.xvfb, display = start_xvfb()
        env = dict(os.environ, DISPLAY=display, SDL_VIDEODRIVER="x11", SDL_AUDIODRIVER="dummy")
        env.pop("WAYLAND_DISPLAY", None)
        cmd = [DOSBOX, "-conf", self.conf, "-fastlaunch", "-nomenu", "-nopromptfolder",
               "-set", "dosbox mcp_server=%d" % port,
               "-set", "log logfile=" + os.path.join(self.out, "dosbox-x.log"),
               "-c", 'mount c "%s"' % self.game, "-c", "c:"]
        for c in dos_commands:
            cmd += ["-c", c]
        cmd += self.extra_args
        # Der DOSBox-X-Debugger startet nur mit Terminal (isatty 0/1/2): Pseudo-Terminal anlegen
        # und dessen Ausgabe (curses-Oberfläche) in eine Datei ableiten, damit nichts blockiert.
        master, slave = pty.openpty()
        env["TERM"] = "xterm"
        env["COLUMNS"], env["LINES"] = "160", "50"
        self.box = subprocess.Popen(cmd, env=env, cwd=self.out, stdin=slave, stdout=slave,
                                    stderr=slave, close_fds=True)
        os.close(slave)
        log = open(os.path.join(self.out, "stdout.txt"), "wb")

        def drain():
            while True:
                try:
                    data = os.read(master, 65536)
                except OSError:
                    break
                if not data:
                    break
                log.write(data)
                log.flush()
        threading.Thread(target=drain, daemon=True).start()
        srv.settimeout(30)
        self.conn, _ = srv.accept()
        srv.close()
        self.conn.settimeout(60)
        return self

    def close(self):
        if self.box and self.box.poll() is None:
            self.box.terminate()
            try:
                self.box.wait(5)
            except subprocess.TimeoutExpired:
                self.box.kill()
        if self.xvfb:
            self.xvfb.terminate()
        if self.conn:
            self.conn.close()

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()

    # --- Protokoll ----------------------------------------------------------
    def request(self, command, payload=""):
        rid = str(next(self.ids))
        self.conn.sendall(("REQ %s %s %s\n" % (rid, command, payload)).encode())
        lines, ok = [], None
        while True:
            while b"\n" not in self.buf:
                chunk = self.conn.recv(65536)
                if not chunk:
                    raise ConnectionError("DOSBox-X hat die Verbindung geschlossen")
                self.buf += chunk
            line, self.buf = self.buf.split(b"\n", 1)
            line = line.decode("latin-1")
            if ok is None:
                if line.startswith("BEGIN %s " % rid):
                    ok = line.endswith(" OK")
                continue  # Ereignisse/fremde Antworten ignorieren
            if line == "END %s" % rid:
                break
            lines.append(line)
        if not ok:
            raise RuntimeError("%s %s: %s" % (command, payload, " | ".join(lines)))
        return lines

    def exec(self, debugger_command):
        return self.request("EXEC", debugger_command)

    def state(self):
        return self.request("STATE")[0]

    # --- Speicher -----------------------------------------------------------
    def psp(self):
        return int(self.request("PSP")[0], 16)

    def seg(self, ghidra_seg):
        """Ghidra-Segment (Ladebasis 1000) -> Laufzeitsegment des aktuellen Programms."""
        return (self.psp() + 0x10 + ghidra_seg - 0x1000) & 0xFFFF

    def peek(self, seg, off, n, ghidra=True):
        if ghidra:
            seg = self.seg(seg)
        return bytes.fromhex(self.request("PEEK", "%x %x %x" % (seg, off, n))[0])

    def poke(self, seg, off, data, ghidra=True):
        if ghidra:
            seg = self.seg(seg)
        self.request("POKE", "%x %x %s" % (seg, off, bytes(data).hex()))

    def regs(self):
        return dict(kv.split("=") for kv in self.request("REGS")[0].split())

    # --- Eingabe ------------------------------------------------------------
    def key(self, name, hold=0.08):
        self.request("KEY", "%s 1" % name)
        time.sleep(hold)
        self.request("KEY", "%s 0" % name)

    def type(self, text):
        names = {" ": "space", "\n": "enter", ".": "period", ",": "comma", "-": "minus"}
        for ch in text:
            self.key(names.get(ch, ch.lower()))
            time.sleep(0.05)

    def mouse(self, dx, dy):
        self.request("MOUSE", "%g %g" % (dx, dy))

    def cursor_pos(self, prog="XP00"):
        seg, off = CURSOR_VARS[prog]
        b = self.peek(seg, off, 4)
        return int.from_bytes(b[:2], "little", signed=True), int.from_bytes(b[2:], "little", signed=True)

    def moveto(self, x, y, prog="XP00", tries=40):
        """Spielcursor in geschlossener Schleife auf (x, y) bringen."""
        for _ in range(tries):
            cx, cy = self.cursor_pos(prog)
            dx, dy = x - cx, y - cy
            if dx == 0 and dy == 0:
                return True
            step = lambda d: max(-40, min(40, d * 2))
            self.mouse(step(dx), step(dy))
            time.sleep(0.06)
        return False

    def button(self, n, down):
        self.request("BTN", "%d %d" % (n, 1 if down else 0))

    def click(self, n=0, hold=0.1):
        self.button(n, True)
        time.sleep(hold)
        self.button(n, False)

    # --- Bild ---------------------------------------------------------------
    def vga(self):
        """(palette[768] 6-Bit, pixels[64000], vram[256K], start, offset)"""
        path = os.path.join(self.out, ".vga.bin")
        self.request("VGADUMP", path)
        data = open(path, "rb").read()
        if len(data) != VGA_DUMP_SIZE:
            raise RuntimeError("VGA-Dump unvollständig")
        pal, pix = data[:768], data[768:768 + 64000]
        vram = data[768 + 64000:768 + 64000 + 262144]
        start = int.from_bytes(data[-4:-2], "little")
        offset = int.from_bytes(data[-2:], "little")
        return pal, pix, vram, start, offset

    def png(self, name):
        """Mode-13h-Bild (320x200, ohne Skalierung) als PNG speichern."""
        from PIL import Image
        pal, pix, *_ = self.vga()
        img = Image.frombytes("P", (320, 200), pix)
        img.putpalette(bytes((c << 2) | (c >> 4) for c in pal))
        path = os.path.join(self.out, name + ".png")
        img.save(path)
        return path


# --- Dauerbetrieb -----------------------------------------------------------
def serve(a):
    fifo = os.path.join(os.path.abspath(a.out), "ctl")
    log = fifo + ".log"
    os.makedirs(a.out, exist_ok=True)
    if not os.path.exists(fifo):
        os.mkfifo(fifo)
    with Dbx(a.game, a.out, extra_args=a.dosbox_arg) as d:
        d.start(*a.run)
        with open(log, "a") as L:
            L.write("READY\n")
        while True:
            with open(fifo) as f:
                lines = [l.strip() for l in f if l.strip()]
            for line in lines:
                op, _, arg = line.partition(" ")
                try:
                    res = do_action(d, op, arg)
                except Exception as e:  # Fehler protokollieren, weiterlaufen
                    res = ["FEHLER: %s" % e]
                with open(log, "a") as L:
                    L.write("> %s\n" % line)
                    for r in res or []:
                        L.write("  %s\n" % r)
                    L.write("DONE\n")
                if op == "quit":
                    return


def do_action(d, op, arg):
    if op == "wait":
        time.sleep(float(arg))
    elif op == "png":
        return [d.png(arg)]
    elif op == "mouse":
        dx, dy = arg.split()
        d.mouse(float(dx), float(dy))
    elif op == "moveto":
        x, y = arg.split()[:2]
        prog = arg.split()[2] if len(arg.split()) > 2 else "XP00"
        return ["ok" if d.moveto(int(x), int(y), prog) else "nicht erreicht",
                "pos %d %d" % d.cursor_pos(prog)]
    elif op == "click":
        d.click(int(arg or 0))
    elif op == "peek":
        addr, n = arg.split()
        seg, off = (int(v, 16) for v in addr.split(":"))
        return [d.peek(seg, off, int(n, 0)).hex()]
    elif op == "regs":
        return d.request("REGS")
    elif op == "psp":
        return d.request("PSP")
    elif op == "key":
        d.key(arg)
    elif op == "hold":
        name, down = arg.split()
        d.request("KEY", "%s %s" % (name, down))
    elif op == "type":
        d.type(arg)
    elif op == "exec":
        return d.exec(arg)
    elif op in ("state", "ticks"):
        return d.request(op.upper())
    elif op == "req":
        cmd, _, payload = arg.partition(" ")
        return d.request(cmd.upper(), payload)
    elif op == "quit":
        pass
    else:
        return ["unbekannte Aktion"]


def send(a):
    fifo = os.path.join(os.path.abspath(a.out), "ctl")
    log = fifo + ".log"
    before = open(log).read().count("DONE\n") if os.path.exists(log) else 0
    with open(fifo, "w") as f:
        f.write("\n".join(a.actions) + "\n")
    want = before + len(a.actions)
    pos = len(open(log).read()) if os.path.exists(log) else 0
    deadline = time.time() + a.timeout
    while time.time() < deadline:
        text = open(log).read()
        if text.count("DONE\n") >= want:
            sys.stdout.write(text[pos:])
            return
        time.sleep(0.05)
    raise SystemExit("Zeitüberschreitung")


def main():
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("serve")
    s.add_argument("--game", required=True)
    s.add_argument("--out", required=True)
    s.add_argument("--run", action="append", default=[])
    s.add_argument("--dosbox-arg", action="append", default=[])
    c = sub.add_parser("send")
    c.add_argument("out")
    c.add_argument("actions", nargs="+")
    c.add_argument("--timeout", type=float, default=120)
    a = ap.parse_args()
    serve(a) if a.cmd == "serve" else send(a)


if __name__ == "__main__":
    main()
