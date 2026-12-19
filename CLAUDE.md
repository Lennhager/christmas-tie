# Light-up Christmas tie (julslips)

Black satin tie with a printed cartoon reindeer. Real LEDs light up at the printed
bulbs on the antlers and the star (none on the nose); a small speaker behind the face plays
Christmas melodies. Controlled from a phone over Bluetooth LE. The electronics sit in a box in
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
| Rebuild the 3D-printed box | `~/.venvs/cad/Scripts/python.exe hardware/box/box.py` |
| Rebuild the nose button | `~/.venvs/cad/Scripts/python.exe hardware/nose_button/nose_button.py` |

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
| Nose button | Tactile switch 6x6x4.3 mm, Electrokit 41024347, 0.23 mm travel, 1.6 N. In a 3D-printed holder behind the uncut satin, see `hardware/nose_button/` |
| Wire | 0.14 mm² stranded: red +5 V, black GND, yellow data, white/blue speaker. Twist data with GND; twist the speaker pair |

## Power

```
LiPo ──JST-PH──> PowerBoost 1000C
                   │  EN ── slide switch ── GND   (switch closed = OFF)
                   │  LBO (low battery) ──> GPIO5, optional, see rules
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
- **Until the 1000C arrives, everything runs this way from the S3-Zero's USB-C port**
  (PC, or a power bank as fallback). Keep the LEDs at 300 mA on a PC port. Many power banks
  switch off at low load, so test the chosen one for at least 30 min.
- **Never wire LBO straight to a GPIO.** It is pulled up to battery voltage (up to
  4.2 V) and the ESP32-S3 input limit is about 3.6 V. Proposed: small-signal diode (e.g.
  1N4148), anode to GPIO5, cathode to LBO, with `INPUT_PULLUP`. LBO goes low below ~3.2 V.
- **Check battery plug polarity with a multimeter before first connection.** JST-PH
  polarity is not standardised between battery brands.
- **Without the PowerBoost, the slide switch sits between GPIO2 and GND** (closed = off) and puts the
  chip in deep sleep. The 5 V rail stays live, so still unplug the power bank before touching
  connector A. With the 1000C the switch moves to EN and GND; GPIO2 left open means on.
- While switched off there is no USB serial: slide it on before uploading.
- The PowerBoost has no low-load shutdown, so no keep-alive load is needed.
- **The battery only charges through the 1000C's Micro-USB port**, never through the
  S3-Zero's USB-C. The 1000 Basic cannot charge it; that needs a separate LiPo charger,
  with the battery unplugged from the PowerBoost.

## Box ↔ tie connectors (2 × JST-SM 5-pin)

| Pin | A: power + LEDs | B: speaker + nose |
|---|---|---|
| 1 | +5 V | Speaker + |
| 2 | +5 V | Speaker − |
| 3 | GND | GND (button only) |
| 4 | GND | Button |
| 5 | LED data (after 74AHCT125 + 330 Ω) | Spare |

- **The housings are swapped between A and B so they cannot be mixed up.** A: female
  (sockets) on the box, male (pins) on the tie. B: male on the box, female on the tie.
- +5 V and GND are doubled for redundancy: one broken wire does not stop the tie.
- Twist: LED data with one A GND, speaker + with −, button with B GND.
- Keep the B GND separate from the LED GND inside the tie; they meet in the box.
- Switch the power off before plugging or unplugging A.

Nose button: normally open, between the button wire and B GND. In the box: 330 Ω in series
to GPIO12, and 100 nF from GPIO12 to GND (static and noise from the 80 cm cable). Uses
`INPUT_PULLUP`, so pressed = LOW. Debounce in software as well.

Printed parts: `hardware/nose_button/nose_button.py <width of the moving part>` writes `holder.stl`
(the switch is sunk into it) and `button.stl` (lies on the front of the holder, sewn on through the
same eight holes). Default 16 mm, minimum 14 mm. Together 28 mm wide and 7.8 mm thick.

- The button is one flat piece: a ring, three thin arms that bend, and a middle that rests lightly
  on the switch. Flat side towards the satin. Nothing is glued to the switch: a glued disc comes
  loose, because every press beside the middle levers it off.
- Keep superglue away from the arms and the switch. It creeps into the gaps and locks the arms, and the
  first switch stopped working because it got inside.
- If the switch stays pressed, raise `GAP` in the script by 0.2. If it needs a hard push, lower it by 0.2.
- Don't stretch the satin over the button, or it may stay pressed. Use two diagonal pins.

Button functions: short press = play next song, or stop if one is playing (or naughty or nice, if
chosen on the phone); two quick presses = naughty or nice; three = countdown; five = secret party
mode (Carol of the Bells, speeding up, with fast rainbow lights); hold 1 s = next light pattern.
Volume and the rest on the phone.

## Box

Version 1 has no battery: the S3-Zero's USB-C goes to a power bank. `hardware/box/box.py`
(CadQuery, in its own environment `~/.venvs/cad`) writes `base.stl`, `lid.stl`, `test_ring.stl`
(the top 9.5 mm of the box, to test lid, switch and screws) and `box.step` for Fusion.
Outside 77.5 x 45.6 x 24.6 mm. The first printed box (27.9 mm high) is in git: commit 4ec1791.

- Everything sits on one Electrokit 40x60 prototype board (61 x 40.6 mm, ø2.5 mm holes 55.9 x
  35.6 mm apart), wires underneath (they reach about 3 mm down, 3.5 mm free). The S3-Zero is at one end, in pin sockets.
- The board slides under two tabs at the USB end and drops onto two pegs. The lid hooks in at the
  USB end and has two M3 screws at the cable end. Both cables leave next to the switch and are
  zip-tied to a block inside. The connectors hang outside.
- The lid lies 0.6 mm above the USB-C shell and is open above the plug, which is thicker than the port.
- Slide switch: Electrokit 41035350 (SS12D01), 8.7 x 3.7 x 3.6 mm, no screw holes. It slides into a
  slot in the end wall and the lid keeps it there. Its drawing gives no current rating, so don't
  run the 5 V supply through it.

## Pin map (ESP32-S3-Zero)

| GPIO | Function |
|---|---|
| 2 | On/off slide switch to GND (`INPUT_PULLUP`, low = closed = off) |
| 4 | LED data → 74AHCT125 4A (pin 12); 4Y (pin 11) → 330 Ω → first LED DIN |
| 5 | PowerBoost LBO via diode (input, low = battery low), optional, not wired |
| 7 | I2S DOUT → MAX98357A DIN |
| 8 | I2S BCLK → MAX98357A BCLK |
| 9 | I2S LRCLK/WS → MAX98357A LRC |
| 12 | Nose button via 330 Ω (`INPUT_PULLUP`, low = pressed) |

- Avoid strapping pins: GPIO0, 3, 45, 46. GPIO21 is taken by the onboard LED.
- GPIO4, 7, 8 and 9 are as wired (2026-12-17), GPIO2 and 12 too (2026-12-18). GPIO6 is free.
- 74AHCT125 uses buffer 4: 4OE (pin 13) → GND. Unused buffers 1–3: A inputs (pins 2, 5,
  9) → GND, OE pins (1, 4, 10) → VCC.

## LED chain

30 LEDs: 1 on the star, 29 on the antlers. The cable enters at the top, under the tie
knot, so the chain starts at the **star (index 0)** and zigzags downwards. No chain LED
sits on the nose; the nose is a push button. Decided: **no LED in the nose**.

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
  FastLED 3.10.10. Platform and FastLED are locked to these in
  `platformio.ini`; platform 9.0.0 brings core 4.0.0.
- This is newer than the core 2.x that most online examples target. For audio, use the
  core's `ESP_I2S` library; the old `driver/i2s.h` API is not in this core.
- Include `<Arduino.h>` explicitly; FastLED no longer pulls it in.
- Settings are written to flash 4 s after the last change, never during a song: the write pauses
  the program.
- `f` on the serial monitor prints the colours on all LEDs, to check patterns without seeing them.
- FastLED drives the WS2812 chain through RMT here, which leaves I2S free for audio.
- The MAX98357A only accepts 8, 16, 32, 44.1, 48, 88.2 and 96 kHz (not 22.05 or 24 kHz).
  We use 44.1 kHz, 16-bit stereo with the same signal on both channels.
- Cap the volume at 50 % of full scale. Full scale at 9 dB gain is about 1.6 W into 8 ohm
  (calculated), and the speaker is rated 1 W.
- FastLED 3.10.10 gives a 30-LED chain on the S3 an RMT buffer of only 48 bits (2 LEDs),
  refilled by interrupt. A late refill resends old bits, so LED N briefly shows the colour
  of LED N-2. DMA avoids this: `-DFL_RMT5_DMA_MIN_SYMBOLS=100` in `build_flags` (default
  1024 = DMA only above 42 LEDs). Confirmed on hardware 2026-12-16: the flashes are gone.
  Keep this flag.
- Changing `build_flags` recompiles everything (about 10 min on Anton's laptop).
- FastLED prints "defined but not used" and "deprecated" warnings when built. Harmless.
- Flash layout (`default.csv`): 1.25 MB per app slot (two slots), 1.375 MB for files.

Structure:

| File | Purpose |
|---|---|
| `src/main.cpp` | Setup and main loop |
| `src/config.h` | Pins, LED count, power cap, defaults |
| `src/leds.*` | LED mapping, groups, patterns, music lights, cross-fades |
| `src/audio.*` | I2S output, synthesizer, melody playback, sound effects |
| `src/songs.h` | The songs and sound effects as note lists, with chords |
| `src/tricks.*` | Party tricks: naughty or nice, countdown, start-up show |
| `src/settings.*` | Remembers volume, brightness, pattern, colour and the nose setting in flash |
| `src/power.*` | On/off switch: deep sleep while off |
| `src/remote.*` | Bluetooth LE remote (Nordic UART). Not `ble.h`: Windows confuses it with the library's `BLE.h` |
| `web/` | Phone page (Web Bluetooth): `index.html`, `app.js`, `sw.js` (offline copy), manifest, icons |

Phone page: plain HTML/JS, no build step. Try it on the laptop with
`python -m http.server 8123 --bind 127.0.0.1 --directory web`, then open `http://localhost:8123` in Chrome. Web
Bluetooth only works on `localhost` or https, so the phone needs the published page. It sends the
same commands as the serial monitor; `s` makes the tie send `@songs`, `@patterns`, `@state`
and `@more` lines (format in `main.cpp`). Keep `@state` at six numbers: phones show a saved older
copy of the page first, and that one only accepts six. The page shows volume in percent of the 50 % cap.

Repository: public, https://github.com/Lennhager/christmas-tie. Pushing a change in `web/` to main
publishes it at https://lennhager.github.io/christmas-tie/ (`.github/workflows/pages.yml`). Commits
in this project use GitHub's no-reply address, to keep Anton's email out of the public history.

Conventions:

- Everything non-blocking (`millis()`-based, no `delay()` outside test sketches), so
  LEDs, audio and Bluetooth run together.
- Audio must not cause visible LED glitches. Verify on hardware.

## Roadmap

Hardware first, with a short test after each step, then the rest of the code. Step 4 was
done first, on USB power. Step 3 waits for the 1000C.

Hardware:

1. [x] LED chain: 30 LEDs wired and tested on USB power.
2. [ ] Finish the tie: 1000 µF at the first LED, 100 nF at every 4th-5th LED, nose button,
   speaker fitted, cable and both connectors. Check for shorts between +5 V and GND, then
   repeat the walk test and the speaker test through the connectors.
3. [ ] Battery + PowerBoost: 1000 µF at the boost output, check plug polarity, remove the
   temporary 5V-pin feed, fit the 1N5819, run the walk test on battery without USB.
4. [x] Amp + speaker: simple tone at low volume, then tone and LEDs together. Never connect
   speaker − to GND (bridged output).
5. [ ] Combined test on battery: LEDs, sound and Bluetooth. Check the 1 A budget and that the
   flashes stay away. Do this before closing the box. Target: about 19 December.

Code:

1. [done] LED mapping table and group animations.
2. [done] Audio: synthesized melody over I2S first; consider WAV/MP3 from LittleFS later.
3. Phone control over Bluetooth LE (Anton has an Android phone; BLE leaves the phone's internet alone):
   a. [done] Text commands over the UART service, tested with Adafruit's Bluefruit Connect app.
   b. [done] Web Bluetooth page for Chrome on GitHub Pages, installable and working offline: songs,
      pattern, volume, brightness, lights on/off.
4. [done] Lights synced to music, more songs and patterns, party tricks, saved settings.
5. Optional: low-battery warning (e.g. dim red blink on the star), once the 1000C is in.

## Status

**Now (2026-12-19):** all 30 LEDs work in the chain test, on USB power. Power work waits for
the 1000C. Amp and speaker work on USB power, also together with the LED walk. The long
cable and both connectors are wired, and the speaker test still runs fine through them.
The capacitors in the tie are fitted. The phone page
on GitHub Pages controls the tie from Anton's phone. The nose button works. Next: print `button.stl`
and fit the button behind the satin.
The firmware has ten songs, 15 light patterns, party tricks and saved settings.
Left in the tie: fitting the nose button.
Not recorded as tested yet: PowerBoost/battery, and the new songs, light patterns and phone page by
eye and ear (see the big firmware update in the log).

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
- 2026-12-17: `main.cpp` is now a speaker test (scale, 1 kHz tone, volume, optional LED
  walk). Built, not uploaded. The chain test is in git: `git show c9e2ce8:src/main.cpp`.
- 2026-12-17: Amp wired to GPIO7/8/9 (DIN/BCLK/LRC); pin map and sketch changed to match.
  LBO moved from GPIO8 to GPIO5.
- 2026-12-17: Speaker test uploaded. Serial reports I2S OK and 0 failed writes. The scale
  sounds clean. With the LED walk running at the same time: no clicks and no LED flashes.
- 2026-12-17: Decided: push button on the nose, and two 5-pin connectors instead of one.
- 2026-12-17: Capacitors, long cable and both connectors done, not the button. The speaker test
  still runs fine.
- 2026-12-17: Melody player (`audio.*`), `config.h` and button handling written. `main.cpp` is
  now a melody and button test. Uploaded; serial reports audio OK, and both songs sound good.
- 2026-12-17: LED map and patterns written in `leds.*`: twinkle (default), wave, calm, and
  music, which takes over while a song plays. Anton has seen them: they look and sound good.
- 2026-12-17: Twinkle changed to a new random colour per fade, plus shooting stars. Added
  snow pattern, song finale and party mode. Anton has tested it: looks good.
- 2026-12-17: Decided: no LED in the nose. Connector B pin 5 is spare.
- 2026-12-17: Decided: Bluetooth LE instead of WiFi, page hosted on GitHub Pages. `remote.*`
  written with the core's `BLEStream`; same commands as the serial monitor. Uploaded and starts OK; not tested with a phone yet.
- 2026-12-17: Decided: nose button entirely behind the satin, flat and barely visible. Designed
  a printable holder and disc. Fit checked in the model only; slices without errors in Bambu
  Studio. Not printed yet.
- 2026-12-17: Bluetooth works from the phone with Bluefruit Connect. Phone page written in `web/`,
  with new commands on the tie: `b` brightness, `l<n>` pattern, `o0`/`o1`, `s` state. Firmware
  built, not uploaded. Page tested against a simulated tie in the browser only.
- 2026-12-17: Project pushed to GitHub (public) and the phone page published on GitHub Pages.
- 2026-12-17: Firmware with the page commands uploaded; the new commands answer over serial.
- 2026-12-17: Anton tested the phone page with the real tie: works.
- 2026-12-17: Decided: first box without battery, powered by a power bank. Box and lid designed in
  CadQuery. No collisions in the model, and it slices without errors for the X1 Carbon. Not printed
  yet. S3-Zero position given by Anton: 3 empty hole rows above its pins (USB-C pointing left), no
  empty columns before them. All four mounting holes are free. Screws: countersunk M3x10.
- 2026-12-17: USB-C height read from a photo: 15.6 mm above the board (the opening allows 1 mm error).
  More room under the board (4 mm). Ready to print: test ring and lid first, then the base.
- 2026-12-18: Whole box printed, fits well. Caliper: USB-C top 15.7 mm above the board. New thinner
  version (24.6 mm instead of 27.9) with a 1.5 mm high cable slot. Checked in the model, not printed yet.
- 2026-12-18: Slide switch wired to GPIO2. `power.*` written: off = lights and sound stop, then deep
  sleep; on = normal start. Uploaded. Sleeps when off and starts when slid on
  (audio and Bluetooth OK). Switching off during a song works too. Not recorded as tested
  on a power bank, which may shut itself down while the tie is off.
- 2026-12-18: Big firmware update: eight more songs, chords and sleigh bells under the melody, eleven
  more light patterns, four ways for the lights to follow a song, cross-fades, naughty or nice,
  countdown, phone piano, start-up show, play all, saved settings. New controls on the phone page.
  Tested over USB: all commands answer, no crashes, 0 failed audio writes, peak audio load 34 %, and the
  LED colours read back from the tie look right. The page was tested against a simulated tie. Nobody
  has seen or heard it on the tie yet, and the new button presses need the nose button.
- 2026-12-18: Nose button on GPIO12 instead of GPIO6. Firmware uploaded, and the idle button reads
  as not pressed. No press seen yet.
- 2026-12-19: The printed disc does not stay on the switch, even with superglue. New one-piece button with
  three spring arms replaces it; `holder.stl` is unchanged, so the printed holder still fits.
  Calculated: clicks at about 1.8 N in the middle and 2.2 N 5 mm beside it, with the switch up to
  0.4 mm too high or 0.2 mm too low. Slices without errors for the X1 Carbon. Not printed yet.
- 2026-12-19: Nose button works. The first switch had superglue inside it; Anton swapped it, so the
  wiring and the GPIO12 firmware were fine. All presses work: one, two, three, five and hold.

## Open questions

- Box: solder the S3-Zero and amp without sockets to save about 8 mm more? Recommended: not before
  24 December. The amp sits partly above the 74AHCT125, so it would have to move too.
- Does the 16 mm moving part suit the printed nose, and is there room behind it for the holder with
  the button on (28 mm wide, 7.8 mm thick) next to the speaker?
- `LED_MAP` in `leds.cpp` splits the antlers at x = 50. Does that match the printed tie? (Bulb
  colours need no matching: the LEDs cover the printed bulbs.)
- Do all ten songs sound right? The notes were checked against printed sources where possible, but
  nobody has listened to the new ones yet. Rudolph is under copyright: Anton would enter the notes
  from sheet music, in `songs.h`.
- Bluetooth PIN? Now anyone nearby can connect when no phone is connected.
