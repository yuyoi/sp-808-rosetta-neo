"""os_patch.py on the PC: OS start-up stub, then the LCD interrupt alone over a real home screen. Needs the user's own Roland files.
python -I os/test_os_patch.py raw_patched.bin BOOTROM.BIN ram.pkl"""
import os, pickle, random, sys
H = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [H, os.path.join(H, '..', 'tools')]
import h8emu, os_patch as P
img, boot, ram = open(sys.argv[1], 'rb').read(), open(sys.argv[2], 'rb').read(), pickle.load(open(sys.argv[3], 'rb'))
ram = bytearray(ram); ram[0x3F000:0x3F030] = bytes(range(0x51, 0x81))         # a stack with something on it
for i, at in enumerate(P.DISK): ram[at - 0x400000] = 0xB1 + 7 * i               # and a state of the disk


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


GONE = [0]                                                     # 1 = no drive
REG = dict(zip(P.REGS, (0x80, 0x01, 0x02, 0x14, 0xEB))); odd = []      # the drive's registers, and who else is read


def run(entry, frames=3, busy=0.0, seed=1, esp=None, midi=None, win=0):
    rnd = random.Random(seed); e = Cpu(img); mem = {0xFFFED2: 0x0C}; old, new, other = [], [], set(); st = {'pc': 0}
    esp = esp or Esp(); live = [0]
    def rb(a):
        a &= 0xFFFFFF
        if 0x800000 <= a <= 0x800003: return esp.read(a)
        if a == 0xA00000: return 0x80 if rnd.random() < busy else 0
        if 0x600000 <= a < 0x700000: (a in REG and GONE[0]) or odd.append(a); return REG.get(a, 0)
        if a == P.DRIVE and GONE[0]: return 0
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
            elif a == 0x800000 and 0x40 <= v < 0x80: stats.append((len(new), v)); esp.write(v)
            else: new.append((a & 1, v))
            return
        if midi is not None and a == P.MW and live[0]: midi.append(mem[P.MBUF + v])
        if not 0x43E000 <= a < 0x43F010 and a != P.TURN and not P.SNAP <= a < P.SNAP + 9: other.add(a)
        mem[a] = v
        if midi is not None and a == P.MW: mem[P.MR] = v                                # the OS takes it out at once
    e.rb, e.wb = rb, wb; e.code_lo, e.code_hi = 0, 0x1000000          # run the ROM's code and the RAM jump for real
    if entry:                                                  # the stub as the OS start calls it: registers and stack must come back
        e.er[:7] = [0x11111111 * (i + 1) for i in range(7)]; keep = list(e.er[:7]); e.stubs[P.OLD] = lambda e: None
        e.call(P.AT + 8); e.stubs.clear(); assert e.er[:7] == keep, 'stub changed registers'
        assert e.rl(P.VEC) == 0x5A000000 | P.ISR, hex(e.rl(P.VEC)); assert mem[0xFFFED2] == 0x0F, 'wait states'
        assert e.rl(P.WIN) == 0, 'window'; e.wl(P.WIN, win)
    else: e.wl(P.VEC, 0x5A009C58)
    e.wl(P.STATE, 0x9CC4); e.wb(P.ROW, 0xFE); e.wl(0x401EB8, 0x40187A); e.wl(P.MCB, 0xBBF2); e.wl(P.MCB_RT, 0xBBF2); e.wb(P.MRT, 0xFF); e.wb(P.MW, 0xF0); e.wb(P.MR, 0xF0); e.exr = 4; live[0] = 1; other.clear(); n = steps = worst = 0
    global stats; stats = []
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
n1 = run(True, frames=36)[1]
# live values: put them together as the ESP does, from the two halves and the row command that follows
seen, snaps, rows, k = {}, [], [n for n in range(len(n1)) if n1[n][0] == 0 and n1[n][1] & 0xC0 == 0x80], 0
for (i, hi), (j, lo) in zip(stats[::2], stats[1::2]):
    assert i == j and hi & 0x50 == 0x40 and lo & 0x50 == 0x50 and (hi ^ lo) & 0x20 == 0, 'halves'
    r = next((n for n in rows if n >= i), None)
    if r is not None and hi & 0x20 and n1[r][1] & 63 < 8:
        if n1[r][1] & 63 == 0: snaps.append([])
        if snaps: snaps[-1].append((hi & 15) << 4 | lo & 15)
    if r is not None: seen.setdefault((n1[r][1] & 63) + (34 if hi & 0x20 else 0), set()).add((hi & 15) << 4 | lo & 15)
real = lambda n: 0xFF if P.STATUS[n][0] == 'loop_mute' and b'\x43\xD0\x25' not in img[:P.AT - P.BASE] else ram[P.STATUS[n][1] - 0x400000]
wrong = [(n, P.STATUS[n][0], seen.get(n), real(n)) for n in range(68) if not 34 <= n < 42 and seen.get(n) != {real(n)}]
print('live values: %d of 68 seen, wrong %s' % (len(seen), wrong[:6])); assert not wrong
at = lambda a: ram[a - 0x400000]; assert len(set(ram[0x3F000:0x3F030])) > 40; snaps = [s for s in snaps if len(s) == 8]
for s in snaps: assert s[2:] == ([at(d) for d in P.DISK] if s[0] & 7 == 7 else [at(0x43F000 + (s[0] & 7) * 6 + i) for i in range(6)]) and s[1] == at(0x401861) and s[0] >> 3 == at(0x421D8B) & 1 | (at(0x410361) & 1) << 1 | (at(0x411B65) & 7) << 2, s
print('snapshots of the main program: %d, all right, places %s' % (len(snaps), sorted({s[0] & 7 for s in snaps}))); assert {s[0] & 7 for s in snaps} == set(range(8))
def shots(**k):                                                # only the snapshots of one more run
    n1 = run(True, frames=36, **k)[1]; out = []; rows = [n for n in range(len(n1)) if n1[n][0] == 0 and n1[n][1] & 0xC0 == 0x80]
    for (i, hi), (j, lo) in zip(stats[::2], stats[1::2]):
        r = next((n for n in rows if n >= i), None)
        if r is not None and hi & 0x20 and n1[r][1] & 63 < 8:
            if n1[r][1] & 63 == 0: out.append([])
            if out: out[-1].append((hi & 15) << 4 | lo & 15)
    return [s for s in out if len(s) == 8]
for GONE[0] in (0, 1):
    for win in (0, 0x426CBE, 0x43C180, 0x100004, 0x5EFFF0, 0x0FFFF0, 0x5F0000, 0x600000):
        ok = 0x100000 <= win < 0x5F0000; mem = lambda a: img[a - 0x100000] if 0x100000 <= a < 0x1C0000 else ram[a - 0x400000] if 0x400000 <= a < 0x440000 else 0; S = shots(win=win)
        for s in S:
            k = s[0] & 7
            if k == 7: want7 = [0 if GONE[0] and d == P.DRIVE else at(d) for d in P.DISK]
            elif k == 6 and GONE[0]: want7 = [REG[r] for r in P.REGS] + [0xD7]
            elif k and ok: want7 = [mem(win + 6 * (k - 1) + i) for i in range(6)]; assert s[1] == win & 255
            else: want7 = [at(0x43F000 + k * 6 + i) for i in range(6)]
            assert s[2:] == want7, (hex(win), GONE[0], s, want7)
        assert {s[0] & 7 for s in S} == set(range(8))
print('window and drive registers: right with and without a drive; a window outside flash and RAM is ignored; other registers read: %s' % (sorted(set(map(hex, odd))) or 'none')); assert not odd; GONE[0] = 0
keep = bytes(ram[0x3DFE0:0x3DFEC]); wu = bytes((3, 0, 0x12, 0x34, 0xA1, 0xA2, 0xA3, 0xA4, 0, 5, 6, 7)); ram[0x3DFE0:0x3DFEC] = wu      # an update without the card is running
S = shots(); ks = [s[0] & 7 for s in S]; assert set(ks) == {0, 1, 2} and all(a == 0 or b == 0 for a, b in zip(ks, ks[1:])) and ks.count(1) >= 6
for s in S: k = s[0] & 7; assert s[2:] == (list(wu[6 * k - 6:6 * k]) if k else [at(0x43F000 + i) for i in range(6)]) and (not k or s[1] == 0xE0), s
assert {s[0] & 7 for s in shots(win=0x43C180)} == set(range(8)); ram[0x3DFE0:0x3DFEC] = keep
print('status of an update without the card: right, every other snapshot; the memory window comes first')
want = bytes(random.Random(5).randrange(256) for _ in range(600))
for miss in (0, .05, .3):
    got = []; p = Esp(want, miss); o2, n2, *_ = run(True, frames=40, esp=p, midi=got)
    n = len(got); assert bytes(got) == want[:n] and n + 1 >= 600 - len(p.q), 'MIDI bytes wrong at %d' % next((i for i in range(n) if got[i] != want[i]), n)
    print('MIDI in with %d%% of the questions unheard: %d bytes in %d pictures, all right, none twice' % (miss * 100, n, 40)); assert n2 == o2, 'picture hurt'
