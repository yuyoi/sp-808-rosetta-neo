"""Send MIDI to the SP-808 over Wi-Fi, through ESP 1:  python sp808_wifi_midi.py sp808-screen.local PAD1 [ms]   or   ... SYSTEM   or   ... 9F1020"""
import socket, sys, time
KEYS = dict(PADBANK=0x20, UP=0x70, DOWN=0x71, LEFT=0x72, RIGHT=0x73, EXIT=0xB0, ENTER=0xB1, SONG=0x80, SYSTEM=0x81, SAMPLE=0x82,
            **{'PAD%d' % (i + 1): 0x10 + i for i in range(16)}, **{'LOC%d' % (i + 1): 0x40 + i for i in range(4)})
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); to = (sys.argv[1], 8809); what = sys.argv[2].upper(); ms = int(sys.argv[3]) if len(sys.argv) > 3 else 120
if what in KEYS:
    c = KEYS[what]; ch = 15 if c < 0x80 else 14
    s.sendto(bytes((0x90 | ch, c & 127, 32)), to); time.sleep(ms / 1000); s.sendto(bytes((0x80 | ch, c & 127, 0)), to)
else: s.sendto(bytes.fromhex(what), to)
