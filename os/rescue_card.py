"""Puts a rescue copy of the OS on an SP-808 card image, where the boot ROM's own 'ZIP DISK UPDATE' looks (sector 0x20000, 768 KB; EFFECTS B at power-on).
Song data that lies there is moved to free clusters first, nothing is lost. Also swaps SP808.PRG on the disk.
usage: python -I rescue_card.py card.img SP808.PRG out.img"""
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import fat_add
LBA, N = 0x20000, 0xC0000


def volume(img):
    f = fat_add.Fat(img); files = {}
    def rd(ch): return b''.join(bytes(img[f.data + (c - 2) * f.csize:f.data + (c - 1) * f.csize]) for c in ch)
    def walk(ents, pre):
        for e in ents:
            if e[0] == 0: break
            if e[0] in (0xE5, 0x2E) or e[11] & 8: continue
            c, n = struct.unpack_from('<H', e, 26)[0], struct.unpack_from('<I', e, 28)[0]; ch = list(f.chain(c)) if c else []
            nm = pre + e[:11].decode('latin1'); files[nm] = (ch, n, rd(ch))
            if e[11] & 16: b = files[nm][2]; walk([b[i:i + 32] for i in range(0, len(b), 32)], nm + '/')
    walk([bytes(e) for _, _, e in f.entries()], '')
    return f, files


def main():
    img = bytearray(open(sys.argv[1], 'rb').read()); prg = open(sys.argv[2], 'rb').read(); os_ = prg[8:]
    assert len(os_) == N, 'size of SP808.PRG'
    f, files = volume(img); at = LBA * 512; hit = [c for c in range(2, f.nclus + 2) if f.data + (c - 1) * f.csize > at and f.data + (c - 2) * f.csize < at + N]
    own = {c: nm for nm, (ch, _, _) in files.items() for c in ch}; move = [c for c in hit if f.get(c)]
    assert all(c in own for c in move), 'something without a name lies there'
    heads = [c for c in move if files[own[c]][0][0] == c]; print('in the way:', len(move), 'clusters of', sorted({own[c][-11:] for c in move}), '| of these, first cluster of a file:', heads)
    assert not heads, 'the Roland keeps first clusters in WAVELIST too: not moved by this script'
    free = [c for c in range(f.nclus + 1, 2, -1) if f.get(c) == 0 and c not in hit][:len(move)][::-1]; assert len(free) == len(move), 'card too full'
    new = dict(zip(move, free)); nxt = {c: f.get(c) for c in range(2, f.nclus + 2)}
    for a, b in new.items(): img[f.data + (b - 2) * f.csize:f.data + (b - 1) * f.csize] = img[f.data + (a - 2) * f.csize:f.data + (a - 1) * f.csize]
    for c, v in nxt.items():
        if v and (c in new or v in new): f.set(new.get(c, c), new.get(v, v))
    for c in hit: f.set(c, f.eoc)                                                # taken, belongs to no file: the Roland leaves it alone
    img[at:at + len(os_)] = os_; img[at + len(os_):at + N] = b'\xff' * (N - len(os_))
    ch = files['SP808   PRG'][0]; assert len(ch) * f.csize >= len(prg) and files['SP808   PRG'][1] == len(prg)
    for i, c in enumerate(ch): img[f.data + (c - 2) * f.csize:f.data + (c - 1) * f.csize] = prg[i * f.csize:(i + 1) * f.csize].ljust(f.csize, b'\0')
    _, after = volume(img); assert after.keys() == files.keys()
    diff = [nm for nm in files if after[nm][2][:after[nm][1] or None] != files[nm][2][:files[nm][1] or None]]
    print('files', len(files), '| changed:', diff); assert diff in ([], ['SP808   PRG'])
    assert not set(hit) & {c for ch, _, _ in after.values() for c in ch}
    open(sys.argv[3], 'wb').write(img); print('written', sys.argv[3])


main()
