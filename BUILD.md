# Building SP-808 Rosetta Neo

This describes the one board that exists. Measure before you trust it on your own unit.

## Read first

- **Never plug in USB while the SP-808's 5 V feeds the board.** The ESP boards pass USB power straight into the Roland. One of the two, never both.
- With both ESPs joined by the 5 V rail: only **one** USB cable at a time.
- **Not for a unit with Roland's SP808-OP1 (SCSI) board.**
- The 50-pin bus is 5 V. **No line goes to an ESP without its divider.**
- Keep a copy of your card before you change the OS.

## Parts

- 2 x ESP32-S3 board, 16 MB flash and 8 MB PSRAM (N16R8), 2 x 22 pins
- 3.0" 400 x 240 parallel touch screen, OPEN-SMART, chip **R61509V**, 3.3 V, 16 pins
- Perfboard 10 x 15 cm
- 17 x 1k and 17 x 2.2k resistors
- 2 x 25 pin header and a 50-way ribbon cable for the option slot (CN6)
- 4 x 22-pin and 1 x 16-pin sockets or headers, thin ribbon wire, a 5 V plug

## 1. The 17 dividers

Each line: **1k** from the SP-808 to the ESP pin, **2.2k** from the ESP pin to GND. 5 V becomes 3.4 V.

| CN6 pin | Signal | ESP pin |
|---|---|---|
| 21, 23, 25, 27 | D8, D10, D12, D14 | ESP 1 GPIO 4, 5, 6, 7 |
| 22, 24, 26, 28 | D9, D11, D13, D15 | ESP 1 GPIO 16, 17, 18, 8 |
| 29 | A0 | ESP 1 GPIO 15 |
| 34 | CS4 | ESP 1 GPIO 3 |
| 36 | RD | ESP 1 GPIO 2 |
| 38 | HWR | ESP 1 GPIO 14 |
| 39 | ELRCK, sample clock | ESP 2 GPIO 15 |
| 41 | EBCK, bit clock | ESP 2 GPIO 6 |
| 45 | EDA0, track pair | ESP 2 GPIO 5 |
| 46 | EDA1, track pair | ESP 2 GPIO 7 |
| 47 | EDA2, track C | ESP 2 GPIO 4 |
| 37, 44 | GND | GND on both |

Drawings, made for the first board (the notes on them are to its builder):

1. [Dividers, parts side](wiring/wiring_10_dividers_parts_side.png)
2. [50-pin header to the dividers](wiring/wiring_9_50pin_to_esp1.png)
3. [Which way the header goes](wiring/wiring_14_header_direction.png). Find pin 1 with a meter.
4. [Wires to ESP 1](wiring/wiring_12_to_esp1.png)
5. [Wires to ESP 2, 5 V rail and plug](wiring/wiring_16_whole_strip.png)

`python wiring/wiring.py` draws them again and checks them against the pins in the firmware.

## 2. The screen

| screen | GND | 3V3 | CS | RS | WR | RD | RST | LED | DB0 | DB1 | DB2 | DB3 | DB4 | DB5 | DB6 | DB7 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| ESP 1 GPIO | GND | 3V3 | 9 | 10 | 11 | 12 | 13 | **GND** | 38 | 39 | 40 | 41 | 42 | 48 | 47 | 1 |

- LED to GND = light on. The screen takes **3.3 V only**.
- Drawings: [the wires](wiring/wiring_2_screen.png), [on the board](wiring/wiring_6_screen_only.png).
- White screen: the cable is driven too hard or too fast. The firmware already uses the weakest drive and a slower pace.

## 3. Power

The option slot has no supply pin for this. The 5 V comes from inside the SP-808 through a plug: + to the 5 V rail, - to GND.
**Measure the plug first.** The same connectors also carry +15 V and -15 V.

## 4. Programs on the ESPs

A click-to-install **Rosetta ESP Flasher** is planned. Until then:

1. Install [Arduino CLI](https://arduino.github.io/arduino-cli/) and the `esp32:esp32` core (built with 3.3.11).
2. **SP-808 off, its 5 V plug out.** Plug one ESP into USB.
3. ESP 1: `firmware\sp808_panel\build.ps1 -Port COM7`. ESP 2: `firmware\audio_tap\build.ps1 -Port COM8`. Use your own port numbers.
4. The PC does not see the board? Hold BOOT, tap RST, let go of BOOT.
5. Wi-Fi: `python pc\wifi_login.py COM7`. It asks for the name and password, and they are kept only in the ESP. 2.4 GHz only.

After that, updates go over Wi-Fi: open `http://sp808-screen.local/update` (ESP 1) or `http://sp808.local/update` (ESP 2), or use `build.ps1 -Wifi sp808-screen.local`.
A program for the other board is refused, and one that does not start is dropped again.
**The update page has no password:** anyone on your Wi-Fi can use it, until you lock the board to your PC:

```
pip install cryptography
python pc/sign.py lock sp808-screen.local
python pc/sign.py flash sp808-screen.local firmware/build/sp808_panel.ino.bin
```

- `lock` makes a key on your PC and gives its public half to the ESP. After that the ESP only takes updates signed with it, for itself and for the SP-808
- `flash` is the way in for a new program then. The web page and `build.ps1 -Wifi` are refused
- Keep a copy of `.rosetta/sp808_sign.pem` from your user folder, and don't give it to anybody. If it is lost, only USB opens the ESP again: send `home<TAB>unlock`, with the 5 V plug from the SP-808 **off**

## 5. Check the wires before the OS

SP-808 on, ESPs powered from its 5 V, USB out. Open `http://sp808-screen.local/status`. Every line has to show movement.
CS4 and the picture stay quiet until the new OS file is in.

## 6. The OS file

You need a finished Rosetta file, see [Rosetta Legacy](https://github.com/yuyoi/Sp-808-rosetta-looper-OS-). Tested on a unit with v2.23. After an update to v2.20 or older the SP-808 starts without its disk (seen after every update we did with a ZuluIDE): switch it off and on once. v2.21 finds the disk by itself, a few seconds after the home menu.

**ZuluIDE: install its newest firmware first.** With the one from August 2024 our SP-808EX stood still for 1 to 6 seconds now and then, and the ZuluIDE's log was full of "stuck at busy". With 2026.12.28 both were gone.

```
python -I os/os_patch.py SP808.PRG out/SP808.PRG
```

- Put the new file on the disk and hold **HOLD** at power-on to install it.
- It also switches on the separate outputs for tracks A to C.

**Do this first: a rescue copy.** With a full copy of your card as a file:

```
python -I os/rescue_card.py card.img SP808.PRG card_new.img
```

It puts the OS you name in the place where the SP-808's boot ROM looks for a rescue copy, and also as `SP808.PRG` on the disk. Your songs are kept. Write `card_new.img` back to the card.
If an update ever goes wrong, power on with the **EFFECTS button above fader B** held. This saved the first unit.

### Later updates: over Wi-Fi

From Rosetta v2.18 on. The first time still goes over the card. Keep every patched file you install: the next update is made against it.

```
python wu_pack.py running.PRG new.PRG update.wup
python pc/os_update.py sp808-screen.local update.wup
```

- `wu_pack.py` is in `tools` of Rosetta Legacy. Both files have to be patched with `os_patch.py` first
- Home menu, nothing playing. The question comes up on the SP-808: press YES there. The samples in its memory are given up for the update
- **Save your song by hand first.** If the version that runs now is v2.22 or older, the update does not save the song's changes
- The SP-808 checks the whole new OS before it writes. A wrong or damaged file, NO, or a lost connection changes nothing
- **Leave the power on from YES until the home menu is back.** A power cut during the writing is the same risk as with the card. The way back is the rescue copy, or Roland's update over MIDI

**Without YES (Rosetta v2.23 on).** LAB > UPDATE > OVER WI-FI on AUTO: the question counts down from 10 and goes on by itself, NO stops it. It saves the song first, and stops if that fails. With a protected song or no disk it asks as before.

- The row is back on ASK at every power-on. `os_patch.py --auto` makes a file that starts with AUTO
- **Lock the ESP first (step 4).** Without the lock anyone on your Wi-Fi could then put a new OS on your SP-808. A MIDI cable goes past the ESP and its lock
- The countdown is only tested in the emulator so far

## 7. Use it

- **Phone, tablet or PC: `http://sp808-screen.local`**. Pads, all buttons, a piano, the shortcuts, and the touch screen itself. Up to five at once
- PC keyboard: pads are `Z X C V`, `A S D F`, `Q W E R`, `1 2 3 4`. Arrows, Enter and Esc work too
- **MIX:** the SP-808's own mixer, plus LISTEN and RECORD for the outputs A and B. The values come from the SP-808 itself. A dash means: this one has not come in yet, or the OS file has an older picture output that does not send them
- Everything sounds slow and low? VARI is on. Press VARI once
- Touch screen: tap it once, then the middle of the four crosses. After that it knows where your finger is
- On LIVE the edges of the picture are the arrow keys
- **The page has no password:** anyone on your Wi-Fi can press the buttons
- The shortcuts know the home menu of Rosetta v2.11 to v2.18. Another version that draws it differently: `python pc/neo_learn.py sp808-screen.local`
- Press a button from the PC: `python pc/sp808_wifi_midi.py sp808-screen.local PAD1`
- Record tracks A, B and C: `python pc/audio_rec.py take1 --wifi sp808.local --seconds 10` writes `take1_A.wav`, `take1_B.wav` and `take1_C.wav`, all the same length: put them at the same spot in your DAW

## Tests

They need your own Roland boot ROM and a memory copy of a running unit, which are not in here.
`os/test_os_patch.py` (picture and MIDI), `os/test_update.py` (the OS updates itself), `os/test_rescue.py` (the rescue copy).
**Run all three on every new OS file before it goes on a card.** `test/*.cpp` run on any PC: `logic_test` (buttons, touch, shortcuts against a made-up SP-808 that misses presses), `receipt_test` (the way back on a noisy bus), `pack_test` (the sound packing, with the page's own code), `panel_test` (the drawing; it wants a picture: `python -c "import urllib.request as u; open('pic.bin','wb').write(bytes.fromhex(u.urlopen('http://sp808-screen.local/frame').read().decode()))"`, then `panel_test pic.bin out.ppm`).

## Planned: Pico 2 version

A Pico 2 (RP2350) can take the 5 V lines directly while it is powered, so the 17 dividers would go. An ESP32-S3 stays for screen and Wi-Fi. Nothing is written or tested yet.
