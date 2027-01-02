<p align="center"><a href="https://yuyoi.github.io/"><img src="https://yuyoi.github.io/img/rosetta-os-banner.png" width="100%" alt="Rosetta OS, new firmware for old gear: pixel art of the Hex Girl in a dragon hoodie"></a></p>

<p align="center"><img src="assets/screen_home.png" width="600" alt="The Rosetta home menu on the colour screen"></p>

<p align="center"><a href="https://discord.gg/R3CQkFdRtf"><img src="https://img.shields.io/badge/Discord-join%20the%20server-5865F2?logo=discord&logoColor=white" alt="Join the Discord"></a> <a href="https://www.facebook.com/profile.php?id=61598448387037"><img src="https://img.shields.io/badge/Facebook-follow%20Rosetta%20OS-0866FF?logo=facebook&logoColor=white" alt="Follow Rosetta OS on Facebook"></a></p>

# SP-808 Rosetta Neo

A colour touch screen, Wi-Fi and separate track outputs **inside** a Roland SP-808 / SP-808EX.
Two ESP32-S3 boards sit on one perfboard and plug into the 50-pin option slot.

**Idea and hardware design: yuyoi**, December 2026. *(Picture: drawn by the firmware's own code on a PC, not a photo.)*

**Only want the new OS, with no soldering?** That is
[SP-808 Rosetta Legacy](https://github.com/yuyoi/Sp-808-rosetta-looper-OS-). It runs on a stock SP-808 with the stock screen. Neo is built on top of it.

> **Early days.** One board exists, in one SP-808EX. The parts marked "works" below work on that one. If you build one now, you are a test pilot.

## What works

| Part | State |
|---|---|
| Live picture from the SP-808, seen in a web browser | **works on a real SP-808EX** |
| Pressing pads and buttons over Wi-Fi | **works on a real SP-808EX** |
| Tracks A, B and C as three separate stereo recordings over Wi-Fi, all at once and lined up to the sample | **works on a real SP-808EX**: pads held together come out on their own pairs. Track D is only on the normal outputs, it is not on this connector. From a pad press over Wi-Fi to its sound in the PC: about 25 ms (53 hits, 14 to 88 ms). For now `pc/audio_rec.py` writes three WAV files for your DAW, there is no live DAW input yet |
| Updating the ESPs over Wi-Fi | **works**, both boards |
| **Updating the SP-808's own OS over Wi-Fi**, without moving the card. Only what changed is sent, YES is pressed on the unit | needs Rosetta v2.18 or newer. **Worked on a real SP-808EX** four times out of four (v2.17 to v2.23), three of them with the card in. An update that starts from v2.21 or newer has its disk back right after the restart. **Save your song by hand first:** up to v2.22 an update does not save the song's changes |
| Updates without YES: LAB > UPDATE on AUTO, 10 s countdown, NO stops it. The ESP can be locked to one PC, then it only takes signed updates | needs Rosetta v2.23. The lock **works on the real board**, the countdown is only tested in the emulator so far |
| 3.0" colour screen | shows a stored SP-808 picture on the bench. Not run inside the SP-808 yet |
| Track C | wired, no ESP code yet |
| **Phone page:** pads, buttons, piano, live picture, several phones at once | **works on a real SP-808EX** |
| **Mixer:** level, pan, FX and AUX send of tracks A-D, and the master, from the phone or the touch page | **works on a real SP-808EX**, checked on Roland's own pages |
| Listen to the outputs on the phone page, and record them there to WAV | **works on a real SP-808EX**, tried in a PC browser with real pads. Not on a phone yet |
| Live values from the SP-808 (tempo, bank, page, fader positions, pad lamps) | **works on a real SP-808EX**. Track meters: emulator only |
| Looper page: record, play, stop, mute, undo, clear, and a bar that shows where the loop is | needs Rosetta v2.15 or newer: older ones get the length of a loop wrong. **Works on a real SP-808EX:** takes of 1 to 22 s, overdub, play, stop, undo, clear, with VARI on. Mute is not checked by ear yet: the Wi-Fi sound comes before all level controls |
| **42 shortcuts:** one tap to any Rosetta page, and to Roland's own pages (save, play list, time stretch, pitch, FX info, mixer, tracks) | **works on a real SP-808EX**, all 42 used, also on v2.12 |
| Touch pages: LIVE, PADS, KEYS, TRACKS, MIX, ROSETTA, 8 colour themes | run on the real unit, tapped over Wi-Fi. **Not tried on the real touch film yet** |
| Samples and songs over Wi-Fi | plan |
| **Rosetta ESP Flasher:** plug in the board, pick it, click install | plan |

## How it works

- **ESP 1, screen.** A small addition to the Rosetta OS sends every byte meant for the old LCD to the option slot too. ESP 1 reads it there and draws it in colour.
  It can also answer: MIDI bytes go back the same way, so a phone or PC can press pads and buttons.
- **ESP 2, audio.** The option slot carries the digital audio for Roland's output board (SP808-OP1). ESP 2 reads it and sends it to the PC or the phone, packed without loss. The two ESPs find each other by themselves.
- The shortcuts watch the picture that comes back: a press the SP-808 missed is pressed again, and a loop that plays goes on playing. Buttons that record on the MPC page are never pressed twice.
- Both ESPs start again by themselves if their program ever stands still for 20 seconds.
- The old LCD stays plugged in. The SP-808 does not start without it.

**Not for a unit with Roland's SP808-OP1 (SCSI) board.** Neo uses the same slot and the same address.

## Build one

Everything is in **[BUILD.md](BUILD.md)**: parts, wiring, ESP programs, the OS file and the way back.

## Files

| Folder | What |
|---|---|
| `firmware/sp808_panel` | ESP 1: screen, touch pages, phone page, shortcuts, MIDI into the SP-808 |
| `firmware/audio_tap` | ESP 2: audio over Wi-Fi or USB |
| `firmware/sp808_audio` | ESP 2, first test: are the clocks there? |
| `firmware/screen30_probe` | first test of the 3.0" screen and its wires |
| `firmware/RosettaNet` | Wi-Fi and updates, shared by both |
| `os` | adds the picture output to a Rosetta OS file, and puts a rescue copy on the card. With tests |
| `pc` | record the tracks, send MIDI, give the ESP your Wi-Fi, look at and tap the touch screen from a PC |
| `wiring` | the drawings and the script that makes them |
| `test`, `tools` | PC tests, and the assembler / emulator / disk tools from Rosetta Legacy |

No Roland files are in here. You need your own OS file.

## Thanks

The screen chip's start-up values come from [MCUFRIEND_kbv](https://github.com/prenticedavid/MCUFRIEND_kbv) by David Prentice.
