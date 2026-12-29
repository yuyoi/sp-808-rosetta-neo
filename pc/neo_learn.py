"""Teach the panel what the Rosetta home menu looks like: walks the tiles on the real unit and prints home.h.  python pc/neo_learn.py sp808-screen.local > firmware/sp808_panel/home.h
Run it again when a new Rosetta version draws the home menu differently. It presses only EXIT, LEFT and RIGHT."""
import asyncio, sys, time
import websockets
TILES = ['MPC', 'LOOP', 'KEYS', 'S-EDIT', 'DDS-DSP', 'ROUTING', 'LAB', 'MFX', 'SYS']; EXIT, LEFT, RIGHT = 0xB0, 0x72, 0x73


def look(cells):                                     # the 138 x 32 dots, without the number line and the colour bits (FNV-1a)
    h = 0x811C9DC5
    for b in cells[2 * 23:]: h = ((h ^ (b & 63)) * 0x01000193) & 0xFFFFFFFF
    return h


async def main(ip):
    now = [0, 0.0]
    async with websockets.connect('ws://%s:81/' % ip, max_size=None) as ws:
        async def listen():
            async for m in ws:
                if isinstance(m, bytes) and len(m) == 782:
                    h = look(m)
                    if h != now[0]: now[:] = [h, time.time()]
        t = asyncio.create_task(listen()); await asyncio.sleep(.5)

        async def press(c, wait=.45):                # True = the picture became another one and stayed so
            old = now[0]; await ws.send(bytes([1, c, 1])); await asyncio.sleep(.07); await ws.send(bytes([1, c, 0])); end = time.time() + wait
            while time.time() < end and not (now[0] != old and time.time() - now[1] > .15): await asyncio.sleep(.01)
            return now[0] != old

        async def until_still(c):
            for _ in range(24):
                if not await press(c) and not await press(c): return
            sys.exit('the picture never stands still')

        async def step(c):
            for _ in range(4):
                if await press(c): return now[0]
            sys.exit('no answer to the button')
        await until_still(EXIT); await until_still(LEFT); n = len(TILES); seen = [now[0]]
        for i in range(1, n): seen.append(await step(RIGHT))
        for i in range(n - 2, -1, -1):
            if await step(LEFT) != seen[i]: sys.exit('%s looks different on the way back: run it again' % TILES[i])
        t.cancel()
    if len(set(seen)) != n: sys.exit('two tiles look the same')
    print('// Made by neo_learn.py from the real unit: the home menu of Rosetta v2.11 with each tile selected (hash of the 138 x 32 dots).\n#pragma once\n#include <stdint.h>')
    print('static const uint32_t HOME[] = {\n' + '\n'.join('  0x%08X,  // %d %s' % (h, i, TILES[i]) for i, h in enumerate(seen)) + '\n};\nconstexpr int HOME_TILES = sizeof HOME / sizeof *HOME;')
asyncio.run(main(sys.argv[1]))
