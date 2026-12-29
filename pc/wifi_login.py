"""Gives an ESP the house Wi-Fi over USB. The login is kept only in the ESP and never shown.
python wifi_login.py COM12               asks for name and password (hidden)
python wifi_login.py COM12 some_file.h   takes them from a file of your own (WIFI_SSID / WIFI_PASSWORD, then WIFI_SSID2 / WIFI_PASSWORD2)"""
import getpass, re, sys, time, serial


def logins():
    if len(sys.argv) < 3: return [(input('Wi-Fi name (2.4 GHz): ').strip(), getpass.getpass('Password (stays hidden): '))]
    d = dict(re.findall(r'(?m)^\s*#define\s+(\w+)\s+"([^"\n]+)"', open(sys.argv[2], encoding='utf-8').read()))
    r = [(d['WIFI_SSID' + n], d['WIFI_PASSWORD' + n]) for n in ('', '2') if 'WIFI_SSID' + n in d and 'WIFI_PASSWORD' + n in d]
    print('%d login(s) in the file' % len(r)); return r


def give(s, name, pw):
    end = time.time() + 25; sent = False
    while time.time() < end:
        try:
            if not s.is_open: s.open(); time.sleep(.3)
            if not sent: s.reset_input_buffer(); s.write(('home\t%s\t%s\n' % (name, pw)).encode()); sent = True
            l = s.readline().decode(errors='replace').strip()
        except (serial.SerialException, OSError): s.close(); time.sleep(.5); continue      # it restarts after saving
        if 'http://' in l: print(l); return True
        if l.startswith('home:') and pw not in l: print(l)
    return False


s = serial.Serial(); s.port = sys.argv[1]; s.baudrate = 115200; s.timeout = 1; s.dtr = s.rts = False   # DTR/RTS off: opening the port must not restart the ESP
for i, (n, p) in enumerate(logins(), 1):
    print('trying login', i, '...')
    if give(s, n, p): print('DONE, it is on the Wi-Fi'); break
else: print('no connection: wrong name or password, or the network is not 2.4 GHz')
