"""Emulated PC sound hardware for the differential tests – the same model as src/core/pchw.h
(PIC pair, 8237 channels 0-3, PIT channel 2 / port 61h, Sound Blaster 16). Both must behave
identically; docs/modules/pchw.md describes the model."""

PIT_HZ = 1193182
NEVER = 1 << 64


class Pic:
    def __init__(self):
        self.imr = [0xF8, 0x0C]  # measured in DOSBox-X
        self.irr = [0, 0]
        self.isr = [0, 0]
        self.iflag = True
        self.delivering = False
        self.on_irq = None  # fn(vector), runs the handler to its end

    def raise_(self, irq):
        if irq >= 8:
            self.irr[1] |= 1 << (irq - 8)
        else:
            self.irr[0] |= 1 << irq
        self.deliver()

    def inp(self, port):
        p = 0 if port in (0x20, 0x21) else 1
        return self.imr[p] if port & 1 else self.irr[p]

    def out(self, port, v):
        p = 0 if port in (0x20, 0x21) else 1
        if port & 1:
            self.imr[p] = v
        elif v == 0x20:
            for i in range(8):
                if self.isr[p] & (1 << i):
                    self.isr[p] &= ~(1 << i)
                    break
        self.deliver()

    def set_if(self, on):
        self.iflag = on
        self.deliver()

    def pending_vector(self):
        """Next deliverable vector without delivering (for the emulator's own dispatch)."""
        for i in range(8):
            if self.isr[0] & (1 << i):
                return None
            if self.imr[0] & (1 << i):
                continue
            if i == 2:
                for k in range(8):
                    if self.isr[1] & (1 << k):
                        break
                    if (self.irr[1] & ~self.imr[1]) & (1 << k):
                        return 0x70 + k
            elif self.irr[0] & (1 << i):
                return 8 + i
        return None

    def acknowledge(self, vec):
        if vec >= 0x70:
            k = vec - 0x70
            self.irr[1] &= ~(1 << k)
            self.isr[1] |= 1 << k
            self.isr[0] |= 4
        else:
            i = vec - 8
            self.irr[0] &= ~(1 << i)
            self.isr[0] |= 1 << i

    def deliver(self):
        while self.iflag and not self.delivering and self.on_irq:
            vec = self.pending_vector()
            if vec is None:
                return
            self.acknowledge(vec)
            self.delivering = True
            self.iflag = False
            self.on_irq(vec)
            self.iflag = True
            self.delivering = False


PAGE_CH = {0x87: 0, 0x83: 1, 0x81: 2, 0x82: 3}


class Dma:
    def __init__(self):
        self.ch = [dict(base_addr=0, base_count=0, addr=0, count=0, mode=0, page=0, masked=True)
                   for _ in range(4)]
        self.status = 0
        self.flipflop = False

    def inp(self, port):
        if port < 8:
            c = self.ch[port >> 1]
            v = c["count"] if port & 1 else c["addr"]
            b = (v >> 8) if self.flipflop else v & 0xFF
            self.flipflop = not self.flipflop
            return b
        if port == 0x08:
            s = self.status
            self.status &= 0xF0
            return s
        if port in PAGE_CH:
            return self.ch[PAGE_CH[port]]["page"]
        return 0xFF

    def out(self, port, v):
        if port < 8:
            c = self.ch[port >> 1]
            k = "base_count" if port & 1 else "base_addr"
            base = c[k]
            base = (base & 0xFF) | (v << 8) if self.flipflop else (base & 0xFF00) | v
            c[k] = base
            c["count" if port & 1 else "addr"] = base
            self.flipflop = not self.flipflop
        elif port in (0x08, 0x09):
            pass
        elif port == 0x0A:
            self.ch[v & 3]["masked"] = bool(v & 4)
        elif port == 0x0B:
            self.ch[v & 3]["mode"] = v
        elif port == 0x0C:
            self.flipflop = False
        elif port == 0x0D:
            self.flipflop = False
            self.status = 0
            for c in self.ch:
                c["masked"] = True
        elif port == 0x0E:
            for c in self.ch:
                c["masked"] = False
        elif port == 0x0F:
            for i in range(4):
                self.ch[i]["masked"] = bool(v >> i & 1)
        elif port in PAGE_CH:
            self.ch[PAGE_CH[port]]["page"] = v

    def read(self, mem_read, c, n):
        k = self.ch[c & 3]
        out = bytearray()
        while len(out) < n and not k["masked"]:
            out += mem_read(((k["page"] << 16) | k["addr"]) & 0xFFFFF, 1)
            k["addr"] = (k["addr"] - 1 if k["mode"] & 0x20 else k["addr"] + 1) & 0xFFFF
            if k["count"]:
                k["count"] -= 1
                continue
            self.status |= 1 << (c & 3)
            if k["mode"] & 0x10:
                k["addr"], k["count"] = k["base_addr"], k["base_count"]
            else:
                k["count"] = 0xFFFF
                k["masked"] = True
        return bytes(out)


class Pit2:
    def __init__(self):
        self.ctrl = 0xB6
        self.port61 = 0
        self.reload = self.count = self.latch = 0
        self.latched = self.hi_next = self.whi_next = False

    def inp(self, port):
        if port == 0x61:
            return self.port61
        if port != 0x42:
            return 0xFF
        if self.port61 & 1:
            self.count = (self.count - 1) & 0xFFFF
        v = self.latch if self.latched else self.count
        acc = self.ctrl >> 4 & 3
        if acc == 1:
            self.latched = False
            return v & 0xFF
        if acc == 2:
            self.latched = False
            return v >> 8
        b = v >> 8 if self.hi_next else v & 0xFF
        if self.hi_next:
            self.latched = False
        self.hi_next = not self.hi_next
        return b

    def out(self, port, v):
        if port == 0x61:
            rise = not (self.port61 & 1) and (v & 1)
            self.port61 = v
            if rise and (self.ctrl >> 1 & 7) in (1, 5):
                self.count = self.reload
            return
        if port == 0x43:
            if v >> 6 != 2:
                return
            if (v >> 4 & 3) == 0:
                self.latch, self.latched, self.hi_next = self.count, True, False
                return
            self.ctrl = v
            self.hi_next = self.whi_next = False
            return
        if port != 0x42:
            return
        acc = self.ctrl >> 4 & 3
        if acc == 1:
            self.reload = v
        elif acc == 2:
            self.reload = v << 8
        else:
            self.reload = ((self.reload & 0xFF) | (v << 8)) if self.whi_next else v
            self.whi_next = not self.whi_next
            if self.whi_next:
                return
        self.count = self.reload


def _dsp_params(c):
    if c & 0xF0 in (0xB0, 0xC0):
        return 3
    if c in (0x10, 0x40, 0xE0, 0xE2, 0xE4):
        return 1
    if c in (0x14, 0x16, 0x17, 0x41, 0x42, 0x48, 0x80):
        return 2
    return 0


# SB Pro volume registers → SB16 register pair (core/pchw.cpp sbpro_pair)
SBPRO_PAIR = {0x04: 0x32, 0x22: 0x30, 0x26: 0x34, 0x28: 0x36}


class Sb16:
    def __init__(self, pic, dma, mem_read, base=0x220, irq=7, dmach=1):
        self.pic, self.dma, self.mem_read = pic, dma, mem_read
        self.base, self.irq, self.dmach = base, irq, dmach
        self.on_output = None  # fn(tick, data, channels, rate)
        self.mixer = bytearray(256)
        for r in (0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37):
            self.mixer[r] = 0xF8
        self.now = 0
        self.in_reset = False
        self.outq = []
        self.last = 0xAA
        self.write_busy = 0
        self.cmd = 0
        self.need = self.got = 0
        self.par = [0, 0, 0]
        self.mixer_index = 0
        self.irq8_pending = False
        self.speaker = False
        self.rate = 22050
        self.block = 0x800
        self.mode = "off"
        self.paused = self.exit_auto = False
        self.channels = 1
        self.cur_block = 0
        self.cur_rate = 22050
        self.block_start = self.block_end = 0

    def owns(self, port):
        return self.base <= port < self.base + 0x10

    def reset(self):
        self.outq = []
        self.need = self.got = 0
        self.irq8_pending = False
        self.speaker = False
        self.mode = "off"
        self.paused = self.exit_auto = False

    def inp(self, port):
        o = port - self.base
        if o == 0x5:
            if self.mixer_index == 0x80:
                return {2: 1, 5: 2, 7: 4, 10: 8}.get(self.irq, 0)
            if self.mixer_index == 0x81:
                return 1 << self.dmach
            if self.mixer_index == 0x82:
                return 1 if self.irq8_pending else 0
            r = SBPRO_PAIR.get(self.mixer_index)
            if r is not None:  # SB Pro register on the SB16 pair (as DOSBox-X)
                l, rr = self.mixer[r] >> 3, self.mixer[r + 1] >> 3
                return ((l & 0x1E) << 3) | ((rr & 0x1E) >> 1)
            return self.mixer[self.mixer_index]
        if o == 0xA:
            if self.outq:
                self.last = self.outq.pop(0)
            return self.last
        if o == 0xC:
            if self.in_reset:
                return 0xFF
            self.write_busy += 1
            return 0xFF if self.write_busy & 8 else 0x7F
        if o == 0xE:
            self.irq8_pending = False
            return 0xFF if self.outq else 0x7F
        return 0xFF

    def out(self, port, v):
        o = port - self.base
        if o == 0x4:
            self.mixer_index = v
        elif o == 0x5:
            r = SBPRO_PAIR.get(self.mixer_index)
            if r is not None:
                self.mixer[r] = ((((v & 0xF0) >> 3) | 1) << 3) & 0xFF
                self.mixer[r + 1] = ((((v & 0x0F) << 1) | 1) << 3) & 0xFF
            else:
                self.mixer[self.mixer_index] = v
        elif o == 0x6:
            if v & 1:
                self.in_reset = True
                self.reset()
            elif self.in_reset:
                self.in_reset = False
                self.outq.append(0xAA)
        elif o == 0xC:
            if self.in_reset:
                return
            if self.need:
                self.par[self.got] = v
                self.got += 1
                if self.got == self.need:
                    self.need = 0
                    self.command(self.cmd)
                return
            self.cmd, self.got = v, 0
            self.need = _dsp_params(v)
            if not self.need:
                self.command(v)

    def command(self, c):
        p = self.par
        length = (p[0] | p[1] << 8) + 1
        if c & 0xF0 == 0xC0:
            self.block = (p[1] | p[2] << 8) + 1
            self.channels = 2 if p[0] & 0x20 else 1
            self.mode = "auto" if c & 4 else "single"
            self.exit_auto = self.paused = False
            self.start_block()
        elif c == 0x14:
            self.block, self.channels, self.mode = length, 1, "single"
            self.exit_auto = self.paused = False
            self.start_block()
        elif c == 0x1C:
            self.channels, self.mode = 1, "auto"
            self.exit_auto = self.paused = False
            self.start_block()
        elif c == 0x40:
            self.rate = 1000000 // (256 - p[0])
        elif c in (0x41, 0x42):
            self.rate = p[0] << 8 | p[1]
        elif c == 0x48:
            self.block = length
        elif c == 0xD0:
            if self.mode != "off" and not self.paused:
                self.paused = True
                self.block_end = self.block_end - self.now if self.block_end > self.now else 0
        elif c == 0xD4:
            if self.paused:
                self.paused = False
                self.block_end += self.now
        elif c == 0xD1:
            self.speaker = True
        elif c == 0xD3:
            self.speaker = False
        elif c == 0xDA:
            self.exit_auto = True
        elif c == 0xE0:
            self.outq.append(~p[0] & 0xFF)
        elif c == 0xE1:
            self.outq += [4, 5]
        elif c == 0xF2:
            self.irq8_pending = True
            self.pic.raise_(self.irq)

    def start_block(self):
        self.cur_block = self.block
        self.cur_rate = self.rate or 1
        data = self.dma.read(self.mem_read, self.dmach, self.cur_block)
        self.block_start = self.now
        frames = len(data) // self.channels
        if self.on_output and data:
            self.on_output(self.block_start, data, self.channels, self.cur_rate)
        if len(data) < self.cur_block:
            self.mode = "off"
            return
        self.block_end = self.block_start + (frames * PIT_HZ + self.cur_rate - 1) // self.cur_rate

    def next_event(self):
        return NEVER if self.mode == "off" or self.paused else self.block_end

    def run_until(self, tick):
        while self.mode != "off" and not self.paused and self.block_end <= tick:
            self.now = self.block_end
            if self.mode == "single" or self.exit_auto:
                self.mode = "off"
                self.exit_auto = False
            else:
                self.start_block()
            self.irq8_pending = True
            self.pic.raise_(self.irq)
        if tick > self.now:
            self.now = tick


class PcHw:
    def __init__(self, mem_read):
        self.pic = Pic()
        self.dma = Dma()
        self.pit2 = Pit2()
        self.sb = Sb16(self.pic, self.dma, mem_read)

    def owns(self, port):
        return (port < 0x10 or 0x81 <= port <= 0x87 or port in (0x20, 0x21, 0xA0, 0xA1, 0x42, 0x43, 0x61)
                or (0x200 <= port < 0x400 and not 0x388 <= port <= 0x38B))  # OPL: own log

    def inp(self, port):
        if port < 0x10 or 0x81 <= port <= 0x87:
            return self.dma.inp(port)
        if port in (0x20, 0x21, 0xA0, 0xA1):
            return self.pic.inp(port)
        if port in (0x42, 0x43, 0x61):
            return self.pit2.inp(port)
        if self.sb.owns(port):
            return self.sb.inp(port)
        if 0x200 <= port < 0x400:
            return 0xFF  # open bus
        raise RuntimeError("PcHw: IN %04Xh" % port)

    def out(self, port, v):
        if port < 0x10 or 0x81 <= port <= 0x87:
            return self.dma.out(port, v)
        if port in (0x20, 0x21, 0xA0, 0xA1):
            return self.pic.out(port, v)
        if port in (0x42, 0x43, 0x61):
            return self.pit2.out(port, v)
        if self.sb.owns(port):
            return self.sb.out(port, v)
        if 0x200 <= port < 0x400:
            return None  # open bus
        raise RuntimeError("PcHw: OUT %04Xh, %02X" % (port, v))


def selftest():
    """The scenarios of tests/test_pchw.cpp on this model."""
    mem = bytearray(0x100000)
    hw = PcHw(lambda lin, n: bytes(mem[lin:lin + n]))
    hw.out(0x226, 1)
    assert hw.inp(0x22C) == 0xFF
    hw.out(0x226, 0)
    assert hw.inp(0x22E) & 0x80 and hw.inp(0x22A) == 0xAA and not hw.inp(0x22E) & 0x80
    hw.out(0x22C, 0xE1)
    assert (hw.inp(0x22A), hw.inp(0x22A)) == (4, 5)
    assert sum(hw.inp(0x22C) >> 7 for _ in range(16)) == 8
    # SB Pro volume registers on the SB16 pairs
    hw.out(0x224, 0x04)
    assert hw.inp(0x225) == 0xFF
    hw.out(0x225, 0xAA)
    assert hw.sb.mixer[0x32] == hw.sb.mixer[0x33] == 0xA8 and hw.inp(0x225) == 0xAA
    hw.out(0x224, 0x26)
    hw.out(0x225, 0xCE)
    assert (hw.sb.mixer[0x34], hw.sb.mixer[0x35]) == (0xC8, 0xE8)
    hw.out(0x224, 0x35)
    hw.out(0x225, 0x10)
    hw.out(0x224, 0x26)
    assert hw.inp(0x225) == 0xC1
    hw.out(0x224, 0x22)
    assert hw.inp(0x225) == 0xFF
    vecs = []

    def h(v):
        vecs.append(v)
        hw.inp(0x22E)
        hw.out(0x20, 0x20)
    hw.pic.on_irq = h
    hw.out(0x22C, 0xF2)
    assert not vecs
    hw.out(0x21, 0x78)
    assert vecs == [0x0F]
    hw.pic.set_if(False)
    hw.out(0x22C, 0xF2)
    assert len(vecs) == 1
    hw.pic.set_if(True)
    assert len(vecs) == 2 and hw.pic.isr[0] == 0
    # auto-init stereo
    buf = 0x44B6A
    mem[buf:buf + 0x100] = b"\x01" * 0x100
    mem[buf + 0x100:buf + 0x200] = b"\x02" * 0x100
    blocks = []
    hw.sb.on_output = lambda t, d, ch, rate: blocks.append((t, d[0], len(d), ch, rate))
    irqs = []
    hw.pic.on_irq = lambda v: (irqs.append(v), hw.inp(0x22E), hw.out(0x20, 0x20))
    for p, v in ((0x0A, 5), (0x0C, 0), (0x0B, 0x59), (0x02, 0x6A), (0x02, 0x4B), (0x0C, 0),
                 (0x03, 0xFF), (0x03, 0x01), (0x83, 0x04), (0x0A, 1)):
        hw.out(p, v)
    for b in (0x41, 0x56, 0x22, 0xC6, 0x20, 0xFF, 0x00):
        hw.out(0x22C, b)
    block = (128 * PIT_HZ + 22049) // 22050
    hw.sb.run_until(block * 3)
    assert len(irqs) == 3 and len(blocks) == 4 and blocks[1][0] == block
    assert [b[1] for b in blocks[:3]] == [1, 2, 1] and blocks[0][2:] == (0x100, 2, 22050)
    assert hw.inp(0x08) & 2
    hw.out(0x22C, 0xDA)
    hw.sb.run_until(block * 10)
    assert len(irqs) == 4 and len(blocks) == 4
    hw.out(0x61, hw.inp(0x61) & 0xFC)
    hw.out(0x43, 0xA2)
    hw.out(0x42, 0xC8)
    hw.out(0x61, 1)
    n = 0
    while hw.inp(0x42):
        n += 1
    assert n == 0xC700
    print("pchw selftest ok")


if __name__ == "__main__":
    selftest()
