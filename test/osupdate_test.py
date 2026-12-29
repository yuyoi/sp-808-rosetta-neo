"""The ESP's sender (osupdate.h) against the reference receiver of tools/wu_pack.py, with lost and spoilt blocks, NO, a wrong base, a power cut. Needs two of the user's own OS files.
python -I test/osupdate_test.py osupdate_test.exe running.PRG new.PRG <folder of wu_pack.py>"""
import concurrent.futures, os, random, subprocess, sys, tempfile, zlib
sys.path.insert(0, sys.argv[4]); import wu_pack as W
a, b = W.image(sys.argv[2]), W.image(sys.argv[3]); fs = W.frames(a, b); PIC = 43      # ms a picture


def play(frames=fs, flash=a, yes=True, ask=4000, lose=0.0, spoil=0.0, seed=1, cut=None, deaf=False, stale=0, busy=False, wait=0, slow=4000, rate=350, quick=False, auto=0, stop=None, bad=0, nosave=False):
    tmp = os.path.join(tempfile.mkdtemp(), 't.wup'); open(tmp, 'wb').write(b''.join(frames)); p = subprocess.Popen([sys.argv[1], tmp], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True); ok = p.stdout.readline().split()
    assert ok == ['1', str(len(frames))], ok; assert p.stdout.readline().split() == ['0', '0', '0'], 'a damaged file was taken'
    def put(s): p.stdin.write(s + '\n'); p.stdin.flush()
    def ask_(s): put(s); return p.stdout.readline().strip()
    say = set(); r = random.Random(seed); u = W.Unit(flash, yes); t = 0; q = bytearray(); count = 0; phase = None; until = 0; seen = set()
    if stale: u.st, u.err = W.STOPPED, stale
    def shown():                                              # the steps that take time on the real unit
        if phase == 'check': return bytes((1, 0)) + u.status()[2:]
        if phase == 'ask': return bytes((2, 0)) + (max(1, -(-(until - t) // 1000)) if auto else 0).to_bytes(2, 'big') + u.status()[4:]
        if phase == 'verify': return bytes((4, 0)) + u.status()[2:]
        if phase in ('flash', 'up', 'off'): return None
        if auto and u.st == W.RECV and t < late: return bytes((3, 0, 0, auto)) + u.status()[4:]      # the seconds are still there for a moment
        return u.status()
    late = 0; put('G 0'); pend = 0.0
    while t < 400000:
        t += PIC
        if phase and t >= until:
            if phase == 'check': phase, until = ('ask', t + ask) if u.st == W.RECV or u.err == W.E_NO else (None, 0)
            elif phase == 'ask':
                phase = None; late = t + 200
                if nosave: u.st, u.err = W.STOPPED, 9
            elif phase == 'verify': phase, until = 'flash', t + 25000
            elif phase == 'flash': phase, until = 'up', t + 10 ** 9; u.st = 0
        if cut and t > cut and phase != 'off': phase, until = 'off', 10 ** 9; u.st = 0
        # bytes into the unit
        pend = min(pend + rate * PIC / 1000, 60) if q else 0
        while q and pend >= 1 and phase != 'flash':
            x = q.pop(0); pend -= 1; w = u.st
            if deaf or busy or phase: continue
            u.byte(x)
            if u.st != w and x == 0xF7:
                if w in (0, 0x80): phase, until = 'check', t + slow
                elif u.st == W.WRITE: phase, until = ('flash', t + 25000) if quick else ('verify', t + 500)
        if busy and not q and u.st == 0 and t > 1000: u.st, u.err = W.STOPPED, W.E_BUSY
        # the snapshots: every second picture
        if t // PIC % 2 == 0 and phase != 'flash':
            count = (count + 1) % 16; k = count >> 1 if count & 1 else 0; s = None if phase in ('up', 'off') else shown()
            if s and s[0] and k | count & 1: k = 2 if count == 15 else 1; m = bytes((k, 0xE0)) + s[6 * k - 6:6 * k]
            else: m = bytes((k, t * 7 & 255)) + bytes(r.randrange(256) for _ in range(6))
            put('S %s %d' % (m.hex(), t))
        if stop and t >= stop: put('Q'); stop = None
        x = ask_('N %d %d' % (not q, t))
        if x == 'F07D081000040000105CF7' and u.st in (W.ASK, W.RECV):
            if bad: bad -= 1; x = '-'                             # this one gets lost
            else: phase = None                                   # the question hears it too
        if x != '-':
            d = bytearray.fromhex(x)
            if r.random() < spoil: d[r.randrange(len(d))] ^= 1 << r.randrange(7)
            if r.random() < lose: del d[r.randrange(len(d))]
            q += d
        s = ask_('T').split(' ', 6); seen.add(int(s[0])); say.add(s[6])
        if int(s[0]) >= 6:
            if wait <= 0: break
            wait -= PIC
    p.stdin.close(); p.wait(); return int(s[0]), int(s[1]), int(s[3]), s[4], s[6], u, t / 1000, seen, say


def cases():                                                  # name, what play() gets, what must come out; they run side by side
    yield 'the new image arrives, nothing sent twice: %d blocks' % len(fs), {}, lambda R: R[0] == 6 and R[5].written == b and R[2] == 0 and R[7] == {1, 2, 3, 4, 5, 6}
    for sd in range(4): yield 'one block in four damaged: it arrives', dict(lose=.15, spoil=.15, seed=sd), lambda R: R[0] == 6 and R[5].written == b
    yield 'NO on the unit', dict(yes=False), lambda R: R[:2] == (7, 2) and not R[5].written
    yield 'wrong base, and it says which one runs', dict(flash=b, wait=1500), lambda R: R[:2] == (7, 1) and R[3] == '%08X' % zlib.crc32(b)
    yield 'an OS without the receiver', dict(deaf=True), lambda R: R[:2] == (7, 20)
    yield 'busy', dict(busy=True), lambda R: R[:2] == (7, 7)
    yield 'an old error from the try before does not matter', dict(stale=3), lambda R: R[0] == 6 and R[5].written == b
    yield 'the check and the start of the writing go by unseen', dict(quick=True), lambda R: R[0] == 6 and R[5].written == b
    yield 'AUTO: it counts down and goes on, the seconds are no block number', dict(auto=7, ask=10000), lambda R: R[0] == 6 and R[5].written == b and R[2] == 0 and any('by itself' in x for x in R[8])
    yield 'stopped at the question: the unit hears it', dict(ask=60000, stop=9000, wait=1500), lambda R: R[:2] == (7, 23) and R[5].st == W.STOPPED and R[5].err == W.E_ABORT and not R[5].written
    yield 'stopped while it sends: the unit hears it', dict(rate=150, stop=12000, wait=4000), lambda R: R[:2] == (7, 23) and R[5].st == W.STOPPED and R[5].err == W.E_ABORT and not R[5].written
    yield 'the first three stops get lost', dict(ask=60000, stop=9000, wait=6000, bad=3), lambda R: R[:2] == (7, 23) and R[5].st == W.STOPPED and R[5].err == W.E_ABORT
    yield 'AUTO and the song can not be saved', dict(auto=7, ask=10000, nosave=True), lambda R: R[:2] == (7, 9) and 'could not be saved' in R[4] and not R[5].written
    yield 'power cut while it sends', dict(rate=20, cut=10500), lambda R: R[:2] == (7, 22) and not R[5].written
    w = bytearray(b); w[0x50000] ^= 1; ws = W.frames(a, bytes(w)); ws[0] = fs[0]
    if len(ws) == len(fs): yield 'one wrong bit in the image', dict(frames=ws), lambda R: R[:2] == (7, 5) and not R[5].written
    yield 'slow line (150 bytes/s) and a late YES: nothing sent twice', dict(rate=150, ask=20000), lambda R: R[0] == 6 and R[2] == 0


bad = 0
with concurrent.futures.ThreadPoolExecutor(4) as pool:
    for (name, k, good), f in [(c, pool.submit(play, **c[1])) for c in cases()]:
        R = f.result(); ok = good(R); bad += not ok; print('OK  ' if ok else 'FAIL', '%s | %s, %d sent again, %.0f s' % (name, R[4], R[2], R[6]), flush=True)
print('ALL OK' if not bad else '%d FAILED' % bad); sys.exit(bad != 0)
