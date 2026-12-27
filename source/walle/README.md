# Walle desk robot

ESP32-S3 N16R8 breadboard robot with a 128×64 SSD1306 OLED showing an animated face.
Audio and OLED pins match `bread-compact-wifi` (128×64 variant); the touch sensor
moves to GPIO17, as in the KST AI Robot (OLED + ToF) wiring diagram.

## Wiring

| Part | Pin | ESP32-S3 |
|---|---|---|
| INMP441 mic | VDD / GND / L/R | 3V3 / GND / GND |
| | WS / SCK / SD | GPIO4 / GPIO5 / GPIO6 |
| MAX98357A amp | DIN / BCLK / LRC | GPIO7 / GPIO15 / GPIO16 |
| | VIN / GND | separate 5 V supply, GND shared with the ESP32 |
| SSD1306 OLED (0x3C) | SDA / SCL / VCC / GND | GPIO41 / GPIO42 / 3V3 / GND |
| TTP223 touch (optional) | OUT / VCC / GND | GPIO17 / 3V3 / GND |
| Onboard RGB LED | | GPIO48 |

## Faces

`face_renderer.*` draws 22 faces procedurally (no image assets): the 21 emotion
names the Xiaozhi server sends with replies, plus `speaking`. `face_display.*`
shows them full screen over the stock OLED UI:

- A reply's emotion sets the face; while the device speaks, the mouth moves.
- Standby, connecting and listening show `neutral` (listening looks straight ahead).
- After 5 minutes in standby the face turns `sleepy`.
- Any system message (activation code, Wi-Fi setup, errors) hides the face so the
  stock text UI is readable.
- `WALLE_FACE_DEMO_ON_BOOT` in `config.h` (off by default) cycles through all faces once at first standby.

MCP tools: `self.screen.show_face` (`face`: one of the names) and `self.screen.face_demo`.

The renderer has no ESP-IDF dependencies; `tools/face_sheet.cc` in the walle
project renders all faces to an image on a host for checking.

## Testing without a microphone

`walle_console.cc` reads commands from the USB serial port: `face <name>`,
`faces`, `emotion <name>` and `say <text>` (sends typed text to the AI as if
spoken). On the host, `tools/walle_chat.py` in the walle project is a small
prompt for these.

## Build

```sh
python3 scripts/build.py walle --name walle --language en-US --wake-word wn9_hilili_tts
```
