"""bench test without the SP-808: send one captured LCD picture (34 rows x 24 bytes, pickled) to the panel over USB. python feed.py COM7 picture.pkl"""
import sys,pickle,time,serial
f=pickle.load(open(sys.argv[2],'rb')); s=serial.Serial(); s.port=sys.argv[1]; s.baudrate=115200; s.timeout=3; s.dtr=s.rts=False; s.open();   # DTR/RTS off: opening the port must not restart the ESP
time.sleep(.3); s.reset_input_buffer()
s.write(b'F'+b''.join(f[r*24:r*24+23] for r in range(34))); print(s.readline().decode(errors='replace').strip()); s.write(b'?'); print(s.readline().decode(errors='replace').strip())
