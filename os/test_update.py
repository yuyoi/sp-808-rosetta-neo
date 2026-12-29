"""The OS updates itself while the LCD interrupt keeps running, in the emulator with a model of the flash: not readable while it erases or writes.
usage: python -I test_update.py running.bin new.bin BOOTROM.BIN ram.pkl     (raw images without the 8 byte header; ram.pkl = RAM of a booted unit)"""
import os, pickle, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import h8emu
run, new, boot = (open(p, 'rb').read() for p in sys.argv[1:4]); ram0 = pickle.load(open(sys.argv[4], 'rb'))


class Crash(Exception): pass


class Unit(h8emu.Emu):
    def __init__(self):
        super().__init__(run); self.fl = bytearray(run) + bytearray(b'\xff' * 0x40000); self.mode = 'read'; self.busy = 0; self.mem = {}; self.latch = 0; self.last = None
        self.rb, self.wb = self.r, self.w; self.code_lo, self.code_hi = 0, 0x1000000
    def r(self, a):
        a &= 0xFFFFFF
        if 0x100000 <= a < 0x200000:
            if self.mode == 'read': return self.fl[a - 0x100000]
            if a & 1:
                if self.busy: self.busy -= 1; return 0
                return 0x80                                                     # status: ready
            return 0
        if 0x440000 <= a < 0x500000: return new[a - 0x440000]
        if a in self.mem: return self.mem[a]
        if a < 0x100000: return boot[a]
        if 0x400000 <= a < 0x440000: return ram0[a - 0x400000]
        return 0
    def w(self, a, v):
        a &= 0xFFFFFF; v &= 255
        if not 0x100000 <= a < 0x200000: self.mem[a] = v; return
        if not a & 1: self.latch = v; return
        o = (a & ~1) - 0x100000
        if self.mode == 'word': self.fl[o] = self.latch; self.fl[o + 1] = v; self.mode = 'status'; self.busy = 2; return
        if v == 0x40: self.mode = 'word'
        elif v == 0xD0: self.fl[o & ~0xFFFF:(o & ~0xFFFF) + 0x10000] = b'\xff' * 0x10000; self.mode = 'status'; self.busy = 3000
        elif v == 0xFF: self.mode = 'read'
        else: self.mode = 'status'
    def step(self):
        if 0x100000 <= self.pc < 0x200000 and self.mode != 'read': raise Crash('code at %06X while the flash is busy' % self.pc)
        if self.pc < 0x100000 and boot[self.pc:self.pc + 4] == b'\x7B\xD4\x59\x8F':           # eepmov.w, not in h8emu
            while self.er[4] & 0xFFFF: self.w(self.er[6], self.r(self.er[5])); self.er[5] += 1; self.er[6] += 1; self.er[4] -= 1
            self.pc += 4; return
        super().step()


u = Unit(); u.er[7] = 0x43F800; u.exr = 0; n = irq = 0
wr = lambda a, v: [u.w(a + i, v >> 24 - 8 * i & 255) for i in range(4)]
has = run[0xBF800:0xBF807] == b'COLOUR '; i = run.find(b'\x7A\x00\x5A', 0xBF800); wr(0x400100, int.from_bytes(run[i + 2:i + 6], 'big') if has else 0x5A009C58)      # as `start` left it: our interrupt runs until the update takes it away; wr(0x401EAE, 0x9CC4); u.w(0x401EB6, 0xFE); wr(0x401EB8, 0x40187A)
u.pc = int(sys.argv[5], 16) if len(sys.argv) > 5 else 0x1486C2                   # another place that starts the flash write
try:
    while True:
        if u.pc == 0x8DF6: print('restart reached: flash = new file:', bytes(u.fl[:len(new)]) == new, '| LCD interrupts during it:', irq); break
        if u.pc == 0x96F6: print('Roland says: write error'); break
        u.step(); n += 1
        if u.pc == 0x946C: u.pc = u.rl(u.er[7]) & 0xFFFFFF; u.er[7] += 4         # a plain wait: skip it
        if n % 1500 == 0:
            keep = list(u.er), u.pc, u.ccr(); u.er[7] -= 64; u.pc = 0x400100; irq += 1; k = 0
            while u.rw(u.pc) != 0x5670:
                u.step(); k += 1
                if k > 5000: raise Crash('the interrupt never ends')
            u.er[:] = keep[0]; u.pc = keep[1]; c = keep[2]; u.C, u.V, u.Z, u.N = c & 1, c >> 1 & 1, c >> 2 & 1, c >> 3 & 1
        if n > 9_000_000: print('too long, at %06X' % u.pc); break
except (Crash, RuntimeError) as x:
    b = [i for i in range(12) if u.fl[i << 16:(i << 16) + 64] == b'\xff' * 64]; print('CRASH after %d steps: %s | 64 KB blocks already erased: %s' % (n, x, b)); sys.exit(1)
