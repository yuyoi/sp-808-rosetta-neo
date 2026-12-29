"""Send an update for the SP-808 itself over Wi-Fi, no card needed (Rosetta v2.18 or newer with the Neo patch, colour 6 or newer).

    python wu_pack.py running.PRG new.PRG update.wup             first make the file; wu_pack.py is in tools of the Rosetta Legacy repo
    python os_update.py sp808-screen.local update.wup            then send it, and press YES on the SP-808

running.PRG must be exactly the patched file that runs on the SP-808 now, new.PRG the new one, patched too. The SP-808 checks both and refuses a wrong one.
Home menu, nothing playing. Leave the power on from YES until the home menu is back."""
import sys, time, urllib.request
if len(sys.argv) != 3: sys.exit(__doc__)
host, d = 'http://' + sys.argv[1], open(sys.argv[2], 'rb').read()
def ask(data=None):
    b = b'--rosetta'; body = b + b'\r\nContent-Disposition: form-data; name="f"; filename="update.wup"\r\nContent-Type: application/octet-stream\r\n\r\n' + data + b'\r\n' + b + b'--\r\n' if data else None
    r = urllib.request.Request(host + '/os', body, {'X-Rosetta': '1', 'Content-Type': 'multipart/form-data; boundary=rosetta'} if data else {}); return urllib.request.urlopen(r, timeout=8).read().decode()
if d[:4] != b'\xF0\x7D\x08\x10': sys.exit('That is not a .wup file')
try: print(ask(d))
except urllib.error.HTTPError as e: sys.exit(e.read().decode())
old, t = None, time.time()
while time.time() - t < 1800:
    try: a = ask().split('\n')
    except OSError: time.sleep(1); continue
    w = a[1].split(); step, block, of = int(w[1]), int(w[5]), int(w[7]); say = a[0] + (' %d of %d' % (block, of) if step == 3 else '')
    if say != old: print('%4d s  %s' % (time.time() - t, say), flush=True); old = say
    if step == 7 and w[11] == '80/01' and w[15] == '00000000' and time.time() - t < 60: time.sleep(.4); continue      # the second half of its CRC-32 comes a moment later
    if step == 7: print('running on the SP-808: %s, unit says %s' % (w[15], w[11])); sys.exit(1)
    if step == 6: sys.exit(0)
    time.sleep(.4)
sys.exit('no end after half an hour')
