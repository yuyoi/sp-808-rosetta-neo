"""Adds the colour screen output to a finished Rosetta OS file (built on Roland 1.05): every byte that goes to the old LCD (0xA00000 / 0xA00001)
also goes to the option slot (CS4, 0x800000 / 0x800001), where the ESP32 listens. The old LCD keeps working as before.
NOT for a unit with Roland's SP808-OP1 (SCSI) board: its chip sits at the same address and would get the picture as commands.

    python -I os/os_patch.py SP808.PRG out/SP808.PRG      (a raw 768 KB image works too; --auto: see AUTO below)

How: the boot ROM's LCD interrupt runs through a jump in RAM (0x400100 -> 0x9C58). One call at the OS start is led over our `start`, which points
that jump to our `isr`. That one repeats the ROM's own busy test, sends the byte the ROM is about to send, then goes on in the ROM's code.

Back into the SP-808 (`poll`, once per LCD line, ~800 times a second): the OS writes a question to the slot and reads the answer. A read is 4 bytes in one
instruction: the first ones wake the ESP up, the last two count and must be equal. Questions: C0 = anything there? (A4 / A5 = yes, changes with every byte),
C1 = the byte, C2 = the byte inverted, C3 = got it. The byte goes into the boot ROM's MIDI queue, as if it had come in at the MIDI plug.

Live values (`stat`): in front of every line one byte of the SP-808's memory, as two commands no LCD knows: 40h + its high half, 50h + its low half, or 60h and 70h
in every second picture. Which byte it is depends on the row that follows: STATUS, 2 x 34 of them. An ESP with older firmware ignores them."""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
from h8asm import Asm
BASE, SIZE, AT, SITE, OLD = 0x100000, 0xC0000, 0x1BF800, 0x12667A, 0x126686      # SITE: jsr OLD, right after the OS cleared its RAM
ISR = AT + 8 + 48
VEC, CMD, DATA = 0x400100, 0x800000, 0x800001
SEQ = 0x400007                                                                    # RAM jump table, reset slot: nothing ever jumps there
MW, MR, MBUF, MTIME, MCB_RT, MCB, MRT = 0x4017EE, 0x4017EF, 0x4012EE, 0x4013EE, 0x401F2A, 0x401F2E, 0x401F35     # boot ROM: MIDI in
TURN = 0x400006                                                                   # also in the reset slot: which half of STATUS
SNAP = 0x43DFF0                                                                   # 9 bytes of Rosetta's spare RAM: `snap`
DISK = [0x40F446, 0x40F447, 0x401000, 0x401001, 0x40101E, 0x40101F]               # volume (word, 0 = none), running disk command, drive there, last error (word)
WIN = SNAP + 10                                                                   # long: `snap` shows 36 bytes from here instead of the stack, 0 = off. Set it with four of Rosetta's POKEs
WU = 0x43DFE0                                                                     # OS update without the card (tools/wu_pack.py): 12 status bytes of its receiver. Byte 0 = 0: nothing going on
DRIVE, REGS = 0x401001, [0x60001C, 0x600004, 0x600006, 0x600008, 0x60000A]        # the drive's own registers, only read while the OS has no drive. Never 0x60000E: reading it takes an interrupt away
STATE, SRC, ROW = 0x401EAE, 0x401EAA, 0x401EB6                                   # boot ROM: next step, next byte's address, row command

STRIP, LAMP, METER = 0x426DDE, 0x427390, 0x4277FC                                 # 0x12 a channel: level +4, pan +5, AUX +7, FX +9 / a word per key row / 6 a channel
_m = [('meter%d' % i, METER + 6 * i) for i in range(8)]
STATUS = [('tempo_hi', 0x40328E), ('tempo_lo', 0x40328F), ('bank', 0x40323C), ('screen', 0x4278FD), ('page', 0x43C004), ('tile', 0x43C005), ('transport', 0x42792D), ('loop_mute', 0x43D025),
          ('loop_state', 0x43C180), ('loops', 0x43C182)] + _m + [('loop_ms_hi', 0x43C194), ('loop_ms_lo', 0x43C195)] + [('fader%d' % i, 0x426CBE + i) for i in range(4)] \
    + [('level%d' % g, STRIP + 0x12 * g + 4) for g in range(4)] + [('main', STRIP + 0x6C + 4)] + [('pan%d' % g, STRIP + 0x12 * g + 5) for g in range(4)] + [('balance', STRIP + 0x6C + 5)] \
    + [('snap%d' % i, SNAP + i) for i in range(8)] + [('fx%d' % g, STRIP + 0x12 * g + 9) for g in range(4)] + [('aux%d' % g, STRIP + 0x12 * g + 7) for g in range(4)] \
    + [('lamp%X_%s' % (r, 'hl'[k]), LAMP + 2 * r + k) for r in (1, 2, 3, 5, 6, 0xC, 0xF) for k in (0, 1)] + [('loop_clock', 0x43C185)] + [('loop_pos%d' % i, 0x43C19D + i) for i in range(3)]      # position: units of 16 samples
for _i, _r in enumerate((5, 6, 0xC)): STATUS[STATUS.index(('lamp%X_h' % _r, LAMP + 2 * _r))] = ('loop_len%d' % _i, 0x43C199 + _i)      # the loop's length in the same units. No lamps in those halves


def code(mutes=True):                                                             # mutes: the looper of v2.12. Before, that byte means nothing: FFh is sent
    a = Asm(AT)
    a.raw(b'COLOUR 6')                                                           # tag, 8 bytes
    a.label('start'); a.push_l(0); a.raw(b'\x7A\x00\x5A'); a.raw(ISR.to_bytes(3, 'big'))    # mov.l #(jmp isr),er0
    a.mov_l_to_abs(0, VEC)                                                       # one instruction: no interrupt can see half of it
    a.raw(b'\x1A\x80'); a.mov_l_to_abs(0, WIN)                                   # sub.l er0,er0
    a.raw(bytes.fromhex('6A18FED27000' '6A18FED27010'))                          # WCRH bits 0-1: 3 wait states for the slot, as the LCD has (Roland: none,
    a.pop_l(0); a.jmp(OLD)                                                       # a write of ~60 ns is too short for the ESP)
    a.label('isr')
    a.raw(bytes.fromhex('7FB27260')); a.btst_abs(7, 0xA00000); a.bne('out')      # as the ROM: clear the flag, LCD busy = next time
    a.raw(bytes.fromhex('06BF' '01106DF0'))                                      # as the ROM: allow others, save er0-er1
    a.mov_l_from_abs(STATE, 0)
    a.raw(b'\xA8\x7A'); a.bne('cmd')                                             # step 0x9C7A = a picture byte
    a.mov_l_from_abs(SRC, 1); a.mov_b_ld(1, 'r1l'); a.mov_b_to_abs('r1l', DATA); a.raw(b'\x59\x00')   # jmp @er0: the ROM does the rest
    a.label('cmd'); a.mov_b_imm(0x20, 'r1l'); a.raw(b'\xA8\x24'); a.bne('col')   # step 0x9CC4 = column 0
    a.mov_b_from_abs(ROW, 'r1l')                                                 # step 0x9D24 = the row
    a.label('send'); a.mov_b_to_abs('r1l', CMD); a.raw(b'\x59\x00')
    a.label('col'); a.bsr16('poll'); a.bsr16('stat'); a.bra('send')                               # first the question: the last byte was ~45 us ago, so the ESP listens
    a.label('out'); a.raw(b'\x56\x70')
    # ---- MIDI from the ESP. Keeps every register. A higher interrupt in between: the ESP gives up after 10 us, the answer is not valid, next line again
    a.label('poll'); a.push_l(0); a.push_l(1); a.push_l(2); a.push_l(3); a.mov_b_imm(3, 'r3l')
    a.label('p_next'); a.mov_b_imm(0xC0, 'r0l'); a.bsr16('ask'); a.bne('p_end')
    a.mov_b_rr('r1l', 'r3h'); a.and_b_imm(0xFE, 'r1l'); a.cmp_b_imm(0xA4, 'r1l'); a.bne('p_end')
    a.mov_b_from_abs(SEQ, 'r0h'); a.cmp_b_rr('r3h', 'r0h'); a.beq('p_ack')       # had it already, only the 'got it' was lost
    a.mov_b_imm(0xC1, 'r0l'); a.bsr16('ask'); a.bne('p_end'); a.mov_b_rr('r1l', 'r2l')
    a.mov_b_imm(0xC2, 'r0l'); a.bsr16('ask'); a.bne('p_end'); a.raw(b'\xD9\xFF'); a.cmp_b_rr('r1l', 'r2l'); a.bne('p_end')     # xor.b #FF,r1l
    a.mov_b_to_abs('r3h', SEQ); a.bsr16('midi')
    a.label('p_ack'); a.mov_b_imm(0xC3, 'r0l'); a.mov_b_to_abs('r0l', CMD)
    for _ in range(10): a.nop()
    a.raw(b'\x1A\x0B'); a.bne('p_next')                                          # dec.b r3l: at most 3 bytes a line
    a.label('p_end'); a.pop_l(3); a.pop_l(2); a.pop_l(1); a.pop_l(0); a.rts()
    a.label('ask'); a.mov_b_to_abs('r0l', CMD)
    for _ in range(10): a.nop()                                                  # ~1 us for the ESP to get the answer ready
    a.mov_l_from_abs(CMD, 1); a.cmp_b_rr('r1h', 'r1l'); a.rts()
    # as the ROM's receive interrupt 0xBAF2 from the byte on, with the interrupts off: a real MIDI byte must not come in between
    a.label('midi'); a.push_l(3); a.raw(bytes.fromhex('020B' '04C0' '0213' '01410407'))   # stc ccr,r3l / orc #C0,ccr / stc exr,r3h / orc #7,exr
    a.raw(bytes.fromhex('1A91')); a.mov_b_from_abs(MW, 'r1l'); a.raw(b'\x0A\x09'); a.mov_b_from_abs(MR, 'r2h'); a.cmp_b_rr('r1l', 'r2h'); a.beq('m_out')   # full
    a.cmp_b_imm(0xF8, 'r2l'); a.bcs('m_norm')
    a.raw(b'\x6A\x30' + MRT.to_bytes(4, 'big') + b'\x63\xA0'); a.beq('m_out')    # btst r2l,@MRT: this clock message is not wanted
    a.mov_l_from_abs(MCB_RT, 0); a.bra('m_go')
    a.label('m_norm'); a.mov_l_from_abs(MCB, 0)
    a.label('m_go'); a.push_l(1); a.raw(b'\x5D\x00'); a.pop_l(1)                 # er0 = the time
    a.raw(b'\x78\x10\x6A\xAA' + MBUF.to_bytes(4, 'big')); a.mov_b_to_abs('r1l', MW)
    a.raw(bytes.fromhex('10111011' '010078106BA0') + MTIME.to_bytes(4, 'big'))
    a.label('m_out'); a.raw(bytes.fromhex('0313' '030B')); a.pop_l(3); a.rts()   # ldc r3h,exr / ldc r3l,ccr
    # ---- one live value. Keeps every register
    a.label('stat'); a.push_l(0); a.push_l(1); a.push_l(2)
    a.raw(b'\x1A\x80'); a.mov_b_from_abs(ROW, 'r0l'); a.and_b_imm(0x3F, 'r0l'); a.inc_b('r0l'); a.cmp_b_imm(34, 'r0l'); a.bcs('s_row'); a.mov_b_imm(0, 'r0l')      # sub.l er0,er0. ROW is still the line before
    a.label('s_row')
    a.mov_b_from_abs(TURN, 'r2l'); a.cmp_b_imm(0, 'r0l'); a.bne('s_same'); a.xor_b_imm(1, 'r2l'); a.mov_b_to_abs('r2l', TURN)
    a.btst_imm(0, 'r2l'); a.beq('s_same'); a.bsr16('snap')
    a.label('s_same'); a.and_b_imm(1, 'r2l'); a.beq('s_get'); a.add_b_imm(34, 'r0l'); a.mov_b_imm(0x20, 'r2l')
    a.label('s_get'); a.shll_l2(0); a.raw(b'\x01\x00\x78\x00\x6B\x21'); a.dc_l('table'); a.mov_b_ld(1, 'r1l')                      # mov.l @(table,er0),er1
    a.mov_b_rr('r1l', 'r1h'); a.and_b_imm(15, 'r1l')
    for _ in range(4): a.shlr_b('r1h')
    a.or_b_imm(0x40, 'r1h'); a.or_b_rr('r2l', 'r1h'); a.or_b_imm(0x50, 'r1l'); a.or_b_rr('r2l', 'r1l'); a.mov_b_to_abs('r1h', CMD)
    for _ in range(16): a.nop()                                                  # ~1.5 us, the ESP takes a short break after every byte
    a.mov_b_to_abs('r1l', CMD)
    for _ in range(16): a.nop()
    a.pop_l(2); a.pop_l(1); a.pop_l(0); a.rts()
    # ---- where was the main program just now? Every second picture, so also while it stands still. Byte 0: bits 0-2 = k, 3 = (421D8Ah) is 1, 4 = (410360h) is 1, 5-7 = (411B65h);
    # byte 1 = the 1 ms tick; bytes 2-7 = its stack from k x 6 on, but with k = 7 the state of the disk (DISK). Every other time k = 0: there lies what the interrupt saved, with the PC.
    # While an update without the card runs (WU not 0, WIN 0) every other one is its status: k = 1 or 2, byte 1 = E0h, then 6 of the 12 bytes.
    # With WIN set k = 1-6 is memory: 6 bytes from WIN + 6 x (k - 1), and byte 1 the low byte of WIN. Without a drive k = 6 is always REGS, then D7h
    a.label('snap'); a.push_l(0); a.push_l(1); a.push_l(2)
    a.mov_b_from_abs(SNAP + 8, 'r0l'); a.inc_b('r0l'); a.and_b_imm(15, 'r0l'); a.mov_b_to_abs('r0l', SNAP + 8)
    a.mov_b_rr('r0l', 'r1l'); a.shlr_b('r1l'); a.btst_imm(0, 'r0l'); a.bne('n_odd'); a.mov_b_imm(0, 'r1l')
    a.label('n_odd'); a.btst_imm(0, 'r0l'); a.beq('n_all'); a.mov_b_from_abs(WU, 'r2l'); a.beq('n_all'); a.mov_b_from_abs(WIN + 1, 'r2l'); a.bne('n_all')
    a.mov_b_imm(1, 'r1l'); a.cmp_b_imm(15, 'r0l'); a.bne('n_all'); a.mov_b_imm(2, 'r1l')                                                      # an update runs: its status, k = 1 seven times, k = 2 once
    a.label('n_all'); a.mov_b_from_abs(0x411B65, 'r0h')
    for at in (0x410361, 0x421D8B): a.shll_b('r0h'); a.mov_b_from_abs(at, 'r2l'); a.and_b_imm(1, 'r2l'); a.or_b_rr('r2l', 'r0h')
    for _ in range(3): a.shll_b('r0h')
    a.or_b_rr('r1l', 'r0h'); a.mov_b_to_abs('r0h', SNAP); a.mov_b_from_abs(0x401861, 'r0h'); a.mov_b_to_abs('r0h', SNAP + 1)
    a.cmp_b_imm(7, 'r1l'); a.bne('n_stack')
    for i, at in enumerate(DISK): a.mov_b_from_abs(at, 'r0l'); a.mov_b_to_abs('r0l', SNAP + 2 + i)
    a.bra16('n_end'); a.label('n_stack')
    a.cmp_b_imm(0, 'r1l'); a.beq16('n_pc'); a.cmp_b_imm(6, 'r1l'); a.bne('n_win'); a.mov_b_from_abs(DRIVE, 'r0l'); a.bne('n_win')
    for i, at in enumerate(REGS): a.mov_b_from_abs(at, 'r0l'); a.mov_b_to_abs('r0l', SNAP + 2 + i)
    a.mov_b_imm(0xD7, 'r0l'); a.mov_b_to_abs('r0l', SNAP + 7); a.bra16('n_end')
    a.label('n_win'); a.mov_b_from_abs(WIN + 1, 'r0l'); a.bne('n_own'); a.mov_b_from_abs(WU, 'r0l'); a.beq16('n_pc')
    a.mov_b_imm(WU & 255, 'r0l'); a.mov_b_to_abs('r0l', SNAP + 1); a.mov_l_imm(WU, 0); a.bra('n_six')
    a.label('n_own'); a.cmp_b_imm(0x10, 'r0l'); a.bcs('n_pc'); a.cmp_b_imm(0x5F, 'r0l'); a.bcc('n_pc')      # flash and RAM only, never a chip
    a.mov_b_from_abs(WIN + 3, 'r0l'); a.mov_b_to_abs('r0l', SNAP + 1); a.mov_l_from_abs(WIN, 0)
    a.label('n_six'); a.add_b_imm(0xFF, 'r1l'); a.mov_b_imm(6, 'r2l'); a.mulxu_b('r2l', 1); a.extu_l(1); a.add_l_rr(0, 1); a.mov_l_imm(SNAP + 2, 2); a.bra('n_copy')
    a.label('n_pc')
    a.mov_b_imm(6, 'r2l'); a.mulxu_b('r2l', 1); a.extu_l(1); a.add_l_rr(7, 1); a.add_l_imm(12 + 4 + 12 + 4 + 8, 1); a.mov_l_imm(SNAP + 2, 2)      # pushed here, bsr snap, pushed in stat, bsr stat, pushed in isr
    a.label('n_copy')
    for _ in range(6): a.mov_b_ldinc(1, 'r0l'); a.mov_b_st('r0l', 2); a.adds1(2)
    a.label('n_end'); a.pop_l(2); a.pop_l(1); a.pop_l(0); a.rts()
    a.align2(); a.label('table')
    for name, at in STATUS: a.dc_l(at if mutes or name != 'loop_mute' else 'none')
    a.label('none'); a.raw(b'\xFF\xFF')
    # before the OS updates itself: the LCD interrupt back to the boot ROM. The flash is erased and cannot be read then, and `isr` is in the flash
    a.label('upd'); a.mov_l_imm(0x5A009C58, 0); a.mov_l_to_abs(0, VEC); a.jmp(FLASHER)
    assert len(STATUS) == 68, len(STATUS); c = a.assemble(); UPD.append(a.labels['upd']); assert a.labels['isr'] == ISR, hex(a.labels['isr'])
    return c


FLASHER, UPDATE, UPD = 0x4005BC, 0x1486C2, []        # boot ROM: erase + write the flash; where the OS calls it (after 'Update System?' YES)
# Track outputs A, B, C on the option slot (EDA0-2): Roland's mixer has a switch per track (index 20), off = the DSP multiplies by 0. Now always on.
# Track D's pair and the normal outputs stay as they were.
OUTS = [(0x11FDE6, '460A', '0000'),                  # 'apply all': bne = off -> nop
        (0x120B04, '460E', '46F4')]                  # a track's settings change: off -> goes to the 'on' value


AUTO = 0x1BFFD9                                       # Rosetta v2.23 on: what LAB > UPDATE > OVER WI-FI is at power-on. 0 = ASK, 1 = AUTO: updates start without YES on the unit


def patch(img, auto=False):
    img = bytearray(img); c = code(b'\x43\xD0\x25' in img); o, s = AT - BASE, SITE - BASE
    assert len(img) == SIZE and img[4:12] == b'TS25ESYS' and img[:32] == img[-32:], 'not an SP-808 OS image'
    if img[o:o + 8] == c[:8]: sys.exit('this file has the colour screen output already')
    if img[s:s + 4] != b'\x5E' + OLD.to_bytes(3, 'big'): sys.exit('not built on Roland 1.05: start-up code differs')
    if any(img[o:o + len(c)]): sys.exit('the space at %06X is taken' % AT)
    if img[UPDATE - BASE:UPDATE - BASE + 4] != b'\x5E' + FLASHER.to_bytes(3, 'big'): sys.exit('the update call differs')
    for op in (b'\x5E', b'\x5A'):                                                  # every way into the flash routine goes over `upd`: Roland's own (jsr) and the update over Wi-Fi (jmp)
        k = -1
        while (k := img.find(op + FLASHER.to_bytes(3, 'big'), k + 1)) >= 0:
            if not k & 1: img[k:k + 4] = op + UPD[-1].to_bytes(3, 'big')
    if any(img[k:k + 3] == FLASHER.to_bytes(3, 'big') for k in range(SIZE)): sys.exit('another way into the flash routine: the LCD interrupt would run in a flash that is being erased')
    for at, old, new in OUTS:
        k = at - BASE
        if img[k:k + 2] != bytes.fromhex(old): sys.exit('the track outputs at %06X differ' % at)
        img[k:k + 2] = bytes.fromhex(new)
    if auto:
        if b'OVER WI-FI' not in img: sys.exit('--auto needs Rosetta v2.23 or newer')
        if img[AUTO - BASE]: sys.exit('the byte at %06X is taken' % AUTO)
        img[AUTO - BASE] = 1
    img[o:o + len(c)] = c; img[s:s + 4] = b'\x5E' + (AT + 8).to_bytes(3, 'big')
    return bytes(img)


if __name__ == '__main__':
    auto = '--auto' in sys.argv; sys.argv = [x for x in sys.argv if x != '--auto']
    d = open(sys.argv[1], 'rb').read(); h = d[:len(d) - SIZE] if len(d) == SIZE + 8 else b''
    assert h in (b'', bytes.fromhex('00100000001C0000')), 'unknown file header'
    n = h + patch(d[len(h):], auto); os.makedirs(os.path.dirname(os.path.abspath(sys.argv[2])), exist_ok=True); open(sys.argv[2], 'wb').write(n)
    print('%s: %d bytes changed, %d bytes of code at %06X' % (sys.argv[2], sum(x != y for x, y in zip(d, n)), len(code()), AT))
