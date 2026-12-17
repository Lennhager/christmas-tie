# Light-up Christmas tie (julslips)

Black satin tie with a printed cartoon reindeer. Real LEDs light up at the printed
bulbs on the antlers and the star (none on the nose); a small speaker behind the face plays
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
| Charger + boost | Adafruit PowerBoost 1000C: 5.2 V out, ~1 A, load sharing, Micro-USB charging. **Ordered 2026-12-17, not arrived.** In hand: PowerBoost 1000 Basic (same boost converter, EN and LBO, but no charger) |
| Battery | EEMB LP103454 LiPo, 3.7 V 2000 mAh, JST-PH 2.0. Expected runtime 2.5–3 h |
| LEDs | WS2812D-F5 (5 mm through-hole), 30 pcs (1 star + 29 antlers), threaded through the fabric. Colour order **RGB** (tested) |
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
- **The battery only charges through the 1000C's Micro-USB port**, never through the
  S3-Zero's USB-C. The 1000 Basic cannot charge it; that needs a separate LiPo charger,
  with the battery unplugged from the PowerBoost.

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
| 4 | LED data → 74AHCT125 4A (pin 12); 4Y (pin 11) → 330 Ω → first LED DIN |
| 5 | I2S BCLK → MAX98357A BCLK |
| 6 | I2S LRCLK/WS → MAX98357A LRC |
| 7 | I2S DOUT → MAX98357A DIN |
| 8 | PowerBoost LBO via diode (input, low = battery low), optional |

- Avoid strapping pins: GPIO0, 3, 45, 46. GPIO21 is taken by the onboard LED.
- Check that GPIO4–8 are on the S3-Zero headers before soldering.
- 74AHCT125 uses buffer 4: 4OE (pin 13) → GND. Unused buffers 1–3: A inputs (pins 2, 5,
  9) → GND, OE pins (1, 4, 10) → VCC.

## LED chain

30 LEDs: 1 on the star, 29 on the antlers. The cable enters at the top, under the tie
knot, so the chain starts at the **star (index 0)** and zigzags downwards. There is no LED
on the nose.

Order as wired, read from the walk test video of 2026-12-16. x: 0 = leftmost LED,
100 = rightmost; y: 0 = star, 100 = lowest LED (tie seen from the front, +-2 or so). The
video starts at LED 3, so the order of 1 and 2 is assumed, not seen.

| # | x | y | # | x | y | # | x | y |
|---|---|---|---|---|---|---|---|---|
| 0 | 59 | 0 | 10 | 10 | 47 | 20 | 34 | 73 |
| 1 | 40 | 10 | 11 | 42 | 47 | 21 | 6 | 80 |
| 2 | 74 | 16 | 12 | 68 | 46 | 22 | 0 | 88 |
| 3 | 89 | 20 | 13 | 100 | 54 | 23 | 33 | 90 |
| 4 | 29 | 22 | 14 | 41 | 54 | 24 | 61 | 85 |
| 5 | 87 | 28 | 15 | 16 | 59 | 25 | 70 | 80 |
| 6 | 47 | 29 | 16 | 35 | 65 | 26 | 94 | 82 |
| 7 | 15 | 34 | 17 | 59 | 62 | 27 | 87 | 90 |
| 8 | 73 | 36 | 18 | 94 | 64 | 28 | 71 | 97 |
| 9 | 28 | 40 | 19 | 77 | 68 | 29 | 33 | 100 |

Wiring: legs bent flat (not at the body), trimmed, flexible stranded wire with slack
between LEDs, heat shrink on each leg, glue blob over each LED's legs for strain relief.
Shield the satin from the iron. Test after every LED or two.

Animations target groups (`STAR`, `ANTLER_L`, `ANTLER_R`) through a mapping table
(index → name/group), never raw indexes.

Animation ideas: twinkling in the printed bulb colours (red, green, yellow, blue),
sparkling star, effects synced to the melody.

## Software

PlatformIO, Arduino framework. Build config is in `platformio.ini` (env `supermini`).

- Last built with: platform espressif32 9.0.0, Arduino core 4.0.0 (ESP-IDF 6.1.1),
  FastLED 3.10.10. Versions are not pinned in `platformio.ini`.
- This is newer than the core 2.x that most online examples target. For audio, use the
  core's `ESP_I2S` library; the old `driver/i2s.h` API is not in this core.
- Include `<Arduino.h>` explicitly; FastLED no longer pulls it in.
- FastLED drives the WS2812 chain through RMT here, which leaves I2S free for audio.
- FastLED 3.10.10 gives a 30-LED chain on the S3 an RMT buffer of only 48 bits (2 LEDs),
  refilled by interrupt. A late refill resends old bits, so LED N briefly shows the colour
  of LED N-2. DMA avoids this: `-DFL_RMT5_DMA_MIN_SYMBOLS=100` in `build_flags` (default
  1024 = DMA only above 42 LEDs). Confirmed on hardware 2026-12-16: the flashes are gone.
  Keep this flag.
- Changing `build_flags` recompiles everything (about 10 min on Anton's laptop).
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

Hardware first, with a short test after each step, then the rest of the code.

Hardware:

1. [x] LED chain: 30 LEDs wired and tested on USB power.
2. [ ] Capacitors: 1000 µF at the boost output and first LED, 100 nF at every 4th-5th LED.
   Check for shorts between +5 V and GND, then repeat the walk test.
3. [ ] Battery + PowerBoost: check plug polarity, remove the temporary 5V-pin feed, fit the
   1N5819, run the walk test on battery without USB.
4. [ ] Amp + speaker: simple tone at low volume, then tone and LEDs together. Never connect
   speaker − to GND (bridged output).
5. [ ] Combined test on battery: LEDs, sound and WiFi. Check the 1 A budget and that the
   flashes stay away. Do this before closing the box. Target: about 19 December.

Code:

1. LED mapping table and group animations.
2. Audio: synthesized melody over I2S first; consider WAV/MP3 from LittleFS later.
3. Phone control: own access point and a simple web page with on/off, animation mode,
   brightness, play/stop, volume.
4. Optional: low-battery warning (e.g. dim red blink on the star), lights synced to music.

## Status

**Now (2026-12-16):** all 30 LEDs work in the chain test, on USB power. Next: capacitors.
Not recorded as tested yet: PowerBoost/battery, amp, speaker, WiFi.

Log:

- 2026-12-12: LED test sketch (moving rainbow, 25 LEDs, GPIO4) built. Not tested on hardware.
- 2026-12-14: Switched to the S3-Zero. `main.cpp` is now an onboard LED test (GPIO21:
  red, green, blue, white, 1 s each, with serial output).
- 2026-12-14: Onboard LED test works: FastLED, build and upload OK. Onboard LED is RGB
  order; sketch updated to RGB (not yet re-flashed).
- 2026-12-14: `main.cpp` is now an external LED test: one WS2812D-F5 on GPIO4 via the
  74AHCT125, with the onboard LED showing the same colour as reference.
- 2026-12-14: External LED works through the level shifter (buffer 4). WS2812D-F5 is RGB
  order; sketch updated to RGB (not yet re-flashed).
- 2026-12-14: `main.cpp` is now a chain test for soldering (30 LEDs, GPIO4): walk
  one by one with the index on serial, then all red/green/blue; type a number to
  light only that LED. Power cap 300 mA because it runs from USB. Not yet tested.
- 2026-12-16: All 30 LEDs wired and working in the chain test; no capacitors fitted yet.
  Fault: single-frame red flashes. In the video, LED 16 flashes 3 times, only while LED 14
  is white. Suspected cause: late RMT refill (see Software), not the missing capacitors.
- 2026-12-16: Second video (60 fps) backs this up. In 63 video frames an LED flashes red or
  yellow, every time exactly 2 LEDs after the white one; in 4 frames LED 21 shows the dim
  green of LED 19.
- 2026-12-16: DMA flag added and uploaded. The flashes are gone, so the cause was the late
  RMT refill. Check again when WiFi and audio are running.
- 2026-12-17: The PowerBoost in hand turned out to be the 1000 Basic (no charger), already
  soldered to. 1000C ordered.

## Open questions

- Which LED indexes belong to `ANTLER_L` and which to `ANTLER_R`?
- Which melodies (Jingle Bells, Rudolph the Red-Nosed Reindeer, We Wish You a Merry
  Christmas)? Synthesized or recorded?
- WiFi: own access point (default, with captive portal if easy) or join a phone hotspot
  or home network?
- Pin platform and library versions? The LED test works now, and the flash fix depends on
  FastLED 3.10.10 internals, so pinning before the deadline is recommended.
