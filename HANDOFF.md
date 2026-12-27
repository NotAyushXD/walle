# Walle: flash and test from a Mac

Desk robot on ESP32-S3 N16R8, running Xiaozhi 2.6.0 with a custom `walle` board
(animated face, English only). The user has just wired the modules and wants each
one checked. Explain simply; they are new to electronics and have a multimeter.

## Rules
- Ask before downloading anything, and before flashing.
- Never run `erase-flash`: it wipes the saved Wi-Fi and account on the board.
- Serial boot logs contain the Wi-Fi name and MAC address. Don't paste them anywhere.

## Wiring (all GND shared)
| Module | Pins |
|---|---|
| SSD1306 OLED | VCC 3V3, SDA GPIO41, SCL GPIO42 |
| MAX98357A amp | VIN 3V3, DIN GPIO7, BCLK GPIO15, LRC GPIO16, GAIN and SD unconnected, speaker on + and - only |
| TTP223 touch (optional) | VCC 3V3, OUT GPIO17 |
| INMP441 mic | NOT connected: the old one is shorted. Later: VDD 3V3, L/R GND, WS 4, SCK 5, SD 6 |
| ToF sensor | Not used by the firmware yet (GPIO1/2 reserved) |

Never use GPIO35-37 (PSRAM).

## Before plugging in
USB unplugged, multimeter in continuity mode: 3V3 to GND must not beep steadily
(a short chirp is a capacitor). If it does, remove modules one at a time.

## Setup
    python3 -m venv .venv
    .venv/bin/pip install esptool pyserial
    ls /dev/cu.usbmodem* /dev/cu.wchusbserial*
    ./flash.sh <port>

## Test
    .venv/bin/python walle_chat.py <port>
Opening the port restarts the board. Wait for `Ready` (20 to 60 s).
An agent without an interactive terminal can do the same with a short pyserial
script: set dtr=False and rts=False, wait for "Ready", then write commands
ending in a newline.

| Module | Test | Pass |
|---|---|---|
| OLED | `faces` | 22 faces play, right way up (ask the user to look) |
| Amp + speaker | `sound welcome` | English voice is heard (ask the user) |
| Power | `sound welcome` several times | no restart, no brownout line. If it restarts, move amp VIN to 5V and GAIN to 5V |
| Touch | tap the sensor at Ready | a `StateMachine: idle -> connecting` line appears |
| Wi-Fi/server | boot | `Ready` appears. A gear icon means Wi-Fi setup mode (join the Xiaozhi hotspot) |

`say <text>` reaches xiaozhi.me, but the official server does not answer typed
text. Real conversation needs the mic.

If the OLED is upside down: DISPLAY_MIRROR_X/Y in `source/walle/config.h`
(needs a rebuild).

## Source
`source/walle/` goes in `main/boards/walle/` of github.com/78/xiaozhi-esp32 at the
commit in `source/base-commit.txt`; apply `source/xiaozhi-changes.patch`. Build with
ESP-IDF 6.1: `python3 scripts/build.py walle --name walle --language en-US --wake-word wn9_hilili_tts`
