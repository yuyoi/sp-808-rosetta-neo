"""Boot ROM 'ZIP DISK UPDATE' (EFFECTS B at power-on) in the emulator, flash half erased, disk = a card image.
usage: python -I test_rescue.py card.img expected_os.bin BOOTROM.BIN ram.pkl"""
import os, sys
card, want = sys.argv[1], sys.argv[2]
sys.argv = [sys.argv[0], want, want, sys.argv[3], sys.argv[4]]
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'test_update.py'), encoding='utf-8').read().split('\nu = Unit()')[0]
exec(compile(src, 'test_update.py', 'exec'))
disk = open(card, 'rb').read(); want = open(want, 'rb').read(); u = Unit(); u.fl[:0x10000] = b'\xff' * 0x10000
sdram = {}; r0 = u.r; u.rb = lambda a: sdram[a & 0xFFFFFF] if (a & 0xFFFFFF) in sdram else (0 if 0x440000 <= (a & 0xFFFFFF) < 0x500000 else r0(a))
u.er[7] = 0xFFF950; u.exr = 0; u.pc = 0x9498; keys = iter(lambda: 1, 0); n = reads = yes = 0; said = []
base = u.rb; u.rb = lambda a: (0xFD if (a & 0xFFFFFF) == 0xFFFF5F else 0xFF if (a & 0xFFFFFF) == 0xFFFF54 else base(a))
def ret(): u.pc = u.rl(u.er[7]) & 0xFFFFFF; u.er[7] += 4
while n < 12_000_000:
    if u.pc == 0x9A94 or u.pc == 0x9A3A:
        a = u.er[0] & 0xFFFF; t = boot[a:a + 24].split(b'\0')[0].decode('latin1').strip(); said.append(t); print('screen:', t); ret()
        if 'TURN OFF' in t or 'Error' in t or 'Insert' in t: break
    elif u.pc in (0x946C, 0xA0CE, 0xA680, 0xA756): ret()
    elif u.pc == 0x9A80: print('(YES pressed)'); ret()
    elif u.pc == 0xF30: u.w(0x40101E, 0); u.w(0x40101F, 0); ret()                # disk start: OK
    elif u.pc == 0x16E8:                                                         # read sectors: er0 = LBA, r1l = count, stack = where to
        lba, cnt, to = u.er[0], u.er[1] & 0xFF, u.rl(u.er[7] + 4) & 0xFFFFFF; reads += 1
        for i, b in enumerate(disk[lba * 512:(lba + cnt) * 512]): sdram[to + i] = b
        u.w(0x401000, 0); ret()
    else: u.step()
    n += 1
print('disk reads', reads, '| flash = the new OS:', bytes(u.fl[:len(want)]) == want)
