"""os_patch.py on the PC: OS start-up stub, then the LCD interrupt alone over a real home screen. Needs the user's own Roland files.
python -I os/test_os_patch.py raw_patched.bin BOOTROM.BIN ram.pkl"""
import os, pickle, random, sys
H = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [H, os.path.join(H, '..', 'tools')]
import h8emu, os_patch as P
img, boot, ram = open(sys.argv[1], 'rb').read(), open(sys.argv[2], 'rb').read(), pickle.load(open(sys.argv[3], 'rb'))


class Cpu(h8emu.Emu):
    def step(self):                                            # stc.b exr,rd and ldc.b rs,exr: the emulator does not know them
        op, x = self.rb(self.pc), self.rb(self.pc + 1)
        if op == 2 and x >> 4 == 1: self.s8(x & 15, self.exr); self.pc += 2
        elif op == 3 and x >> 4 == 1: self.exr = self.g8(x & 15); self.pc += 2
        else: super().step()


class Esp:
    """the other end: answers as tap.h does, but only as long as the question is fresh. miss = how often it is not listening"""
    def __init__(self, data=b'', miss=0.0, seed=2): self.q = list(data); self.seq = 0; self.ask = None; self.left = 0; self.miss = miss; self.rnd = random.Random(seed); self.reads = 0; self.bus = 0
    def write(self, v):
        self.ask = None; self.bus = v
        if v < 0xC0 or self.rnd.random() < self.miss: return
        if v == 0xC3:
            if self.q: self.q.pop(0); self.seq ^= 1
            return
        if not self.q: return                                  # nothing to say: it stays off the wires
        b = self.q[0]
        self.ask = {0xC0: 0xA4 | self.seq, 0xC1: b, 0xC2: b ^ 255}[v]; self.left = 4
    def read(self, a):
        self.reads += 1
        if self.ask is None or not self.left: return self.bus      # nobody drives: the wires keep the last byte
        self.left -= 1; return self.rnd.choice((0, self.ask)) if self.left >= 2 else self.ask      # the first two bytes: it is still waking up


def run(entry, frames=3, busy=0.0, seed=1, esp=None, midi=None):
    rnd = random.Random(seed); e = Cpu(img); mem = {0xFFFED2: 0x0C}; old, new, other = [], [], set(); st = {'pc': 0}
    esp = esp or Esp(); live = [0]
    def rb(a):
        a &= 0xFFFFFF
        if 0x800000 <= a <= 0x800003: return esp.read(a)
        if a == 0xA00000: return 0x80 if rnd.random() < busy else 0
        if a < 0x100000: return boot[a]
        if a in mem: return mem[a]
        if 0x400000 <= a < 0x440000: return ram[a - 0x400000]
        if 0x100000 <= a < 0x1C0000: return img[a - 0x100000]
        return 0
    def wb(a, v):
        a &= 0xFFFFFF; v &= 255
        if a in (0xA00000, 0xA00001): old.append((a & 1, v)); return
        if a in (0x800000, 0x800001):
            if a == 0x800000 and v >= 0xC0: esp.write(v)
            else: new.append((a & 1, v))
            return
        if midi is not None and a == P.MW and live[0]: midi.append(mem[P.MBUF + v])
        if not 0x43E000 <= a < 0x43F010: other.add(a)
        mem[a] = v
        if midi is not None and a == P.MW: mem[P.MR] = v                                # the OS takes it out at once
    e.rb, e.wb = rb, wb; e.code_lo, e.code_hi = 0, 0x1000000          # run the ROM's code and the RAM jump for real
    if entry:                                                  # the stub as the OS start calls it: registers and stack must come back
        e.er[:7] = [0x11111111 * (i + 1) for i in range(7)]; keep = list(e.er[:7]); e.stubs[P.OLD] = lambda e: None
        e.call(P.AT + 8); e.stubs.clear(); assert e.er[:7] == keep, 'stub changed registers'
        assert e.rl(P.VEC) == 0x5A000000 | P.ISR, hex(e.rl(P.VEC)); assert mem[0xFFFED2] == 0x0F, 'wait states'
    else: e.wl(P.VEC, 0x5A009C58)
    e.wl(P.STATE, 0x9CC4); e.wb(P.ROW, 0xFE); e.wl(0x401EB8, 0x40187A); e.wl(P.MCB, 0xBBF2); e.wl(P.MCB_RT, 0xBBF2); e.wb(P.MRT, 0xFF); e.wb(P.MW, 0xF0); e.wb(P.MR, 0xF0); e.exr = 4; live[0] = 1; other.clear(); n = steps = worst = 0
    while len(old) < frames * 34 * 25:
        e.er[:7] = [0x01020304 * (i + 1) for i in range(7)]; keep = list(e.er[:7]); e.er[7] = 0x43F000; e.pc = P.VEC; n += 1
        for k in range(900):
            if e.rw(e.pc) == 0x5670: break
            e.step(); steps += 1
        else: raise SystemExit('no rte')
        assert e.er[7] == 0x43F000 and e.er[:7] == keep, 'interrupt changed registers'; assert e.exr == 4, 'interrupt mask'; worst = max(worst, k)
    return old, new, other, steps / n, worst, n


for busy in (0, .3):
    o0, n0, w0, s0, x0, i0 = run(False, busy=busy); o1, n1, w1, s1, x1, i1 = run(True, busy=busy)
    assert not n0 and o0 == o1, 'old LCD gets something else'; assert n1 == o1, 'ESP gets something else'; assert w0 == w1, 'writes elsewhere'
    print('busy %d%%: %d bytes to the old LCD unchanged, the same %d to the ESP, no other writes. Instructions per interrupt %.1f -> %.1f (most %d -> %d)' % (busy * 100, len(o1), len(n1), s0, s1, x0, x1))
fr = bytearray(34 * 24); row = x = 0
for d, v in n1:
    if not d:
        if v & 0xC0 == 0x80: row = v & 63
        elif v == 0x20: x = 0
        else: raise SystemExit('command %02X' % v)
    else: fr[row * 24 + x] = v; x += 1
want = ram[0x187A:0x187A + 816]; print('picture out of the ESP bytes = LCD RAM:', all(fr[r * 24 + c] == want[r * 24 + c] for r in range(34) for c in range(23)))
want = bytes(random.Random(5).randrange(256) for _ in range(600))
for miss in (0, .05, .3):
    got = []; p = Esp(want, miss); o2, n2, *_ = run(True, frames=40, esp=p, midi=got)
    n = len(got); assert bytes(got) == want[:n] and n + 1 >= 600 - len(p.q), 'MIDI bytes wrong at %d' % next((i for i in range(n) if got[i] != want[i]), n)
    print('MIDI in with %d%% of the questions unheard: %d bytes in %d pictures, all right, none twice' % (miss * 100, n, 40)); assert n2 == o2, 'picture hurt'
