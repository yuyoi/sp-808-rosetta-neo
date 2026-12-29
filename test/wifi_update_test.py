"""An OS update over Wi-Fi from end to end in the emulator: the ESP's real sender (osupdate.h) -> the slot -> our LCD interrupt -> the boot ROM's MIDI queue -> the receiver in the OS ->
Roland's flash routine -> restart. The LCD interrupt runs all the time, the status comes back through it. The flash cannot be read while it is written, code in it then = crash.
python -I test/wifi_update_test.py osupdate_test.exe patched_raw.bin BOOTROM.BIN ram.pkl <tools folder with test_wu.py> [miss] [new_raw.bin]      (miss = part of the questions the ESP does not hear)
AUTO=1 in the environment: LAB > UPDATE is on AUTO (v2.23 on) and nobody presses anything, the song's save works; AUTO=bad: it fails, then nothing may be written"""
import os, pickle, random, subprocess, sys, tempfile, zlib
H = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [sys.argv[5], os.path.join(H, '..', 'os')]
import h8emu, test_wu as T, wu_os as wu, wu_pack as wp, os_patch as P
AUTO = os.environ.get('AUTO', ''); bm = T.bm; old = open(sys.argv[2], 'rb').read()[:wp.SIZE]; boot = open(sys.argv[3], 'rb').read(); ram0 = pickle.load(open(sys.argv[4], 'rb')); MISS = float(sys.argv[6]) if len(sys.argv) > 6 else 0.0
new_file = sys.argv[7] if len(sys.argv) > 7 else None      # a real update instead of a made-up one
w = bytearray(old); rn = random.Random(1); w[0x70000:0x74000] = w[0x70006:0x74006]
for i in range(8): w[0x30000 + i * 700:0x30000 + i * 700 + 60] = rn.randbytes(60)
new = open(new_file, 'rb').read()[:wp.SIZE] if new_file else bytes(w); fs = wp.frames(old, new); tmp = os.path.join(tempfile.mkdtemp(), 't.wup'); open(tmp, 'wb').write(b''.join(fs)); L = wu.code(T.Rig.x())[1]
esp = subprocess.Popen([sys.argv[1], tmp], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True); assert esp.stdout.readline().split()[0] == '1'; esp.stdout.readline()
def tell(s): esp.stdin.write(s + '\n'); esp.stdin.flush()
def ask(s): tell(s); return esp.stdout.readline().strip()


class Restart(Exception): pass
class U(h8emu.Emu):
    def __init__(s):
        super().__init__(old); s.ram[:0x40000] = ram0[:0x40000]; s.fl = bytearray(old) + b'\xff' * 0x40000; s.mode, s.busy, s.last, s.latch = 'read', 0, None, 0; s.code_lo, s.code_hi = 0, 0x1000000
        s.q = []; s.seq = 0; s.a = None; s.left = 0; s.rnd = random.Random(4); s.half = None; s.vals = {}; s.pics = 0; s.held = 0; s.n = s.irqs = 0; s.inside = False; s.states = []; s.taken = 0
    def rb(s, a):
        a &= 0xFFFFFF
        if 0x100000 <= a < 0x200000:
            if s.mode == 'read': return s.fl[a - 0x100000]
            if a & 1 and s.busy: s.busy -= 1; return 0
            return 0x80 if a & 1 else 0
        if a < 0x100000: return boot[a]
        if 0x400000 <= a < 0x800000: return s.ram[a - 0x400000] if a - 0x400000 < len(s.ram) else 0
        if 0x800000 <= a < 0x800004:
            if s.a is None or not s.left: return 0x55
            s.left -= 1; return s.rnd.choice((0, s.a)) if s.left >= 2 else s.a
        if a == 0xA00000: return 0
        if a == wu.KEYS and AUTO: return 0
        if a == wu.KEYS: s.held += 1; return 8 if s.ram[wp.STATUS - 0x400000] == wp.ASK and s.held > 400 else 0      # YES on the unit
        if a == wu.SSR: return 0x84
        return s.onchip[a - 0xFFF000] if a >= 0xFFF000 else 0
    def wb(s, a, v):
        a &= 0xFFFFFF; v &= 255
        if 0x100000 <= a < 0x200000:
            if a & 1: s.cmd(a - 1, s.latch << 8 | v)
            else: s.latch = v
        elif 0x400000 <= a < 0x400000 + len(s.ram): s.ram[a - 0x400000] = v
        elif a == 0x800000: s.slot(v)
        elif a >= 0xFFF000: s.onchip[a - 0xFFF000] = v
    def slot(s, v):                                            # the ESP: tap.h and status.h
        if v >= 0xC0:
            s.a = None
            if s.rnd.random() < MISS: return
            if v == 0xC3:
                if s.q: s.q.pop(0); s.seq ^= 1; s.taken += 1
            elif s.q: b = s.q[0]; s.a = {0xC0: 0xA4 | s.seq, 0xC1: b, 0xC2: b ^ 255}[v]; s.left = 4
        elif v & 0xD0 == 0x40: s.half = v
        elif v & 0xD0 == 0x50 and s.half is not None and (s.half ^ v) & 0x20 == 0: s.half = s.half << 8 | v
        elif v & 0xC0 == 0x80:
            r = v & 63; h = s.half; s.half = None
            if r == 0: s.pics += 1; s.esp()
            if h and h > 255 and h & 0x20 and r < 8:
                s.vals[r] = (h >> 8 & 15) << 4 | h & 15
                if r == 7 and len(s.vals) == 8: tell('S %s %d' % (bytes(s.vals[i] for i in range(8)).hex(), s.pics * 43)); s.vals = {}
    def esp(s):
        x = ask('N %d %d' % (not s.q, s.pics * 43))
        if x != '-': s.q += bytes.fromhex(x)
    def cmd(s, a, v):                                          # as the flash chip
        o = a - 0x100000
        if s.last == 'w': s.fl[o] &= v >> 8; s.fl[o + 1] &= v & 255; s.last = None; s.mode = 'status'; s.busy = 1
        elif s.last == 'e' and v == 0xD0: o &= ~0xFFFF; s.fl[o:o + 0x10000] = b'\xff' * 0x10000; s.last = None; s.mode = 'status'; s.busy = 300
        elif v == 0xFF: s.mode, s.last = 'read', None
        elif v == 0x20: s.last = 'e'
        elif v in (0x40, 0x10): s.last = 'w'
        elif v == 0x50: s.last = None
    def step(s):
        pc = s.pc
        if pc == 0x8DF6: raise Restart
        if pc == 0x946C: s.pc = s.pop32() & 0xFFFFFF; return   # a plain wait
        if pc < 0x100000 and boot[pc:pc + 4] == b'\x7B\xD4\x59\x8F':      # eepmov.w
            while s.er[4] & 0xFFFF: s.wb(s.er[6], s.rb(s.er[5])); s.er[5] += 1; s.er[6] += 1; s.er[4] -= 1
            s.pc += 4; return
        if 0x100000 <= pc < 0x200000 and s.mode != 'read': raise RuntimeError('CRASH: code at %06X while the flash is busy' % pc)
        op, x = s.rb(pc), s.rb(pc + 1)
        if op == 2 and x >> 4 == 1: s.s8(x & 15, s.exr); s.pc += 2
        elif op == 3 and x >> 4 == 1: s.exr = s.g8(x & 15); s.pc += 2
        else: super().step()
        s.steps = 0
        if s.inside: return
        s.n += 1
        if s.n % 400 == 0:
            s.wl(bm.TICK_MS, (s.rl(bm.TICK_MS) + 1) & 0xFFFFFFFF); st = s.ram[wp.STATUS - 0x400000]
            if s.states[-1:] != [st]: s.states.append(st)
        if s.n % (60 if s.mode == 'read' else 1500) == 0: s.lcd()
    def lcd(s):
        s.inside = True; s.irqs += 1; k, h = (list(s.er), s.pc, s.ccr(), s.exr), dict(s.stubs); s.stubs.clear(); s.er[7] -= 64; s.pc = P.VEC; c = 0
        while s.rw(s.pc) != 0x5670:
            s.step(); c += 1
            if c > 5000: raise RuntimeError('the interrupt never ends')
        s.er[:] = k[0]; s.pc = k[1]; c = k[2]; s.C, s.V, s.Z, s.N = c & 1, c >> 1 & 1, c >> 2 & 1, c >> 3 & 1; s.exr = k[3]; s.stubs.update(h); s.inside = False


u = U()
def crc(e): a = e.er[2]; e.er[0] = zlib.crc32(bytes(e.fl[:wp.SIZE]) if a == wu.FLASH else bytes(e.ram[a - 0x400000:a - 0x400000 + wp.SIZE])); e.er[1] = 0xBADC0DE1
def copy(e):
    a, n, d = e.er[0], e.er[5], e.er[6]
    for i in range(n): e.ram[d - 0x400000 + i] = e.fl[a - 0x100000 + i] if a < 0x400000 else e.ram[a - 0x400000 + i]
    e.er[6] = d + n; e.er[5] = 0
u.stubs[L['crc32']] = crc; u.stubs[L['copy']] = copy
for a, v in wu.INIT: u.wb(a, v)
for a in (0x4017EE, 0x4017EF, 0x401F33, bm.MSTATE, bm.LRUN, bm.KACTIVE, bm.DISK_STATE, 0x401000, P.WIN, P.WIN + 1, P.WIN + 2, P.WIN + 3, P.SEQ): u.wb(a, 0)
i = old.find(b'\x7A\x00\x5A', P.AT - P.BASE); u.wl(P.VEC, int.from_bytes(old[i + 2:i + 6], 'big')); u.wl(P.STATE, 0x9CC4); u.wb(P.ROW, 0xFE); u.wl(0x401EB8, 0x40187A); u.exr = 0
u.ww(0x40F446, int(os.environ.get('VOLUME', '0C7E'), 16))      # the volume as on a real unit with its disk in; 0 = no disk
u.wb(wu.TRANSPORT, 2); u.ww(bm.CUR_SCREEN, bm.SCREEN); u.wb(bm.PAGE, bm.P_HOME); tell('G 0'); why = 'still going'; saves = []
if AUTO:
    u.wb(wu.AUTO, 1); u.wb(bm.DISK_STATE, 2); u.wb(wu.SONG, 0x80); u.stubs[wu.SAVE] = lambda e: saves.append(e.er[0] & 0xFFFF)
    u.stubs[wu.DISK_DONE] = lambda e: (e.wb(0x401000, 0), e.ww(wu.DISK_ERR, 0x5301 if AUTO == 'bad' else 0))
try:
    while u.n < 60_000_000:
        u.call(L['midi'], limit=10 ** 9)
        if u.rb(wu.RDY): u.call(wu.BASE, limit=10 ** 9)
        if u.ram[wp.STATUS - 0x400000] == 0x80: why = 'stopped, error %d' % u.ram[wp.STATUS - 0x400000 + 1]; break
        for _ in range(40): u.wl(bm.TICK_MS, u.rl(bm.TICK_MS)); u.lcd()                    # the rest of the main loop
except Restart: why = 'restart'
except RuntimeError as x: why = str(x)
for _ in range(12000 if AUTO == 'bad' else 0): u.lcd()
s = ask('T').split(' ', 6); same = bytes(u.fl[:wp.SIZE]) == new
print('%s | flash = new file: %s | %d blocks, %d bytes, %d sent again | states %s | %d pictures, %d LCD interrupts, %.1f M steps | the ESP says: %s, running image %s' % (why, same, len(fs), u.taken, int(s[3]), u.states, u.pics, u.irqs, u.n / 1e6, s[6], s[3 + 1]))
if AUTO == 'bad': ok = why == 'stopped, error 9' and saves == [1] and bytes(u.fl[:wp.SIZE]) == old and s[:2] == ['7', '9']; print('AUTO, the song can not be saved, saves', saves, 'OK' if ok else 'FAILED'); sys.exit(not ok)
if AUTO: print('AUTO, nobody pressed anything, the song saved with its changes:', saves == [1]); assert saves == [1]
esp.stdin.close(); ok = why == 'restart' and same and int(s[0]) in (4, 5) and (s[4] == '%08X' % zlib.crc32(old) or s[4] == '00000000' and u.pics < 32)      # its second half comes once in 32 pictures: a tiny update can be over before
print('OK' if ok else 'FAILED'); sys.exit(not ok)
