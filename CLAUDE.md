# Light-up Christmas tie (julslips)

Black satin tie with a printed cartoon reindeer. Real LEDs light up at the printed
bulbs on the antlers, the star and the nose; a small speaker behind the face plays
Christmas melodies. Controlled from a phone over WiFi. The electronics sit in a box in
the trouser pocket, with an ~80 cm cable up to the tie.

**Deadline: must work on 24 December 2026.** Prefer simple and robust over clever.

## Working with Anton

- EE student: comfortable with electronics and soldering, newer to PlatformIO and git.
  Explain git steps briefly.
- English everywhere: conversation, code, comments, commit messages, docs.
- Small, testable steps. Anton flashes and tests on real hardware between steps, so say
  exactly what to look for (LED behaviour, serial output).
- **Ask before uploading.** The board may be disconnected or the wiring half done.
- Keep "Open questions" and "Status" below up to date as decisions are made.

## Commands

`pio` is not on PATH. Use the PlatformIO terminal in VS Code, or the full path
`~/.platformio/penv/Scripts/pio.exe`.

| Task | Command |
|---|---|
| Build | `pio run` |
| Upload (ask first) | `pio run -t upload` |
| Serial monitor | `pio device monitor` |

If upload fails: hold BOOT, tap RST, release BOOT, retry.

## Hardware

| Part | Details |
|---|---|
| MCU | Waveshare ESP32-S3-Zero (ESP32-S3, 4 MB flash, native USB-C). Onboard WS2812 on GPIO21, data straight from the GPIO, no level shifter, colour order **RGB** (tested). Replaced the ESP32-S3 SuperMini. Spare: ESP32-C3 SuperMini |
| Charger + boost | Adafruit PowerBoost 1000C: 5.2 V out, ~1 A, load sharing, Micro-USB charging |
| Battery | EEMB LP103454 LiPo, 3.7 V 2000 mAh, JST-PH 2.0. Expected runtime 2.5–3 h |
| LEDs | WS2812D-F5 (5 mm through-hole), ~22–25 pcs, threaded through the fabric |
| Level shifter | 74AHCT125N powered from 5 V, shifts LED data 3.3 V → 5 V |
| Amp | MAX98357A I2S class-D, powered from 5 V, GAIN unconnected (9 dB) |
| Speaker | Flat ø23 mm, 8 Ω 1 W |
| Diode | 1N5819 Schottky between boost 5 V and the board's 5V pin |
| Capacitors | 1000 µF 6.3 V at boost output and at first LED; 100 nF at every 4th–5th LED (more if flicker) |
| Resistor | 330 Ω in series with LED data, right after the 74AHCT125 |
| Switch | Slide switch between PowerBoost EN and GND |
| Wire | 0.14 mm² stranded: red +5 V, black GND, yellow data, white/blue speaker. Twist data with GND; twist the speaker pair |

## Power

```
LiPo ──JST-PH──> PowerBoost 1000C
                   │  EN ── slide switch ── GND   (switch closed = OFF)
                   │  LBO (low battery) ──> GPIO8, optional, see rules
                   └─ 5.2 V out
                        ├─> LED chain + 74AHCT125 VCC
                        ├─> MAX98357A VIN
                        └─> 1N5819 (anode) ──(cathode)──> S3-Zero 5V pin
All grounds common.
```

Rules:

- **Boost OFF (switch closed) whenever the S3-Zero is connected to a PC over USB.**
- **LEDs capped at 500 mA** with `FastLED.setMaxPowerInVoltsAndMilliamps(5, 500)`. Don't
  raise it much: ESP32 + WiFi (100–250 mA peaks) and the amp share the same ~1 A.
- **USB alone does not power the LEDs or the amp.** The 1N5819 blocks current from the
  board's 5V pin back to the 5 V rail. To test LEDs on USB, disconnect the PowerBoost
  output and temporarily feed the rail from the board's 5V pin.
- **Never wire LBO straight to a GPIO.** It is pulled up to battery voltage (up to
  4.2 V) and the ESP32-S3 input limit is about 3.6 V. Proposed: small-signal diode (e.g.
  1N4148), anode to GPIO8, cathode to LBO, with `INPUT_PULLUP`. LBO goes low below ~3.2 V.
- **Check battery plug polarity with a multimeter before first connection.** JST-PH
  polarity is not standardised between battery brands.
- The PowerBoost has no low-load shutdown, so no keep-alive load is needed.

## Box ↔ tie connector (JST-SM 5-pin)

| Pin | Signal |
|---|---|
| 1 | +5 V |
| 2 | GND |
| 3 | LED data (after 74AHCT125 + 330 Ω) |
| 4 | Speaker + |
| 5 | Speaker − |

Female housing (sockets) on the box pigtail because that side is powered; male housing
(pins) on the tie cable.

## Pin map (ESP32-S3-Zero, proposed)

| GPIO | Function |
|---|---|
| 4 | LED data → 74AHCT125 1A (1Y → 330 Ω → first LED DIN) |
| 5 | I2S BCLK → MAX98357A BCLK |
| 6 | I2S LRCLK/WS → MAX98357A LRC |
| 7 | I2S DOUT → MAX98357A DIN |
| 8 | PowerBoost LBO via diode (input, low = battery low), optional |

- Avoid strapping pins: GPIO0, 3, 45, 46. GPIO21 is taken by the onboard LED.
- Check that GPIO4–8 are on the S3-Zero headers before soldering.
- 74AHCT125: 1OE → GND, inputs 2A–4A → GND, unused OE pins → VCC or GND.

## LED chain

Cable enters at the bottom, on the back of the tie. Planned order (may change):
**nose → left antler bottom-to-top → star → right antler top-to-bottom**.

Animations target groups (`NOSE`, `ANTLER_L`, `STAR`, `ANTLER_R`) through a mapping table
(index → name/group), never raw indexes.

Animation ideas: twinkling in the printed bulb colours (red, green, yellow, blue),
glowing red nose, sparkling star, effects synced to the melody.

## Software

PlatformIO, Arduino framework. Build config is in `platformio.ini` (env `supermini`).

- Last built with: platform espressif32 9.0.0, Arduino core 4.0.0 (ESP-IDF 6.1.1),
  FastLED 3.10.10. Versions are not pinned in `platformio.ini`.
- This is newer than the core 2.x that most online examples target. For audio, use the
  core's `ESP_I2S` library; the old `driver/i2s.h` API is not in this core.
- Include `<Arduino.h>` explicitly; FastLED no longer pulls it in.
- FastLED drives the WS2812 chain through RMT here, which leaves I2S free for audio.
- FastLED prints "defined but not used" and "deprecated" warnings when built. Harmless.
- Flash layout (`default.csv`): 1.25 MB per app slot (two slots), 1.375 MB for files.

Planned structure (only `main.cpp` exists so far):

| File | Purpose |
|---|---|
| `src/main.cpp` | Setup and main loop |
| `src/config.h` | Pins, LED count, power cap, defaults |
| `src/leds.*` | LED mapping, groups, animations |
| `src/audio.*` | I2S output, melody playback |
| `src/web.*` | WiFi and phone control page |

Conventions:

- Everything non-blocking (`millis()`-based, no `delay()` outside test sketches), so
  LEDs, audio and web server run together.
- Audio must not cause visible LED glitches. Verify on hardware.

## Roadmap

1. LED test, then mapping table and group animations.
2. Audio: synthesized melody over I2S first; consider WAV/MP3 from LittleFS later.
3. Phone control: own access point and a simple web page with on/off, animation mode,
   brightness, play/stop, volume.
4. Optional: low-battery warning (e.g. dim red blink on the star), lights synced to music.

## Status

- 2026-12-12: LED test sketch (moving rainbow, 25 LEDs, GPIO4) built. Not tested on hardware.
- 2026-12-14: Switched to the S3-Zero. `main.cpp` is now an onboard LED test (GPIO21:
  red, green, blue, white, 1 s each, with serial output).
- 2026-12-14: Onboard LED test works: FastLED, build and upload OK. Onboard LED is RGB
  order; sketch updated to RGB (not yet re-flashed).

## Open questions

- WS2812D-F5 colour order, GRB or RGB? (The onboard LED being RGB says nothing about
  these.) Check with the rainbow test: the first LED should go red →
  yellow → green → blue. If red is followed by purple, red and green are swapped.
- Final LED count and chain order after threading through the fabric.
- Which melodies (Jingle Bells, Rudolph the Red-Nosed Reindeer, We Wish You a Merry
  Christmas)? Synthesized or recorded?
- WiFi: own access point (default, with captive portal if easy) or join a phone hotspot
  or home network?
- Pin platform and library versions once the LED test works on hardware?
