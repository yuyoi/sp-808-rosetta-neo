"""Lock the screen's ESP to this PC: after that it only takes signed updates, for itself and for the SP-808. Needed before LAB > UPDATE is left on AUTO,
because then nobody presses YES any more. Needs: pip install cryptography

    python pc/sign.py lock sp808-screen.local                       makes a key on this PC (once) and gives its public half to the ESP
    python pc/sign.py flash sp808-screen.local sp808_panel.ino.bin  a new program for the locked ESP; os_update.py signs by itself

The private key stays in .rosetta/sp808_sign.pem in your user folder. Keep a copy. Without it only USB opens the ESP again: home<TAB>unlock"""
import os, sys, urllib.error, urllib.request
FILE = os.environ.get('ROSETTA_KEY') or os.path.join(os.path.expanduser('~'), '.rosetta', 'sp808_sign.pem')


def key(make=False):
    from cryptography.hazmat.primitives import serialization as s
    from cryptography.hazmat.primitives.asymmetric import ec
    if not os.path.exists(FILE):
        if not make: return None
        k = ec.generate_private_key(ec.SECP256R1()); os.makedirs(os.path.dirname(FILE), exist_ok=True)
        with open(os.open(FILE, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600), 'wb') as f: f.write(k.private_bytes(s.Encoding.PEM, s.PrivateFormat.PKCS8, s.NoEncryption()))
    return s.load_pem_private_key(open(FILE, 'rb').read(), None)


def public(k):
    from cryptography.hazmat.primitives import serialization as s
    return k.public_key().public_bytes(s.Encoding.DER, s.PublicFormat.SubjectPublicKeyInfo).hex()


def header(data):                                             # {} without a key: an ESP without a lock takes it like that
    if not os.path.exists(FILE): return {}
    from cryptography.hazmat.primitives import hashes
    from cryptography.hazmat.primitives.asymmetric import ec
    return {'X-Sign': key().sign(data, ec.ECDSA(hashes.SHA256())).hex()}


def post(url, data=None, timeout=60, more={}):                         # data = a file, sent like a web page does it
    b = b'--rosetta'; h = {'X-Rosetta': '1'} | more; body = b''
    if data is not None: body = b + b'\r\nContent-Disposition: form-data; name="f"; filename="f"\r\nContent-Type: application/octet-stream\r\n\r\n' + data + b'\r\n' + b + b'--\r\n'; h |= {'Content-Type': 'multipart/form-data; boundary=rosetta'} | header(data)
    try: return urllib.request.urlopen(urllib.request.Request(url, body, h, method='POST'), timeout=timeout).read().decode()
    except urllib.error.HTTPError as e: sys.exit(e.read().decode())


if __name__ == '__main__':
    if len(sys.argv) == 3 and sys.argv[1] == 'lock':
        p = public(key(True)); at = 'http://%s/lock?key=%s' % (sys.argv[2], p); h = header(p.encode()); print(post(at + '&try=1', more=h)); print(post(at, more=h))
    elif len(sys.argv) == 4 and sys.argv[1] == 'flash': print(post('http://%s/update' % sys.argv[2], open(sys.argv[3], 'rb').read()))
    else: sys.exit(__doc__)
