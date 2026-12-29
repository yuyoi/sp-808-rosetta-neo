"""Look at the touch screen and tap it over Wi-Fi, no screen needed.  python pc/neo_tap.py sp808-screen.local out_dir "tap 40 215" shot "key B0" "wait 500" ...
tap X Y [ms], drag X Y X2 Y2, key HEX [ms], cut N, note CH N [ms], theme N, wait MS, shot [name]. Prints every line of text the panel says."""
import asyncio, os, sys, urllib.request
import websockets
from PIL import Image
ip, out, todo = sys.argv[1], sys.argv[2], sys.argv[3:]; os.makedirs(out, exist_ok=True); shots = 0


def shot(name):
    b = urllib.request.urlopen('http://%s/screen' % ip, timeout=8).read(); im = Image.new('RGB', (400, 240)); px = []
    for i in range(0, len(b), 2): v = b[i] << 8 | b[i + 1]; px.append(((v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31))
    im.putdata(px); im.save(os.path.join(out, name + '.png')); print('shot', name)


async def main():
    global shots
    async with websockets.connect('ws://%s:81/' % ip, max_size=None) as ws:
        async def listen():
            async for m in ws:
                if isinstance(m, str): print('panel:', m)
        t = asyncio.create_task(listen()); w = lambda ms: asyncio.sleep(ms / 1000); send = lambda *a: ws.send(bytes(a)); touch = lambda x, y, d: send(3, x & 255, x >> 8, y, d)
        await w(300)
        for s in todo:
            a = s.split(); c = a[0]; n = [int(x, 16) if c == 'key' and i == 0 else x if c == 'shot' else int(x, 16) if c == 'burst' and i == 0 else int(x) for i, x in enumerate(a[1:])]
            if c == 'tap': await touch(n[0], n[1], 1); await w(n[2] if len(n) > 2 else 90); await touch(n[0], n[1], 0); await w(150)
            elif c == 'drag':
                await touch(n[0], n[1], 1)
                for k in range(1, 11): await w(40); await touch(n[0] + (n[2] - n[0]) * k // 10, n[1] + (n[3] - n[1]) * k // 10, 2)
                await touch(n[2], n[3], 0); await w(100)
            elif c == 'down': await touch(n[0], n[1], 1); await w(150)
            elif c == 'up': await touch(0, 0, 0); await w(100)
            elif c == 'key': await send(1, n[0], 1); await w(n[1] if len(n) > 1 else 90); await send(1, n[0], 0); await w(150)
            elif c == 'burst':                                               # burst HEX times down-ms up-ms
                for _ in range(n[1]): await send(1, int(a[1], 16), 1); await w(n[2]); await send(1, int(a[1], 16), 0); await w(n[3])
            elif c == 'cut': await send(2, n[0]); await w(1200)
            elif c == 'note': await send(0x90 | n[0], n[1], 100); await w(n[2] if len(n) > 2 else 300); await send(0x80 | n[0], n[1], 0)
            elif c == 'theme': await ws.send('theme %d' % n[0]); await w(250)
            elif c == 'wait': await w(n[0])
            elif c == 'shot': shots += 1; await asyncio.to_thread(shot, n[0] if n else '%02d' % shots)
        t.cancel()
asyncio.run(main())
