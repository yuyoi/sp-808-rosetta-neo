"""Draws the wiring pictures and checks them against the pins in the firmware. usage: python wiring.py [outdir]   (needs Pillow, uses the Windows font Segoe UI)"""
import sys, os
from PIL import Image, ImageDraw, ImageFont
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.abspath(__file__))
C = dict(black='#111111', brown='#7a4a21', red='#e02020', orange='#ff8a00', yellow='#f2cf00', green='#1f9e3d',
         blue='#1f5fe0', violet='#8a35c9', grey='#8d949c', white='#ffffff')
LEFT = '3V3 3V3 RST 4 5 6 7 15 16 17 18 8 3 46 9 10 11 12 13 14 5V GND'.split()
RIGHT = 'GND TX RX 1 2 42 41 40 39 38 37 36 35 0 45 48 47 21 20 19 GND GND'.split()
F = lambda s, b=True: ImageFont.truetype('C:/Windows/Fonts/' + ('segoeuib.ttf' if b else 'segoeui.ttf'), s)


def canvas(w, h, title, sub):
    im = Image.new('RGB', (w, h), '#f7f5ef'); d = ImageDraw.Draw(im)
    d.text((50, 28), title, font=F(58), fill='#111'); d.text((50, 102), sub, font=F(34, False), fill='#333'); return im, d


def wire(d, pts, col, w=13):
    for c, k in (('#f7f5ef', w + 12), ('#333', w + 3), (C[col], w)):
        d.line(pts, fill=c, width=k, joint='curve')
        for x, y in (pts[0], pts[-1]): d.ellipse((x - k / 2, y - k / 2, x + k / 2, y + k / 2), fill=c)


def esp(d, x, y, w, step, used, name):
    h = step * 22 + 40; pos = {}
    d.rounded_rectangle((x, y, x + w, y + h), 18, fill='#22262c')
    d.rounded_rectangle((x + w / 2 - 80, y - 34, x + w / 2 + 80, y + 60), 8, fill='#b9bdc2'); d.text((x + w / 2, y + 14), 'antenna', font=F(26), fill='#222', anchor='mm')
    d.rounded_rectangle((x + w / 2 - 60, y + h - 40, x + w / 2 + 60, y + h + 26), 8, fill='#cfd3d8'); d.text((x + w / 2, y + h - 6), 'USB', font=F(28), fill='#222', anchor='mm')
    for i, t in enumerate(name.split('|')): d.text((x + w / 2, y + h / 2 - 40 + i * 44), t, font=F(36), fill='white', anchor='mm')
    for side, names in (('L', LEFT), ('R', RIGHT)):
        for i, n in enumerate(names):
            px, py = (x if side == 'L' else x + w), y + 38 + i * step; pos[side, i] = (px, py); on = (side, i) in used
            d.ellipse((px - 11, py - 11, px + 11, py + 11), fill='#e8c34a' if on else '#6b7078')
            d.text((px + (24 if side == 'L' else -24), py), n, font=F(32 if on else 25, on), fill='white' if on else '#8b9098', anchor='lm' if side == 'L' else 'rm')
            if not on:
                for a in (-1, 1): d.line((px - 7, py - 7 * a, px + 7, py + 7 * a), fill='#ff4040', width=3)
    return pos


def screen_pic():
    im, d = canvas(1500, 1640, '2. Screen to ESP 1', 'Header C has the same order as the screen. Red X = leave empty. ESP drawn antenna up.')
    step = 50; ex, ey, ew = 560, 250, 380
    L = [('GND', 'black', 21), ('3V3', 'white', 0), ('CS', 'grey', 14), ('RS', 'violet', 15), ('WR', 'blue', 16), ('RD', 'green', 17), ('RST', 'yellow', 18), ('LED', 'orange', 21)]
    R = [('DB0', 'red', 9), ('DB1', 'brown', 8), ('DB2', 'blue', 7), ('DB3', 'green', 6), ('DB4', 'yellow', 5), ('DB5', 'orange', 15), ('DB6', 'red', 16), ('DB7', 'brown', 3)]
    p = esp(d, ex, ey, ew, step, {('L', a[2]) for a in L} | {('R', 21)} | {('R', a[2]) for a in R}, 'ESP 1|SCREEN|(N16R8)')
    y0 = 500; g = 68
    for x, t in ((40, 'SCREEN'), (1290, 'SCREEN')): d.text((x, y0 - 160), t, font=F(38), fill='#111'); d.text((x, y0 - 110), 'pins', font=F(28, False), fill='#333'); d.text((x, y0 - 76), '1 to 8' if x < 99 else '9 to 16', font=F(28, False), fill='#333')
    for x in (30, 1290): d.rounded_rectangle((x, y0 - 40, x + 180, y0 + 7 * g + 40), 14, fill='#b3202a')
    laneL = {0: 270, 1: 500, 2: 480, 3: 445, 4: 410, 5: 375, 6: 340, 7: 305}
    for i, (n, c, t) in reversed(list(enumerate(L))):
        y = y0 + i * g; d.text((120, y), n, font=F(36), fill='white', anchor='mm'); q = p['L', t]; x = laneL[i]
        wire(d, [(218, y), (x, y)] + ([(x, 1440), (1010, 1440), (1010, q[1]), (p['R', 21][0] + 10, q[1])] if n == 'LED' else [(x, q[1]), (q[0] - 10, q[1])]), c)
    laneR = {0: 1170, 1: 1135, 2: 1100, 3: 1065, 4: 1030, 5: 1030, 6: 1065, 7: 1225}
    for i, (n, c, t) in enumerate(R):
        y = y0 + i * g; d.text((1380, y), n, font=F(36), fill='white', anchor='mm'); q = p['R', t]; x = laneR[i]
        wire(d, [(1282, y), (x, y), (x, q[1]), (q[0] + 10, q[1])], c)
    for x, t, a, b in ((50, 'First ribbon: all 10 colours', 'pins 1 to 10, black = GND, WHITE = 3V3', 'LED (orange) goes to the GND on the other side'),
                       (810, 'Second ribbon: blue to brown', 'pins 11 to 16. These colours are used twice,', 'and both reds are DATA, not power.')):
        d.text((x, 1470), t, font=F(34), fill='#111'); d.text((x, 1518), a, font=F(29, False), fill='#222'); d.text((x, 1558), b, font=F(29, False), fill='#222')
    im.save(f'{OUT}/wiring_2_screen.png')


def resistor(d, a, b, text):
    (x0, y0), (x1, y1) = a, b; d.line((x0, y0, x1, y1), fill='#555', width=6); v = x0 == x1
    m = ((x0 + x1) / 2, (y0 + y1) / 2); r = (38, 40) if v else (62, 24)
    d.rounded_rectangle((m[0] - r[0], m[1] - r[1], m[0] + r[0], m[1] + r[1]), 12, fill='#8fc4de', outline='#333', width=3); d.text(m, text, font=F(28), fill='#111', anchor='mm')


HOLES = [chr(65 + i) for i in range(26)] + [chr(65 + i) * 2 for i in range(11)]       # AA = the second A on the board
hole = lambda c, n: f'{HOLES[c]}{n}'
# number, colour, name, from (letter 0-36, number 1-55), to. Header C = row 18, GND at Q, DB7 at B; ESP 1 = E and O, ESP 2 = W and GG, 25 = the antenna end
SCREEN = [('GND', 'black', 'L', 21), ('3V3', 'white', 'L', 0), ('CS', 'grey', 'L', 14), ('RS', 'violet', 'L', 15), ('WR', 'blue', 'L', 16), ('RD', 'green', 'L', 17), ('RST', 'yellow', 'L', 18), ('LED', 'orange', 'R', 21),
          ('DB0', 'red', 'R', 9), ('DB1', 'brown', 'R', 8), ('DB2', 'blue', 'R', 7), ('DB3', 'green', 'R', 6), ('DB4', 'yellow', 'R', 5), ('DB5', 'orange', 'R', 15), ('DB6', 'red', 'R', 16), ('DB7', 'brown', 'R', 3)]
WIRES = [(k + 1, c, n, (16 - k, 18), (14 if side == 'L' else 4, 25 + i), (LEFT if side == 'L' else RIGHT)[i]) for k, (n, c, side, i) in enumerate(SCREEN)]
RCOL = {17: 22, 18: 25, 19: 28, 20: 31}                # the column of each resistor pair: 2.2k from 8 to 12, 3.3k from 13 to 17, 12 and 13 joined
AUDIO = [(17, 'green', 39, 4), (18, 'yellow', 41, 3), (19, 'blue', 45, 5), (20, 'violet', 46, 6)]
pin50 = lambda n: (6 + (n - 1) // 2, 4 if n % 2 else 5)


def screen_map():
    """the solder side as in the photo of 2026-12-28: 7 empty rows between header and sockets. ESP pins are counted from the bottom, not by row number"""
    im, d = canvas(1700, 2130, 'Screen wires, SOLDER side', 'Like your photo: header at the bottom, socket near the RIGHT edge. Ribbon laid flat.')
    s = 50; X = lambda c: 960 - c * s + 50; Y = lambda n: 235 + (47 - n) * s; paper = '#0f7d68'; H = 17
    d.rounded_rectangle((30, 170, 1075, Y(15) + 40), 12, fill=paper)
    for c in range(0, 18):
        for n in range(15, 48): d.ellipse((X(c) - 11, Y(n) - 11, X(c) + 11, Y(n) + 11), fill='#c9cfc4'); d.ellipse((X(c) - 5, Y(n) - 5, X(c) + 5, Y(n) + 5), fill='#0a3b32')
    d.rounded_rectangle((X(16) - 28, Y(H) - 28, X(1) + 28, Y(H) + 28), 10, outline='white', width=4)
    for k, c, n, a, b, t in WIRES:
        for col, w in ((paper, 18), ('#111' if c != 'black' else 'white', 13), (C[c], 9)): d.line([(X(a[0]), Y(H)), (X(b[0]), Y(b[1]))], fill=col, width=w)
    ends = {(b[0], b[1]): (k, c) for k, c, n, a, b, t in WIRES}

    def dot(x, y, n, c):
        d.ellipse((x - 24, y - 24, x + 24, y + 24), fill=C[c], outline='white' if c != 'white' else '#111', width=3); d.text((x, y - 1), str(n), font=F(29), fill='#111' if c in ('yellow', 'orange', 'grey', 'white') else 'white', anchor='mm')
    for c in (4, 14):
        for n in range(25, 47):
            y = Y(n)
            if (c, n) in ends: dot(X(c), y, *ends[c, n])
            else: d.ellipse((X(c) - 13, y - 13, X(c) + 13, y + 13), fill='#e8c34a', outline='#6d5c1f', width=2)
            if (c, n) in ends or n in (25, 46):
                x = X(c) + (62 if c == 4 else -62); d.rounded_rectangle((x - 24, y - 19, x + 24, y + 19), 6, fill='white'); d.text((x, y - 1), str(n - 24), font=F(28), fill='#b00020', anchor='mm')
    for k, c, n, a, b, t in WIRES: dot(X(a[0]), Y(H), k, c)
    for y, t, z in ((Y(45.6), 'USB end', 34), (Y(44.2), 'ESP 1', 40)):
        w = d.textlength(t, font=F(z)) / 2 + 12; d.rounded_rectangle((X(9) - w, y - 26, X(9) + w, y + 26), 8, fill=paper); d.text((X(9), y), t, font=F(z), fill='white', anchor='mm')
    w = 150; d.rounded_rectangle((X(8.5) - w, Y(15.4) - 24, X(8.5) + w, Y(15.4) + 24), 8, fill=paper); d.text((X(8.5), Y(15.4)), 'screen header C', font=F(34), fill='white', anchor='mm')
    x = 1110; y = 215
    for k, c, n, a, b, t in WIRES:
        if k in (1, 11): d.text((x, y), 'RIBBON 1: all 10 colours' if k == 1 else 'RIBBON 2: blue to brown', font=F(36), fill='#111', anchor='lm'); y += 60
        dot(x + 24, y, k, c); d.text((x + 64, y - 17), f'{c}: {n}', font=F(31), fill='#111', anchor='lm')
        d.text((x + 64, y + 18), f'{"LEFT" if b[0] == 14 else "RIGHT"} row, pin {b[1] - 24}  (ESP: {t})', font=F(27, False), fill='#222', anchor='lm'); y += 82
        if k == 10: y += 24
    for m, t in enumerate(('Red numbers = count the ESP pins from the header end up. 1 = lowest, 22 = USB end.', 'WHITE is 3V3 power. Both reds are data.', 'Ribbon 2: peel off black, white, grey and violet first, you only need the last six.', 'Before power: 1 and 2 must NOT beep together. 1 and 8 do, once the ESP is in.')): d.text((50, Y(15) + 85 + m * 50), t, font=F(36), fill='#111', anchor='lm')
    im.save(f'{OUT}/wiring_6_screen_only.png')


# ---- every line we use from the 50-pin header (CN6), 17 dividers in one row above it. Real rows of the built board: header = 2 and 3, screen header C = 16
# CN6 pin, colour, signal, ESP, row, pin counted from the header end. Number on the picture = place in this list, from the red end
# The dividers are all the same, so their order is free: this one lets every even pin (upper header row) be reached by the 1k leg itself
DIV = [(21, 'yellow', 'D8', 1, 'L', 4), (23, 'green', 'D10', 1, 'L', 5), (25, 'blue', 'D12', 1, 'L', 6), (27, 'brown', 'D14', 1, 'L', 7), (29, 'red', 'A0', 1, 'L', 8), (22, 'orange', 'D9', 1, 'L', 9),
       (24, 'yellow', 'D11', 1, 'L', 10), (26, 'green', 'D13', 1, 'L', 11), (28, 'blue', 'D15', 1, 'L', 12), (34, 'violet', 'CS4', 1, 'L', 13), (36, 'grey', 'RD', 1, 'R', 5), (38, 'white', 'WR', 1, 'L', 20),
       (39, 'yellow', 'ELRCK', 2, 'L', 8), (46, 'green', 'EDA1', 2, 'L', 7), (41, 'blue', 'EBCK', 2, 'L', 6), (45, 'violet', 'EDA0', 2, 'L', 5), (47, 'grey', 'EDA2', 2, 'L', 4)]
TOP, BAR, IN = 12, 9, 7                                               # as built 2026-12-28: joined tops, GND bar, 1k ends. Columns here = real letter + 1 (B = 2)
grey = lambda pin: (6 + (pin - 1) // 2, 2 if pin % 2 else 3)          # odd row next to the board edge (NOT confirmed yet), pin 1 (red wire) in F
SLOT = {q[0]: 1 + 2 * k for k, q in enumerate(DIV)}                   # 2 columns each: 1k in the higher one, 2.2k beside it


def check_div():
    import re
    cfg = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../firmware/sp808_panel/config.h'), encoding='utf-8').read()
    fw = {int(b): (a, n) for a, b, n in re.findall(r'\{(\d+), (\d+), "(\w+)"\}', cfg)}; assert len(fw) == 11
    gpio = lambda q: (LEFT if q[4] == 'L' else RIGHT)[q[5] - 1]
    for q in DIV:
        assert gpio(q).isdigit(), q
        if q[0] in fw: assert fw[q[0]] == (gpio(q), q[2]), (q, fw[q[0]])
    assert set(fw) <= {q[0] for q in DIV}; scr = {(side, i + 1) for _, _, side, i in SCREEN}
    assert not {(q[4], q[5]) for q in DIV if q[3] == 1} & scr and len({q[3:6] for q in DIV}) == len(DIV) and LEFT[21] == 'GND'
    used = [grey(k) for k in range(1, 51)] + [(k, 16) for k in range(2, 18)] + [h for c in SLOT.values() for h in ((c + 1, IN), (c + 1, TOP), (c, BAR), (c, TOP))]
    assert len(used) == len(set(used)) and max(c for c, _ in used) < 36; print(f'{len(DIV)} dividers: same pins as the firmware, no hole or ESP pin used twice')


def div_pic():
    """solder side as built: bare legs drawn as lines, ribbon wires only as numbers"""
    S = 60; im, d = canvas(2330, 2200, 'Your board, SOLDER side: 8 legs + 9 ribbon wires', 'Silver line = the 1k leg itself, bent straight to its pin. Coloured number = ribbon wire, same number to same number.')
    X = lambda c: 90 + (37 - c) * S; Y = lambda r: 1050 - (r - 1) * S
    d.rounded_rectangle((40, 170, X(1) + 50, Y(1) + 135), 14, fill='#0f7d68')
    for c in range(1, 38):
        for r in range(1, TOP + 1): d.ellipse((X(c) - 8, Y(r) - 8, X(c) + 8, Y(r) + 8), fill='#4f9585'); d.ellipse((X(c) - 4, Y(r) - 4, X(c) + 4, Y(r) + 4), fill='#0a3b32')
        d.text((X(c), Y(1) + 42), HOLES[c - 1][0], font=F(27), fill='#fff', anchor='mm')
    def tag(x, y, t, f=26, b='#ffffff', k='#111'):
        q = d.textbbox((x, y), t, font=F(f), anchor='mm'); d.rounded_rectangle((q[0] - 9, q[1] - 6, q[2] + 9, q[3] + 6), 7, fill=b); d.text((x, y), t, font=F(f), fill=k, anchor='mm')
    def run(pts, c, w=11): d.line(pts, fill='#fff' if c == 'black' else '#111', width=w + 5, joint='curve'); d.line(pts, fill=C.get(c, c), width=w, joint='curve')
    def dot(x, y, k, c, z=23): d.ellipse((x - z, y - z, x + z, y + z), fill=C.get(c, c), outline='#fff' if c == 'black' else '#111', width=3); d.text((x, y), str(k), font=F(27), fill='#fff' if c in ('black', 'brown', 'violet', 'blue', 'green', 'red') else '#111', anchor='mm')
    d.rounded_rectangle((X(30) - 34, Y(3) - 32, X(6) + 34, Y(2) + 32), 8, outline='#fff', width=4)
    for k in range(1, 51): c, r = grey(k); d.ellipse((X(c) - 13, Y(r) - 13, X(c) + 13, Y(r) + 13), fill='#e8c34a')
    tag(X(26), Y(1) + 98, '2 x 25 header, grey cable'); tag(X(4.4), Y(1) + 98, 'red wire this side', 24, '#ff3040', '#fff')
    x, y = X(grey(9)[0]), Y(2); tag(x - 60, Y(1) + 98, 'tab side = edge', 27, '#35e06a')
    legs = [q for q in DIV if grey(q[0])[1] == 3]; line = [((SLOT[q[0]] + 1, IN), grey(q[0])) for q in legs] + [((27, BAR), grey(44))]
    solder = [grey(k) for k in range(1, 51)] + [(c + 1, IN) for c in SLOT.values()]                     # a bare leg stays 0.6 hole away from every other joint and leg
    for a, b in line:
        for h in solder:
            if h not in (a, b):
                t = max(0, min(1, ((h[0] - a[0]) * (b[0] - a[0]) + (h[1] - a[1]) * (b[1] - a[1])) / ((b[0] - a[0]) ** 2 + (b[1] - a[1]) ** 2)))
                assert ((a[0] + t * (b[0] - a[0]) - h[0]) ** 2 + (a[1] + t * (b[1] - a[1]) - h[1]) ** 2) ** .5 > .6, (a, b, h)
    at = lambda l, r: l[0][0] + (l[1][0] - l[0][0]) * (l[0][1] - r) / (l[0][1] - l[1][1])
    for n, a in enumerate(line):
        for b in line[n + 1:]: assert (at(a, IN) - at(b, IN)) * (at(a, 3) - at(b, 3)) > 0, ('legs cross', a, b)
    run([(X(35), Y(BAR)), (X(1), Y(BAR))], 'black', 13)
    for a, b in line[:-1]: run([(X(a[0]), Y(a[1])), (X(b[0]), Y(b[1]))], '#e8e8e8', 9)
    run([(X(27), Y(BAR)), (X(27), Y(3))], 'black', 9)
    for n, q in enumerate(DIV, 1):
        a = SLOT[q[0]]; run([(X(a + 1), Y(TOP)), (X(a + 1), Y(TOP + 1.5))], q[1]); d.line((X(a), Y(TOP), X(a + 1), Y(TOP)), fill='#f4f4f4', width=20)
        for z in (a, a + 1): d.ellipse((X(z) - 16, Y(TOP) - 16, X(z) + 16, Y(TOP) + 16), fill='#f4f4f4', outline='#555', width=3)
        d.ellipse((X(a) - 14, Y(BAR) - 14, X(a) + 14, Y(BAR) + 14), fill='#111', outline='#fff', width=3); c = '#ffffff' if q in legs else q[1]
        if q in legs: c = '#e8e8e8'
        dot(X(a + 1), Y(IN), n, c); dot(X(grey(q[0])[0]), Y(grey(q[0])[1]), n, c); tag(X(a + 1), Y(TOP + 1.9), ('R' if q[4] == 'R' else '') + str(q[5]), 28, '#fff', '#b00020')
    d.text(((X(1) + X(35)) / 2, Y(10.5)), 'resistors are on the other side', font=F(28), fill='#d5eee7', anchor='mm')
    for c, e in ((24.5, 25), (35, 35)): run([(X(c), Y(BAR)), (X(c), Y(TOP + .5)), (X(e), Y(TOP + .9)), (X(e), Y(TOP + 1.5))], 'black'); tag(X(e), Y(TOP + 1.9), '22', 28, '#fff', '#b00020')
    dot(X(grey(37)[0]), Y(2), 'G', 'black'); dot(X(27), Y(3), 'G', 'black'); dot(X(22.5), Y(BAR), 'G', 'black')
    for a, b, t in ((25.6, 35.6, 'to ESP 2, LEFT row'), (1.4, 25.1, 'to ESP 1, LEFT row (R5 = RIGHT row, pin 5)')):
        d.line((X(b), Y(TOP + 2.5), X(a), Y(TOP + 2.5)), fill='#fff', width=5)
        d.text(((X(a) + X(b)) / 2, Y(TOP + 2.95)), t, font=F(32), fill='#fff', anchor='mm')
    y = Y(1) + 165; d.rounded_rectangle((40, y, 2290, y + 205), 14, fill='#ddf8e4', outline='#1fae4f', width=5)
    for m, t in enumerate(('BEEP DONE: the rows are right, start soldering. Grey cable and ESPs stay OUT while you solder.', 'When the plug goes on later: red wire at F, the small tab towards the EDGE of the board.', 'The header has no notch, so mark F with a dot. Photo before power.')): d.text((66, y + 18 + m * 58), t, font=F(35), fill='#111')
    y += 235; nm = lambda c: ('2nd ' if len(HOLES[c - 1]) > 1 else '') + HOLES[c - 1][0]
    d.text((50, y), '8 LEGS (silver): straight to the upper row', font=F(38), fill='#111'); d.text((1190, y), '9 RIBBON WIRES: to the row nearest the edge', font=F(38), fill='#111')
    for x, rows in ((50, legs), (1190, [q for q in DIV if q not in legs])):
        for m, q in enumerate(rows):
            xx = x + 26 + (m // 5) * 540; yy = y + 80 + (m % 5) * 54; dot(xx, yy, DIV.index(q) + 1, '#e8e8e8' if q in legs else q[1]); d.text((xx + 40, yy), f'{nm(SLOT[q[0]] + 1)}7 to {nm(grey(q[0])[0])}{grey(q[0])[1]}   (pin {q[0]}, {q[2]})', font=F(30), fill='#111', anchor='lm')
    y += 370
    for k, t in enumerate(('G = GND. Bare leftover leg from the bar straight down to 2nd A3, and an INSULATED wire from the bar to X2.', 'Ribbon wires go over the bare legs, so keep their insulation on all the way. White joints = tops joined in pairs, never between two pairs.', 'Red numbers = ESP pins counted from the header end, like last time.')): d.text((50, y + k * 48), t, font=F(33), fill='#111')
    im.crop((0, 0, 2330, int(y + 170))).save(f'{OUT}/wiring_9_50pin_to_esp1.png'); print(len(legs), 'legs, none cross')


def div_parts_pic():
    """parts side, same way as the photo: where the header and the 34 resistors go. Real holes = SLOT minus 1 (A = 0)"""
    S = 54; im, d = canvas(2200, 1560, 'Dividers, PARTS side (same side as your photo)', 'ESPs up, grey cable down, red wire on the left. Letters and numbers are the ones printed on the board.')
    X = lambda c: 130 + c * S; Y = lambda r: 1085 - (r - 1) * S
    d.rounded_rectangle((40, 165, X(36) + 60, Y(1) + 95), 14, fill='#0f7d68')
    for c in range(37):
        for r in range(1, 17): d.ellipse((X(c) - 9, Y(r) - 9, X(c) + 9, Y(r) + 9), fill='#4f9585'); d.ellipse((X(c) - 4, Y(r) - 4, X(c) + 4, Y(r) + 4), fill='#0a3b32')
        d.text((X(c), Y(1) + 48), HOLES[c][0], font=F(28), fill='#fff', anchor='mm')
    for r in range(1, 17): d.text((78, Y(r)), str(r), font=F(28), fill='#fff', anchor='mm')
    d.rounded_rectangle((X(1) - 24, Y(16) - 20, X(16) + 24, Y(16) + 20), 8, fill='#e3c21c'); d.text(((X(1) + X(16)) / 2, Y(16)), 'screen plug (done)', font=F(27), fill='#111', anchor='mm')
    d.rounded_rectangle((X(5) - 28, Y(3) - 28, X(29) + 28, Y(2) + 28), 8, fill='#22262c', outline='#fff', width=3); d.rectangle((X(5) - 48, Y(3) - 28, X(5) - 30, Y(2) + 28), fill='#ff3040')
    for k in range(1, 51): c, r = grey(k); d.ellipse((X(c - 1) - 11, Y(r) - 11, X(c - 1) + 11, Y(r) + 11), fill='#e8c34a')
    d.text((X(18), Y(4.15)), '2 x 25 header: rows 2 and 3, F to the second D', font=F(30), fill='#fff', anchor='mm')
    used = [(grey(k)[0] - 1, grey(k)[1]) for k in range(1, 51)] + [(c, 16) for c in range(1, 17)]
    for n, a in enumerate(SLOT.values(), 1):
        for c, lo, t, f in ((a - 1, BAR, '2.2k', '#8fb7e0'), (a, IN, '1k', '#e2bf8b')):
            used += [(c, lo), (c, TOP)]; d.line((X(c), Y(lo), X(c), Y(TOP)), fill='#e9e9e9', width=8); m = Y(TOP - 1.5); d.rounded_rectangle((X(c) - 21, m - 62, X(c) + 21, m + 62), 12, fill=f, outline='#222', width=3)
            for r in (lo, TOP): d.ellipse((X(c) - 10, Y(r) - 10, X(c) + 10, Y(r) + 10), fill='#e9e9e9', outline='#444', width=2)
            z = Image.new('RGBA', (100, 40)); ImageDraw.Draw(z).text((50, 20), t, font=F(30), fill='#111', anchor='mm'); z = z.rotate(90, expand=True); im.paste(z, (int(X(c)) - 20, int(m) - 50), z)
        d.text((X(a), Y(6.1)), str(n), font=F(30), fill='#fff', anchor='mm')
    assert len(used) == len(set(used)) and all(0 <= c < 37 for c, _ in used); print('parts side: no hole used twice')
    d.text((X(17), Y(5.2)), 'numbers = same divider numbers as in the wire drawing', font=F(28), fill='#d5eee7', anchor='mm')
    y = 1215
    for f, t in (('#8fb7e0', '17 x 2.2k: rows 9 to 12, starting in A, then every second column'), ('#e2bf8b', '17 x 1k: rows 7 to 12, starting in B, then every second column')):
        d.rounded_rectangle((50, y + 4, 104, y + 42), 8, fill=f, outline='#222', width=3); d.text((124, y), t, font=F(36), fill='#111'); y += 58
    for t in ('Then turn the board over. Row 12: solder each pair together (A+B, C+D, E+F and so on).', 'Row 9: one bare wire along all the 2.2k ends = GND. Do not join the 1k there.', 'Wait with the wires from the header until we know which row of the plug is which.'): d.text((50, y + 14), t, font=F(34), fill='#111'); y += 52
    im.crop((0, 0, 2200, y + 50)).save(f'{OUT}/wiring_10_dividers_parts_side.png')


def ribbon_pic():
    """solder side: only the ribbon wires, as colours and numbers without lines"""
    S = 62; im, d = canvas(2330, 1330, 'The 9 ribbon wires', 'SOLDER side. Same colour and number = one wire. Dull grey = done already.')
    COL = {1: 'green', 2: 'yellow', 3: 'orange', 4: 'red', 5: 'brown', 13: 'blue', 15: 'violet', 16: 'grey', 17: 'white'}      # his strips, in the order the wires lie
    X = lambda c: 70 + (36 - c) * S; Y = lambda r: 720 - (r - 1) * S; TC = lambda c: '#fff' if c in ('black', 'brown', 'violet', 'blue', 'green', 'red') else '#111'
    d.rounded_rectangle((30, 165, X(1) + 45, Y(1) + 85), 14, fill='#0f7d68')
    for c in range(1, 37):
        for r in range(1, 10): d.ellipse((X(c) - 9, Y(r) - 9, X(c) + 9, Y(r) + 9), fill='#4f9585'); d.ellipse((X(c) - 4, Y(r) - 4, X(c) + 4, Y(r) + 4), fill='#0a3b32')
        d.text((X(c), Y(1) + 50), HOLES[c - 1][0], font=F(32), fill='#fff', anchor='mm')
    d.line((X(35), Y(BAR), X(1), Y(BAR)), fill='#fff', width=20); d.line((X(35), Y(BAR), X(1), Y(BAR)), fill='#111', width=14)
    d.rounded_rectangle((X(30) - 36, Y(3) - 34, X(6) + 36, Y(2) + 34), 8, outline='#fff', width=4)
    for k in range(1, 51): c, r = grey(k); d.ellipse((X(c) - 14, Y(r) - 14, X(c) + 14, Y(r) + 14), fill='#8fa8a0')
    def dot(c, r, k, col): x, y = X(c), Y(r); d.ellipse((x - 29, y - 29, x + 29, y + 29), fill=C.get(col, col), outline='#fff', width=4); d.text((x, y), str(k), font=F(34), fill=TC(col), anchor='mm')
    todo = [q for q in DIV if grey(q[0])[1] == 2]; assert len(todo) == 9
    for q in DIV:
        a = SLOT[q[0]] + 1
        if q not in todo: g = grey(q[0]); d.line((X(a), Y(IN), X(g[0]), Y(g[1])), fill='#8fa8a0', width=8); d.ellipse((X(a) - 14, Y(IN) - 14, X(a) + 14, Y(IN) + 14), fill='#8fa8a0')
        else:
            d.line((X(a), Y(IN), X(a), Y(IN - 1)), fill='#c8d4d0', width=26); n = DIV.index(q) + 1; dot(a, IN - 1, n, COL[n]); dot(*grey(q[0]), n, COL[n])
    for c, r, k in ((27, BAR, 'A'), (*grey(44), 'A'), (25, BAR, 'B'), (*grey(37), 'B')): dot(c, r, k, 'black')
    d.rounded_rectangle((X(5) - 25, Y(3) - 24, X(1) + 30, Y(3) + 24), 8, fill='#ff3040'); d.text(((X(5) + X(1)) / 2, Y(3)), 'red wire side', font=F(32), fill='#fff', anchor='mm')
    nm = lambda c: ('2nd ' if len(HOLES[c - 1]) > 1 else '') + HOLES[c - 1][0]
    for k, q in enumerate(todo):
        x, y = 70 + (k // 5) * 760, 860 + (k % 5) * 66; col = COL[DIV.index(q) + 1]; d.ellipse((x - 27, y - 27, x + 27, y + 27), fill=C.get(col, col), outline='#111', width=3); d.text((x, y), str(DIV.index(q) + 1), font=F(32), fill=TC(col), anchor='mm')
        d.text((x + 48, y), f'{col}:  {nm(SLOT[q[0]] + 1)}  to  {nm(grey(q[0])[0])}', font=F(40), fill='#111', anchor='lm')
    for k, (n, t) in enumerate((('A', 'GND: bar to 2nd A, row 3'), ('B', 'GND, insulated: bar to X, row 2'))):
        x, y = 1530, 860 + k * 66; d.ellipse((x - 27, y - 27, x + 27, y + 27), fill='#111'); d.text((x, y), n, font=F(32), fill='#fff', anchor='mm'); d.text((x + 48, y), t, font=F(40), fill='#111', anchor='lm')
    d.text((50, 1215), 'Coloured wires: from the lower pad you made (row 6) to the header row nearest the edge (row 2).', font=F(38), fill='#111')
    im.save(f'{OUT}/wiring_11_ribbon_wires.png')


def esp1_pic(only=None):
    """solder side: the 12 wires from the joined tops to ESP 1 and its GND, with lines around the screen plug"""
    S = 46; im, d = canvas(1800, 2560 if not only else 2330, 'Wires up to ESP 1' if not only else 'The last 4 wires to ESP 1', 'SOLDER side. The lines go around the screen plug and never touch it. Dull grey = leave it.' if not only else 'SOLDER side. The strip you already soldered is only shown as DONE.'); show = lambda n: not only or n in only
    X = lambda c: 60 + (37 - c) * S; Y = lambda r: 1980 - (r - 8) * S; TC = lambda c: '#fff' if c in ('black', 'brown', 'violet', 'blue', 'green', 'red') else '#111'
    COL = dict(zip(range(1, 13), 'brown red orange yellow green blue violet grey white brown red orange'.split()))         # one whole 10-wide strip (black = GND) + 3 wires of a second one
    d.rounded_rectangle((20, 160, 1785, Y(8) + 60), 14, fill='#0f7d68')
    for c in range(1, 38):
        for r in range(8, 47): d.ellipse((X(c) - 6, Y(r) - 6, X(c) + 6, Y(r) + 6), fill='#4f9585'); d.ellipse((X(c) - 3, Y(r) - 3, X(c) + 3, Y(r) + 3), fill='#0a3b32')
        d.text((X(c), Y(8) + 32), HOLES[c - 1][0], font=F(24), fill='#fff', anchor='mm')
    dull = lambda c, r: d.ellipse((X(c) - 11, Y(r) - 11, X(c) + 11, Y(r) + 11), fill='#8fa8a0')
    def dot(c, r, k, col): x, y = X(c), Y(r); d.ellipse((x - 21, y - 21, x + 21, y + 21), fill=C[col], outline='#fff', width=3); d.text((x, y), str(k), font=F(25), fill=TC(col), anchor='mm')
    d.line((X(35), Y(BAR), X(1), Y(BAR)), fill='#fff', width=16); d.line((X(35), Y(BAR), X(1), Y(BAR)), fill='#111', width=11)
    for c in range(2, 18): dull(c, 16)
    d.text(((X(2) + X(17)) / 2, Y(17.2)), 'screen plug: nothing new goes here', font=F(26), fill='#d5eee7', anchor='mm')
    col, row = {'L': 15, 'R': 5}, lambda i: 23 + i                                       # as built: LEFT in column O, RIGHT in column E, pin 1 in row 24
    d.rounded_rectangle((X(15) - 32, Y(row(22)) - 32, X(5) + 32, Y(24) + 32), 12, outline='#fff', width=3)
    d.text(((X(15) + X(5)) / 2, Y(40)), 'ESP 1', font=F(44), fill='#fff', anchor='mm'); d.text(((X(15) + X(5)) / 2, Y(39)), 'socket', font=F(28), fill='#d5eee7', anchor='mm')
    for side in 'LR':
        for i in range(1, 23):
            dull(col[side], row(i)); x = X(col[side]) + (34 if side == 'L' else -34)
            if (side, i) in {(q[4], q[5]) for q in DIV if q[3] == 1} | {('L', 22), ('L', 1), ('R', 1)}: d.text((x, Y(row(i))), f'{i}', font=F(28), fill='#ffe27a', anchor='lm' if side == 'L' else 'rm')
    used = {(a[2], a[3] + 1) for a in SCREEN}; path = {}                                # lanes: the rightmost wire turns off first, so none cross
    order = [n for n in range(1, 11)] + [12, 'G']; lane = {n: 17.6 + .32 * k for k, n in enumerate(order)}
    high = {n: 15.35 - .3 * (n - 1) for n in range(1, 11)} | {12: 12.65, 'G': 13.05}
    for n in order: j = 24.62 if n == 'G' else 2 * n; e = 22 if n == 'G' else DIV[n - 1][5]; path[n] = [(j, BAR if n == 'G' else TOP), (j, high[n]), (lane[n], high[n]), (lane[n], row(e)), (15, row(e))]
    path[11] = [(22, TOP), (22, 10.6), (.5, 10.6), (.5, row(5)), (5, row(5))]
    seg = [(n, *sorted((u, v))) for n, q in path.items() for u, v in zip(q, q[1:])]
    for n, u, v in seg:
        for m, g, h in seg:
            if str(n) < str(m): assert not (max(u[0], g[0]) <= min(v[0], h[0]) and max(min(u[1], v[1]), min(g[1], h[1])) <= min(max(u[1], v[1]), max(g[1], h[1]))), ('wires cross', n, m)
        assert not (u[1] <= 16 <= v[1] and 1.5 < u[0] < 17.5) or u[1] == v[1] != 16, ('over the screen plug', n)
    for n, q in path.items():
        if not show(n): continue
        q = [(X(c), Y(r)) for c, r in q]; c = 'black' if n == 'G' else COL[n]; d.line(q, fill='#fff' if n == 'G' else '#0a3b32', width=14, joint='curve'); d.line(q, fill=C[c], width=10, joint='curve')
    for n, q in enumerate(DIV, 1):
        a = SLOT[q[0]]; d.line((X(a), Y(TOP), X(a + 1), Y(TOP)), fill='#c8d4d0' if q[3] == 1 and show(n) else '#6f8f86', width=24)
        if q[3] == 1 and not show(n): dull(a + 1, TOP)
        elif q[3] == 1: assert (q[4], q[5]) not in used, q; dot(a + 1, TOP, n, COL[n]); dot(col[q[4]], row(q[5]), n, COL[n])
        else: dull(a + 1, TOP)
    d.text(((X(35) + X(26)) / 2, Y(13) - 4), 'these 5 go to ESP 2 later', font=F(26), fill='#d5eee7', anchor='mm')
    dot(24.62, BAR, 'G', 'black'); dot(col['L'], row(22), 'G', 'black')
    nm = lambda c: HOLES[c - 1][0]; y0 = Y(8) + 105
    for k in range(13) if not only else ():
        x, y = 60 + (k // 5) * 590, y0 + (k % 5) * 58; n = k + 1; c = COL.get(n, 'black'); d.ellipse((x - 23, y - 23, x + 23, y + 23), fill=C[c], outline='#111', width=3); d.text((x, y), str(n) if n < 13 else 'G', font=F(27), fill=TC(c), anchor='mm')
        if n < 13: q = DIV[k]; u = f'{nm(SLOT[q[0]])}+{nm(SLOT[q[0]] + 1)}  to  ' + ('left ' if q[4] == 'L' else 'RIGHT ') + str(q[5])
        else: u = 'GND bar  to  left 22'
        d.text((x + 40, y), f'{c}:  {u}' if n < 13 else u, font=F(34), fill='#111', anchor='lm')
    if only:
        for k, (n, u) in enumerate(((10, 'brown:  S+T  to  left 13'), (11, 'red:  U+V  to  RIGHT 5'), (12, 'orange:  W+X  to  left 20'), ('G', 'black:  GND bar  to  left 22'))):
            x, y = 60 + (k // 2) * 800, y0 + (k % 2) * 62; c = COL.get(n, 'black'); d.ellipse((x - 23, y - 23, x + 23, y + 23), fill=C[c], outline='#111', width=3); d.text((x, y), str(n), font=F(27), fill=TC(c), anchor='mm'); d.text((x + 40, y), u, font=F(38), fill='#111', anchor='lm')
        d.line((X(15.9), Y(row(4) - .4), X(15.9), Y(row(12) + .4)), fill='#fff', width=4); d.text((X(16.4), Y(row(8))), 'DONE', font=F(34), fill='#fff', anchor='rm'); d.text(((X(1) + X(18)) / 2, Y(13.2)), 'DONE', font=F(34), fill='#fff', anchor='mm')
        d.text((40, y0 + 130), 'Left 14 stays empty. On the red side, 5 is the empty pin right above the brown wire.', font=F(35), fill='#111')
        im.save(f'{OUT}/wiring_15_last_4_wires.png'); return
    for k, u in enumerate(('1 to 9 + black = one whole strip. 10, 11, 12 = brown, red, orange from a second one.', 'Pins are counted from the screen plug end. Left and right as you see them here.')): d.text((40, y0 + 315 + k * 52), u, font=F(35), fill='#111')
    im.save(f'{OUT}/wiring_12_to_esp1.png'); print('ESP 1: 12 wires, no pin shared with the screen')


def esp2_pic():
    """solder side: ESP 2 beside ESP 1, five signal wires straight up inside its socket, and GND"""
    S = 46; im, d = canvas(1800, 2420, 'ESP 2: socket and 6 wires', 'SOLDER side. ESP 2 sits left of ESP 1, same rows, USB the same way. Dull grey = leave it.')
    X = lambda c: 60 + (37 - c) * S; Y = lambda r: 1980 - (r - 8) * S; TC = lambda c: '#fff' if c in ('black', 'brown', 'violet', 'blue', 'green', 'red') else '#111'
    d.rounded_rectangle((20, 160, 1785, Y(8) + 60), 14, fill='#0f7d68'); row = lambda i: 23 + i; L2, R2 = 32, 22
    for c in range(1, 38):
        for r in range(8, 47): d.ellipse((X(c) - 6, Y(r) - 6, X(c) + 6, Y(r) + 6), fill='#4f9585'); d.ellipse((X(c) - 3, Y(r) - 3, X(c) + 3, Y(r) + 3), fill='#0a3b32')
        d.text((X(c), Y(8) + 32), HOLES[c - 1][0], font=F(24), fill='#fff', anchor='mm')
    def ball(c, r, z, col): d.ellipse((X(c) - z, Y(r) - z, X(c) + z, Y(r) + z), fill=col)
    def dot(c, r, k, col): x, y = X(c), Y(r); d.ellipse((x - 21, y - 21, x + 21, y + 21), fill=C[col], outline='#fff', width=3); d.text((x, y), str(k), font=F(25), fill=TC(col), anchor='mm')
    d.line((X(35), Y(BAR), X(1), Y(BAR)), fill='#fff', width=16); d.line((X(35), Y(BAR), X(1), Y(BAR)), fill='#111', width=11)
    for l, rr, t, k in ((15, 5, 'ESP 1', '#8fa8a0'), (L2, R2, 'ESP 2', '#e8c34a')):
        d.rounded_rectangle((X(l) - 32, Y(row(22)) - 32, X(rr) + 32, Y(24) + 32), 12, outline='#fff' if t == 'ESP 2' else '#8fa8a0', width=4); d.text(((X(l) + X(rr)) / 2, Y(39)), t, font=F(44), fill='#fff' if t == 'ESP 2' else '#8fa8a0', anchor='mm')
        for i in range(1, 23): ball(l, row(i), 11, k); ball(rr, row(i), 11, k)
    for c in range(2, 18): ball(c, 16, 11, '#8fa8a0')
    d.text((X(18.5), Y(27)), 'wires', font=F(26), fill='#d5eee7', anchor='mm'); d.text((X(18.5), Y(26.3)), 'to ESP 1', font=F(26), fill='#d5eee7', anchor='mm')
    d.rectangle((X(20.9), Y(44.4), X(16.2), Y(17.5)), outline='#8fa8a0', width=2); todo = [(n, q) for n, q in enumerate(DIV, 1) if q[3] == 2]; assert len(todo) == 5
    ln = {13: (26, 12.3), 14: (28, 12.3), 15: (29, 12.8), 16: (30, 13.5), 17: (31, 14.2)}; path = {n: [(2 * n, TOP), (2 * n, ln[n][1]), (ln[n][0], ln[n][1]), (ln[n][0], row(q[5])), (L2, row(q[5]))] for n, q in todo} | {'G': [(35, BAR), (36.9, BAR), (36.9, row(22)), (L2, row(22))]}; col = {n: q[1] for n, q in todo} | {'G': 'black'}
    seg = [(n, *sorted((u, v))) for n, q in path.items() for u, v in zip(q, q[1:])]
    for n, u, v in seg:
        for g, a, b in seg:
            if str(n) < str(g): assert not (max(u[0], a[0]) <= min(v[0], b[0]) and max(min(u[1], v[1]), min(a[1], b[1])) <= min(max(u[1], v[1]), max(a[1], b[1]))), ('wires cross', n, g)
    for n, q in enumerate(DIV, 1): a = SLOT[q[0]]; d.line((X(a), Y(TOP), X(a + 1), Y(TOP)), fill='#c8d4d0' if q[3] == 2 else '#6f8f86', width=24)
    for n, q in path.items(): z = [(X(c), Y(r)) for c, r in q]; d.line(z, fill='#fff' if n == 'G' else '#0a3b32', width=15, joint='curve'); d.line(z, fill=C[col[n]], width=11, joint='curve')
    for n, q in path.items(): dot(*q[0], n, col[n]); dot(*q[-1], n, col[n])
    for i in (1, 4, 5, 6, 7, 8, 21, 22): d.text((X(L2) + (34 if i in (1, 21, 22) else -34), Y(row(i))), str(i), font=F(28), fill='#ffe27a', anchor='lm' if i in (1, 21, 22) else 'rm')
    nm = lambda c: HOLES[c - 1][0]; y0 = Y(8) + 105
    for k, (n, q) in enumerate(todo + [('G', None)]):
        x, y = 60 + (k // 2) * 580, y0 + (k % 2) * 60; d.ellipse((x - 23, y - 23, x + 23, y + 23), fill=C[col[n]], outline='#111', width=3); d.text((x, y), str(n), font=F(27), fill=TC(col[n]), anchor='mm')
        d.text((x + 40, y), f'{q[1]}:  {nm(SLOT[q[0]])}+{nm(SLOT[q[0]] + 1)}  to  left {q[5]}' if q else 'GND bar  to  left 22', font=F(34), fill='#111', anchor='lm')
    for k, u in enumerate((f'Socket: left row in column 2nd {nm(L2)}, right row in column {nm(R2)}, both rows 24 to 45, like ESP 1.', 'Colours = the rest of the second strip. Left 21 is the 5V pin: leave it empty for now.')): d.text((40, y0 + 135 + k * 52), u, font=F(35), fill='#111')
    im.save(f'{OUT}/wiring_13_to_esp2.png'); print('ESP 2: 6 wires, none cross')


def header_pic():
    """both sides: how the 50-pin header, its notch, the cable and the two USB ends sit"""
    S = 44; W = 1760; im, d = canvas(W, 3390, 'How the header sits', 'Both pictures: 50-pin header at the bottom, USB up.')
    def side(top, last, back):
        X = lambda c: W / 2 + (19 - c if back else c - 19) * S; base = top + 60 + (last - 1) * S; Y = lambda r: base - (r - 1) * S
        d.rounded_rectangle((X(37 if back else 1) - 40, top, X(1 if back else 37) + 40, Y(1) + 70), 14, fill='#0f7d68')
        for c in range(1, 38):
            for r in range(1, last + 1): d.ellipse((X(c) - 6, Y(r) - 6, X(c) + 6, Y(r) + 6), fill='#4f9585'); d.ellipse((X(c) - 3, Y(r) - 3, X(c) + 3, Y(r) + 3), fill='#0a3b32')
            d.text((X(c), Y(1) + 46), HOLES[c - 1][0], font=F(24), fill='#fff', anchor='mm')
        a, b = sorted((X(6), X(30))); mid = (a + b) / 2; e = Y(1) + 70
        for k in range(50): x = a - 6 + (b - a + 12) * k / 49; d.line((x, Y(1.4), x, e + 170), fill='#e02020' if (k == 49 if back else k == 0) else ('#b9bdc2' if k % 2 else '#a7abb1'), width=17)
        if back: d.rectangle((a - 14, Y(1.4), b + 14, e), fill='#0f7d68')                                              # the cable is behind the board here
        for c in range(1, 38):
            if back: d.ellipse((X(c) - 6, Y(1) - 6, X(c) + 6, Y(1) + 6), fill='#4f9585'); d.text((X(c), Y(1) + 46), HOLES[c - 1][0], font=F(24), fill='#fff', anchor='mm')
        box = (a - 62, Y(3) - 44, b + 62, Y(2) + 44)
        if back:
            for x in range(int(box[0]), int(box[2]), 28): d.line((x, box[1], x + 15, box[1]), fill='#fff', width=4); [d.line((u, box[3], u + 15, box[3]), fill='#fff', width=4) for u in (x,) if abs(u - mid) > 70]
            for x in (box[0], box[2]): d.line((x, box[1], x, box[3]), fill='#fff', width=4)
            d.line((mid - 60, box[3], mid - 60, box[3] - 18, mid + 60, box[3] - 18, mid + 60, box[3]), fill='#35e06a', width=7)
        else: d.rounded_rectangle(box, 6, fill='#1d1f23', outline='#000', width=3); d.rectangle((box[0] + 16, box[1] + 14, box[2] - 16, box[3] - 14), fill='#34383f'); d.rectangle((mid - 60, box[3] - 18, mid + 60, box[3] + 3), fill='#35e06a')
        for k in range(1, 51):
            c, r = grey(k); z = 15; d.ellipse((X(c) - z, Y(r) - z, X(c) + z, Y(r) + z), fill='#e8c34a')
            if k in (1, 2, 49, 50): d.ellipse((X(c) - 20, Y(r) - 20, X(c) + 20, Y(r) + 20), fill='#e02020' if k == 1 else '#fff'); d.text((X(c), Y(r)), str(k), font=F(24), fill='#fff' if k == 1 else '#111', anchor='mm')
        tw = 360; ty = Y(4.6); d.rounded_rectangle((mid - tw, ty - 30, mid + tw, ty + 30), 8, fill='#35e06a'); d.text((mid, ty), 'NOTCH DOWN, to the edge (green)', font=F(38), fill='#111', anchor='mm')
        x = X(6) + (-1 if not back else 1) * 95; d.text((x, e + 100), 'red wire', font=F(38), fill='#e02020', anchor='rm' if not back else 'lm'); return X, Y
    d.text((50, 175), '1. PARTS side (ESPs, resistors and header on top, facing you)', font=F(42), fill='#111')
    X, Y = side(235, 47, False)
    for l, rr, n in ((15, 5, 'ESP 1'), (32, 22, 'ESP 2')):
        a, b = sorted((X(l), X(rr))); d.rounded_rectangle((a - 26, Y(45) - 40, b + 26, Y(24) + 60), 12, fill='#22262c'); mx = (a + b) / 2
        for i in range(24, 46): [d.ellipse((X(c) - 9, Y(i) - 9, X(c) + 9, Y(i) + 9), fill='#e8c34a') for c in (l, rr)]
        for u in (-85, 85): d.rounded_rectangle((mx + u - 50, Y(45) - 70, mx + u + 50, Y(45) + 30), 8, fill='#cfd3d8')
        d.text((mx, Y(42)), 'USB up', font=F(38), fill='#ffe27a', anchor='mm'); d.text((mx, Y(35)), n, font=F(50), fill='#fff', anchor='mm'); d.rounded_rectangle((mx - 110, Y(24) - 20, mx + 110, Y(24) + 52), 6, fill='#b9bdc2'); d.text((mx, Y(24) + 16), 'antenna', font=F(32), fill='#111', anchor='mm')
    for c in range(2, 18): d.rectangle((X(c) - 20, Y(16) - 20, X(c) + 20, Y(16) + 20), fill='#22262c'); d.ellipse((X(c) - 7, Y(16) - 7, X(c) + 7, Y(16) + 7), fill='#e8c34a')
    d.text(((X(2) + X(17)) / 2, Y(17.3)), 'screen plug', font=F(30), fill='#d5eee7', anchor='mm')
    for q in SLOT.values():
        for c, lo, k in ((q, BAR, '#4f9fd0'), (q + 1, IN, '#d9b98a')): d.line((X(c), Y(TOP), X(c), Y(lo)), fill='#ddd', width=4); d.rounded_rectangle((X(c) - 12, Y(TOP - .5), X(c) + 12, Y(lo + .5)), 6, fill=k)
    y = 235 + 60 + 46 * S + 70 + 240; d.text((50, y), '2. SOLDER side (what you look at while soldering), header is on the other side', font=F(42), fill='#111')
    side(y + 65, 9, True); im.save(f'{OUT}/wiring_14_header_direction.png')


def tenner_pic():
    """solder side: the whole second 10-wide strip, every wire to its place on both ESPs"""
    S = 46; im, d = canvas(1800, 2700, 'Second strip, 5V rail and power plug', 'SOLDER side, 50-pin header at the bottom. Dull grey = leave it.')
    X = lambda c: 60 + (37 - c) * S; Y = lambda r: 2100 - (r - 8) * S; TC = lambda c: '#fff' if c in ('black', 'brown', 'violet', 'blue', 'green', 'red') else '#111'; row = lambda i: 23 + i; nm = lambda c: HOLES[c - 1][0]
    COL = 'brown red orange yellow green blue violet grey white black black black white grey'.split(); at = {('L', 1): 15, ('R', 1): 5, ('L', 2): 32, ('R', 2): 22}
    d.rounded_rectangle((20, 160, 1785, Y(8) + 60), 14, fill='#0f7d68')
    for c in range(1, 38):
        for r in range(8, 49): d.ellipse((X(c) - 6, Y(r) - 6, X(c) + 6, Y(r) + 6), fill='#4f9585'); d.ellipse((X(c) - 3, Y(r) - 3, X(c) + 3, Y(r) + 3), fill='#0a3b32')
        d.text((X(c), Y(8) + 32), nm(c), font=F(24), fill='#fff', anchor='mm')
    dull = lambda c, r: d.ellipse((X(c) - 11, Y(r) - 11, X(c) + 11, Y(r) + 11), fill='#8fa8a0')
    d.line((X(35), Y(BAR), X(1), Y(BAR)), fill='#d5eee7', width=16); d.line((X(35), Y(BAR), X(1), Y(BAR)), fill='#444', width=10); d.text((X(9), Y(BAR) - 26), 'GND bar', font=F(26), fill='#fff', anchor='mm')
    for c in range(2, 18): dull(c, 16)
    d.text(((X(2) + X(17)) / 2, Y(17.2)), 'screen plug', font=F(26), fill='#d5eee7', anchor='mm')
    for e in (1, 2):
        l, r = at['L', e], at['R', e]; d.rounded_rectangle((X(l) - 32, Y(45) - 32, X(r) + 32, Y(24) + 32), 12, outline='#fff', width=4); d.text(((X(l) + X(r)) / 2, Y(39)), f'ESP {e}', font=F(48), fill='#fff', anchor='mm')
        for k in range(1, 23): dull(l, row(k)); dull(r, row(k))
    PRINT = {'L': '3V3 3V3 RST 4 5 6 7 15 16 17 18 8 3 46 9 10 11 12 13 14 5V GND'.split(), 'R': 'GND TX RX 1 2 42 41 40 39 38 37 36 35 0 45 48 47 21 20 19 GND GND'.split()}
    for e in (1, 2): m = (X(at['L', e]) + X(at['R', e])) / 2; d.text((m + 25, Y(43)), 'USB this end', font=F(34), fill='#ffe27a', anchor='mm'); d.text((m, Y(22.4)), 'antenna this end', font=F(28), fill='#ffe27a', anchor='mm') if e == 1 else None
    for e in (1, 2): d.text((X(at['R', e]) - 26, Y(row(2))), 'TX: leave it', font=F(26), fill='#ff9a9a', anchor='rm')
    end = {n: (at[DIV[n - 1][4], DIV[n - 1][3]], row(DIV[n - 1][5])) for n in range(10, 18)}; w = {}
    ln = {10: (20.0, 12.6), 12: (20.5, 12.6), 13: (26, 12.3), 14: (28, 12.3), 15: (29, 12.8), 16: (30, 13.5), 17: (31, 14.2)}
    for k, n in enumerate(range(10, 18)): w[k] = [(22, TOP), (22, 10.6), (.5, 10.6), (.5, end[11][1]), end[11]] if n == 11 else [(2 * n, TOP), (2 * n, ln[n][1]), (ln[n][0], ln[n][1]), (ln[n][0], end[n][1]), end[n]]
    w[10] = [(35, BAR), (36.6, BAR), (36.6, 47), (35, 47)]; w[11] = [(35, 47), (35, row(22)), (32, row(22))]; w[8] = [(32, row(21)), (31, row(21)), (31, 47)]; w[12] = [(15, row(21)), (14, row(21)), (14, 47)]; w[13] = [(34, 47), (14, 47)]; w[9] = [(24.8, BAR), (24.8, 13.1), (21, 13.1), (21, row(22)), (15, row(22))]
    seg = [(n, *sorted((u, v))) for n, q in w.items() for u, v in zip(q, q[1:])]
    for n, u, v in seg:
        for m, g, h in seg:
            if n < m and not ({u, v} & {g, h}) and (n, m) != (8, 13): assert not (max(u[0], g[0]) <= min(v[0], h[0]) and max(min(u[1], v[1]), min(g[1], h[1])) <= min(max(u[1], v[1]), max(g[1], h[1]))), ('wires cross', COL[n], COL[m])
    for n, q in enumerate(DIV, 1): a = SLOT[q[0]]; d.line((X(a), Y(TOP), X(a + 1), Y(TOP)), fill='#c8d4d0' if n > 9 else '#6f8f86', width=24)
    d.text(((X(1) + X(18)) / 2, Y(13.1)), 'DONE', font=F(32), fill='#fff', anchor='mm')
    d.line((X(34), Y(47), X(14), Y(47)), fill='#c01818', width=24); d.line((X(34), Y(47), X(14), Y(47)), fill='#eef2f4', width=12); d.text(((X(34) + X(14)) / 2, Y(48)), '5V RAIL: bare wire in row 47, row 46 stays empty', font=F(30), fill='#fff', anchor='mm')
    for k, q in w.items():
        if k == 13: continue
        z = [(X(c), Y(r)) for c, r in q]; d.line(z, fill='#c01818' if k in (8, 12) else '#fff' if k > 8 else '#0a3b32', width=15, joint='curve'); d.line(z, fill=C[COL[k]], width=10, joint='curve')
    def dot(x, y, k, z=21): d.ellipse((x - z, y - z, x + z, y + z), fill=C[COL[k]], outline='#fff' if z < 23 else '#111', width=3); d.text((x, y), str(k + 1), font=F(25 if z < 23 else 28), fill=TC(COL[k]), anchor='mm')
    for k, q in w.items():
        if k < 11: dot(X(q[0][0]), Y(q[0][1]), k); dot(X(q[-1][0]), Y(q[-1][1]), k)
    dot(X(32), Y(row(22)), 10); dot(X(15), Y(row(21)), 8); dot(X(14), Y(47), 8)
    d.rounded_rectangle((X(35) - 27, Y(47) - 27, X(34) + 27, Y(47) + 27), 6, fill='#22262c', outline='#ffe27a', width=5); d.text((X(35), Y(47)), '-', font=F(44), fill='#fff', anchor='mm'); d.text((X(34), Y(47)), '+', font=F(40), fill='#ff5a5a', anchor='mm'); d.text((X(37) - 20, Y(48)), 'plug', font=F(30), fill='#ffe27a', anchor='lm')
    for l, x, a, ks in ((15, 34, 'lm', (4, 5, 12, 13, 14)), (15, 66, 'lm', (20, 21, 22)), (5, -34, 'rm', (1, 5)), (32, -34, 'rm', (4, 5, 6, 7, 8)), (32, 66, 'lm', (21, 22))):
        for k in ks: d.text((X(l) + x, Y(row(k))), str(k), font=F(28), fill='#ffe27a', anchor=a)
    y0 = Y(8) + 105
    for k in range(11):
        x, y = 60 + (k // 6) * 850, y0 + (k % 6) * 56; dot(x, y, k, 24)
        if k < 8: q = DIV[k + 9]; u = f'{nm(SLOT[q[0]])}+{nm(SLOT[q[0]] + 1)}  to  ESP {q[3]} ' + ('left ' if q[4] == 'L' else 'RIGHT ') + str(q[5]) + f'  (says {PRINT[q[4]][q[5] - 1]})'
        else: u = ('2 short bits, rail  to  left 21 on both (5V)', 'GND bar  to  ESP 1 left 22 (GND)', 'GND bar  to  plug -  to  ESP 2 left 22 (GND)')[k - 8]
        d.text((x + 42, y), f'{COL[k]}:  {u}', font=F(33), fill='#111', anchor='lm')
    d.text((40, y0 + 345), 'Plug: + is the end of the rail (2nd H), - is 2nd I. Molex red to +, Molex black to -. NOT yet.', font=F(36), fill='#111')
    d.text((40, y0 + 397), 'With the rail in: only ONE USB cable at a time, and never USB and Molex together.', font=F(36), fill='#111')
    im.save(f'{OUT}/wiring_16_whole_strip.png'); print('second strip: 10 wires, none cross')


check_div(); screen_pic(); screen_map(); div_pic(); div_parts_pic(); ribbon_pic(); esp1_pic(); esp1_pic((10, 11, 12, 'G')); esp2_pic(); header_pic(); tenner_pic()
