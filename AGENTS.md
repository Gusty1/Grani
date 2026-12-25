# AGENTS.md — Project Context for AI Agents

## What Is This Project?

**Grani** is a personal hobby project: a Wi-Fi-controlled RC car built on an ESP32 microcontroller, with a companion Android app written in Flutter.

- The car uses a **4WD two-layer acrylic chassis kit** (25.6 × 15 cm, ~3cm between layers) with TT motors and 65mm rubber wheels, driven skid-steer (tank-style). It runs indoors and on outdoor sidewalks / concrete (not grass or gravel). The earlier Mecanum aluminum chassis kit is not used; its TT motors are spares.
- Control is via **Wi-Fi WebSocket** from the Flutter app to the ESP32.
- **Bluetooth A2DP** is used independently for music playback through on-board speakers (handled by a separate XY-BT-Mini module, not the ESP32).
- Necessary cost for one car: NT$1,625 (the two dual-slot battery boxes were already on hand and are not priced). It counts only the quantities one car uses (1 ESP32, 1 BT module, 2 DRV8833, 1 strip). All parts are on hand (2026-10-08). Spares (2 ESP32, 1 BT module, 2 strips; the spare DRV8833 replaced a dead one on 2026-10-20), consumables (heat shrink, perfboard, resistor kit, silicone wire), and unused / non-essential parts are listed in `plan/esp32_plan.md` §10 and excluded from the total.

## Tech Stack

| Layer | Technology |
|-------|-----------|
| Firmware | ESP32 (Arduino framework via PlatformIO) |
| Mobile App | Flutter, Android-only |
| Control protocol | Wi-Fi WebSocket (JSON) |
| Audio | Bluetooth A2DP (XY-BT-Mini module, independent of ESP32) |
| LED | WS2812B via FastLED library |

## Repository Structure

```
Grani/
├── firmware/              ← ESP32 firmware (PlatformIO project)
│   ├── src/main.cpp       ← Real firmware: AP `Grani`, WebSocket protocol v2.3, drive, battery alerts, underglow
│   ├── src/control_page.h ← backup phone control page (port 80, any browser, no app needed) using the same WebSocket protocol
│   ├── bench/step6_7_test.cpp ← per-motor test page (not built; copy over src/main.cpp to use)
│   └── platformio.ini     ← Board: esp32dev, libs: FastLED (pinned 3.7.8, see Known Issues), WebSockets, ArduinoJson
├── app/                   ← Flutter Android app: lib/{main.dart, models/, services/, screens/, widgets/}, test/, android/
├── plan/
│   ├── esp32_plan.md      ← design spec (v2.0): parts, power design, chassis & control logic, GPIO, §7 firmware settings, §9 progress
│   ├── app_plan.md        ← Flutter screen layouts and UX logic
│   ├── 實作步驟.md        ← hands-on steps: on-car assembly steps 1–7 (done), step 8 firmware + acceptance tests, troubleshooting table
│   └── images/
│       ├── chassis_layout.svg  ← two-deck component layout diagram
│       ├── power_wiring.svg    ← phase-2 power wiring diagram
│       ├── middle_layer_wiring.svg ← middle-layer battery pack wiring (BMS | 2× dual-slot battery box | charger)
│       ├── motor_leads.svg     ← assembly step 2: motor caps + leads, motor positions FL/FR/RL/RR
│       ├── top_power_wiring.svg ← assembly step 5: fuse → KCD1 → perfboard buses, bucks, DRV 470µF, divider
│       ├── motor_driver_wiring.svg ← assembly step 6: 2× DRV8833 ↔ motors ↔ ESP32 physical pins
│       ├── buck_loads_wiring.svg ← assembly step 7: buck A → strip, buck B → 5V/GND sub-bus → ESP32 / BT / PAM8403, divider → pin 5
│       └── esp32_pinout.webp   ← the user's ESP32 38-pin pinout (source of truth for physical pins)
├── docs/
│   └── websocket-protocol.md  ← shared protocol spec between firmware and app (v2.3)
└── README.md
```

## Current Progress

**The project is finished (closed by the user on 2026-12-25): hardware, firmware, app and the outdoor (park) test are all done.**

Park test results (user's own, in `README.md` 「戶外公園測試」, written up 2026-12-01):
- Control range is about 60–70m.
- Asphalt, sidewalks and gentle slopes are fine. Gear 3 is only about walking speed.
- Tank turns often slip and spin in place; the user suspects uneven weight on the wheels.
- A full charge lasts a long time with music and lights on. The motors get hot after long driving.
- Motor noise drowns out the music even at full volume.

**App** (`app/`, Flutter 3.50.4, Android-only, portrait, package `com.gray.grani`):
- **Layout**: a single page, laid out top to bottom:
  - The status bar is fixed at the top.
  - A scrolling middle holds the light panel and the music panel.
    - Lights: an `ExpansionTile`, collapsed by default, showing the current colour and effect. Expanded: MS Paint 20-colour palette + rainbow, 5 effects, brightness, speed.
    - Music: the player only (title, draggable seek bar, prev/play/next). A 「清單」 button opens the song list as a bottom sheet.
  - The drive panel is fixed at the bottom: gears on the left (vertical), the `flutter_joystick` in the centre (snapping 0.2), and a round stop button on the right. It sits outside the scroll view so vertical drags don't scroll.
- **Protocol logic**: `lib/models/car_protocol.dart`, pure Dart and unit-tested.
- **Connection**: `lib/services/car_connection.dart` handles reconnect every 2s, a 500ms idle ping, and light messages throttled to 100ms. On connect it pushes the remembered gear and light settings.
- **Wi-Fi binding**: done natively in `MainActivity.kt` via a method channel; wifi_iot was rejected because it adds location and WRITE_SETTINGS permissions.
- **Music**: `photo_manager` scans audio and `just_audio` plays it. Foreground only: it pauses on paused/hidden.
- **Device**: a wakelock keeps the screen on. `shared_preferences` remembers host, gear and light. The manifest sets `usesCleartextTraffic` for `ws://`.

| Phase | Status |
|-------|--------|
| 1 Procurement | Done 2026-10-08 |
| 2 Power system | Done (assembly steps 1, 5, 7) |
| 3 Chassis & motors | Done 2026-10-20 (steps 2–4, 6) |
| 4 ESP32 firmware | Done 2026-10-21: flashed; every acceptance test in `plan/實作步驟.md` step 8 passed |
| 5 Audio | Done: BT → PAM8403 on buck B; no noticeable hum on battery |
| 6 Flutter app | Done 2026-10-25 (declared final). Phone-tested indoors 2026-10-22, then the layout, light collapse, music seek and song-list sheet changed and the firmware got inner-wheel turning. Release white screen fixed 2026-10-23. `flutter analyze` clean, 9 unit tests pass. Spec: `plan/app_plan.md` v0.9 |
| 7 Integration testing | Done: park test of range, turning and battery life (results above) |

Measured on the car (2026-10-20/21):
- FR and RR spin backwards, so `invert` is set for them.
- With the wheels lifted, the motors start at 35%.
- Stress test passed (all motors + full strip + loud music): no ESP32 reset.
- `BATTERY_CALIBRATION` is 0.995. At 0.91 the meter read 8.06V and the page 7.37V. The earlier "reads 10% high" estimate came from USB-only readings and was wrong.

**Firmware**: `firmware/src/main.cpp`, protocol v2.3; the full settings table is in `plan/esp32_plan.md` §7. It builds clean with `-std=gnu++17`, and `static_assert` checks the constexpr mixing, duty and battery logic at compile time.
- **Network**: open AP `Grani`, WebSocket on port 81. A backup control page (`src/control_page.h`, port 80) drives the car with the same protocol from any browser, no app needed.
- **Drive**: skid-steer mix, `TURN_SCALE` 0.4, ~0.3s soft start, DRV8833 slow decay, `INVERT` on FR and RR.
- **Speed**: the outer side's duty = 35% + (gear top − 35%) × |side|. Gear tops are 35 / 50 / 70%, so gear 1 is a fixed 35%. The default gear is 1. The inner side scales proportionally and stops below 0.9 × 35% (see Drive Control).
- **Safety stops**: 1s heartbeat timeout, any client disconnect, and an immediate `stop`.
- **Battery**: ~3s EMA. Low alert at ≤ 6.8V, cleared at ≥ 6.9V. Cutoff at ≤ 6.4V, latched until reboot. On USB alone it reads cutoff, which is expected.
- **Underglow**: solid / breathe / blink / chase / flow at speed 1–10, with a 1500mA limit.
  - `flow` is a brightness wave moving along the strip.
  - An optional `rainbow` flag cycles the hue: solid slowly changes color, and flow becomes a moving rainbow.
- **Bench test**: the per-motor test page is `firmware/bench/step6_7_test.cpp`. It isn't built; copy it over `src/main.cpp` to diagnose a single motor.

## Key Hardware Facts

- **ESP32**: 38-pin Type-C variant with CP2102 USB chip (3 units: 1 main, 1 dev/test, 1 spare). Powered from 5V buck B into the **5V/VIN pin** (uses the dev board's onboard 3.3V regulator). The standalone AMS1117 module is **not used** — linear drop from 8.4V overheats it.
- **Battery**: 4× Samsung 25R 18650 in 2S2P → 7.4V nominal, **8.4V full**, ~5000mAh. Cells arrived at 3.53–3.59V; within 0.1V of each other is fine (≤ 0.05V ideal).
  - **Holder**: two dual-slot 18650 boxes, 2 cells in series each (≈7.7 × 4.1cm, spring end = cell negative, red/black leads at one end, series link at the other). The boxes are paralleled: red to red → BMS 8.4V, black to black → 0V, and each box's soldered midpoint tied together → 4.2V.
  - **Why**: the original integrated 2S2P box shorted on 2026-10-09 when cells were inserted. Its internal link wire burned; its +/− markings were likely wrong. It is listed as damaged in §10.
  - **Inserting cells**: once the boxes are paralleled, one reversed cell is a dead short. Verify each box alone first; a reversed cell in a lone series box only cancels voltage. After wiring, probe each empty slot's polarity before inserting the cell (see `plan/實作步驟.md` step 1).
  - The boxes are spring-contact — strap the cells down so vibration doesn't cause brownouts.
- **Charger board**: MRB045 USB-C boost charger, factory-set to 2S output / 2A input (red marks on the back). **Charge-only — no discharge protection.** Onboard CR (charging) / OK (full) LEDs, so no external charge LED. VIN/GND pads unused; BAT/GND go to the BMS ⊕/⊖. If a C-to-C cable doesn't charge, use A-to-C.
- **BMS**: 2S 20A balance board (100mA balancing). Pads: 0V = B−, 4.2V = midpoint, 8.4V = B+, ⊕/⊖ = P+/P− (charge and discharge share one port). Each battery box only has red/black leads, so a midpoint wire must be soldered to each box's series link (cells removed), and the two midpoints tied together. The board may output 0V until woken by plugging in USB-C.
- **Fuse**: mini (ATM) inline holder + 5A mini fuse between BMS ⊕ and the KCD1 switch (7.5A if motor starts blow it). The BMS only trips around 20A; the fuse protects the 24AWG wiring.
- **Main switch**: KCD1 rocker (6A) after the fuse; every load is downstream of it. The user's unit is a 3-pin **SPDT changeover with no lamp**: the middle pin connects to one outer pin when ON and to the other when OFF.
  - Wiring: fuse → the outer pin that connects only when ON; middle pin → + bus.
  - Leave the third pin unconnected and insulated. Wired this way it is never live. **Never tie it to GND**: in OFF it connects to the middle pin and would short the battery.
  - Power indicator: green LED + 330Ω on the buck B output.
  - SS12D07 (~0.5A) is **not used**.
- **Distribution**: after KCD1 the trunk goes to a perfboard power distribution board (+ bus and GND bus); every branch (bucks, DRV8833 VM, battery divider) is soldered there, and the divider resistors sit on that board. Phase-2 wiring is all wires soldered directly to pads — no header pins (see `plan/images/power_wiring.svg`).
- **5V rails**: two MP1584 bucks (measure 5.0V before connecting loads; adjustable units have a trimmer).
  - **A** feeds the LED strip.
  - **B** feeds a separate 5V/GND sub-bus on the perfboard: ESP32 VIN, XY-BT-Mini, PAM8403 and the power LED. ESP32 VIN must never touch the battery + bus.
  - The ESP32 has 10µF from EN (pin 2) to GND so it boots cleanly at power-on.
- **Motor drivers**: 2× DRV8833 modules. The spare replaced a dead #1 on 2026-10-20 (see Known Issues), so none is left; suggest buying 1–2 more. Pins IN1–4, OUT1–4, VCC, GND, EEP, ULT (check silkscreen). **VCC is the motor supply (VM, battery voltage, 2.7–10.8V)**, not logic power. EEP (enable / nSLEEP) must be tied to 3.3V or the motors won't run. The user's modules have an onboard pull-up of about 13kΩ between EEP and VCC (measured 2026-10-19). Tying EEP to ESP32 3.3V (pin 1) is still fine: at 8.4V about 0.4mA per module flows into the 3.3V rail. ULT (fault output) unused. 1.5A cont / 2A peak per channel.
- **Motors**: TT motors rated 3–6V. Battery is up to 8.4V, so firmware caps PWM at `MAX_DUTY` ≈ 70%. Each motor gets a 0.1µF ceramic cap across its terminals.
- **Chassis**: two-layer acrylic, 25.6 × 15 cm, ~3cm between layers; the middle layer holds BMS | two battery boxes (~2cm tall) | charger board (USB-C out the side). Boxes front-to-back (cells across the car) take ~7.7cm of width, so the total is ~14.4cm of the 15cm width. Side by side they take ~8.2cm, ~14.9cm total. Measure the real parts first. BMS next to the battery keeps the unprotected battery→BMS wires short; the charger must be screwed or hot-glued down because USB-C plugging pushes on it. Everything else is on the top deck. Acrylic cracks if screws are overtightened or it hits a curb. Wheels: 65mm TT-shaft (double-D) rubber, included in the kit. Motors hang under the bottom plate, so the middle layer is fully free for the battery pack. Each motor is stuck on with foam double-sided tape and zip-tied through its two through-holes; the kit's plate has only 2 bracket slots. No super glue (brittle, fogs acrylic) and no hot glue alone (softens at motor temperature). Ground clearance is ~2.3cm at the motor housings and ~4cm at the bottom plate. Motor leads run up through the bottom plate's holes, ~20–25cm long; rear-motor leads reach the DRV8833s on the front half of the top deck.
- **LEDs**: one WS2812B strip (60 px/m, 1m) for underglow only. **Head/tail lights were dropped on 2026-10-09** — the strip is bright enough and the round modules are hard to solder; the 6 WCMCU-2812B round modules are listed as unused, and GPIO18 is free. Firmware limits total LED current with `FastLED.setMaxPowerInVoltsAndMilliamps(5, 1500)`. The data line needs a 100Ω series resistor. ESP32's 3.3V data is below WS2812B's 3.5V spec at 5V. If flicker appears, put one round module between GPIO19 and the strip as a level shifter: power it through a 1N4148 (~4.3V) so it accepts 3.3V and re-drives the signal, and count it as one extra pixel in firmware. The strip's own pixels share one 5V trace, so the diode can't go on the strip itself.
- **Wiring**: 24AWG silicone wire throughout; the main trunk (battery → switch → distribution point) uses two 24AWG strands in parallel.
- **Battery sense**: 30kΩ (3× 10kΩ) / 10kΩ divider (÷4) → **GPIO34 (ADC1)**. Never use a 1:1 divider (8.4V → 4.2V damages the ADC pin). ADC2 pins are unusable while Wi-Fi is active.
- **Audio**: XY-BT-Mini is a decoder only (no amp): 5V into its BAT +/− pads, line out from its R/GND/L pads to the PAM8403 input. PAM8403 is bridge-tied (BTL) — speaker negative must **never** be connected to ground. The XY-BT-Mini takes one phone at a time: while one is connected it is invisible to others (observed 2026-10-23). To switch phones, disconnect or turn off Bluetooth on the first one.

## GPIO Map

**The user's actual board pinout is `plan/images/esp32_pinout.webp` — always use it for physical pin numbers.** ESP-WROOM-32 38-pin dev board (Type-C, CP2102). With USB facing down, the left row is pins 1–19 top to bottom and the right row is pins 38–20 top to bottom. If the module were WROVER (PSRAM), GPIO16/17 would be taken — move RR to GPIO21/22.

| Function | GPIO | Physical pin |
|----------|------|--------------|
| FL motor IN1 / IN2 | 25 / 26 | 9 / 10 |
| FR motor IN1 / IN2 | 27 / 13 | 11 / 15 |
| RL motor IN1 / IN2 | 32 / 33 | 7 / 8 |
| RR motor IN1 / IN2 | 16 / 17 | 27 / 28 |
| Underglow strip data | 19 | 31 |
| Battery voltage ADC | 34 | 5 |
| 3.3V out (DRV8833 EEP) | 3.3V | 1 |
| 5V in (VIN; outputs USB 5V when on USB) | VIN | 19 |
| GND | GND | 14, 32, 38 |

Avoid: GPIO6–11 (flash), 34–39 as outputs (input-only), 0/2/5/12/15 (strapping), 1/3 (serial), 14 (PWM glitch at boot).

## Drive Control (skid-steer)

The app sends `vy` (forward +) and `w` (turn, clockwise +), each −1.0 to 1.0. The ESP32 mixes them per side; both wheels on a side get the same command:

```
Left  (FL, RL) = vy + w
Right (FR, RR) = vy - w
```

- **Turn scale**: multiply `w` by `TURN_SCALE` before mixing. It is 0.4; 0.6 rotated too hard on the ground. Skid turning drags the tires and draws more current than driving straight.
- **Normalize**: if either side's |value| > 1, divide both by the max.
- **Duty** (`sideDuty`):
  - Outer side (larger |value|): `MIN_DUTY` 35% + (gear top − 35%) × |outer|. Gear tops are 35 / 50 / 70% (gear 1 is a fixed 35%). |value| < 0.05 counts as stop.
  - Inner side: outer duty × |inner| / |outer|. Below `MIN_DUTY` × `INNER_STOP_RATIO` (0.9) it stops; otherwise it is at least `MIN_DUTY`.
  - Why (2026-10-22): the old formula started every non-zero side at 35%, so a diagonal push barely differed left to right (identical in gear 1) and the car only drove straight. Below 35% the motors can't turn anyway.
- **Per-motor**: each motor keeps its own driver channel and `INVERT` flag. Left and right are mirror-mounted; FR and RR are inverted.
- **Ramping**: speed changes ramp from 0 to full in ~0.3s; `stop` skips the ramp. Motors are driven in DRV8833 slow decay.

Resulting directions (use as the assembly test table):

| Action | Input | Left (FL, RL) | Right (FR, RR) |
|--------|-------|---------------|----------------|
| Forward | vy=1 | ↑ | ↑ |
| Backward | vy=−1 | ↓ | ↓ |
| Rotate Left | w=−1 | ↓ | ↑ |
| Rotate Right | w=1 | ↑ | ↓ |
| Forward + right turn | vy=1, w=0.5 | ↑ fast | ↑ slow |

## Features (all implemented in firmware)

| ID | Feature |
|----|---------|
| F1 | Wi-Fi WebSocket motor control (vy / w → left/right sides, skid-steer) |
| F2 | Bluetooth A2DP music (handled by XY-BT-Mini, not ESP32) |
| F3 | Underglow LED strip effects (solid / breathe / blink / chase / flow, optional rainbow) |
| F4 | Speed gear 1–3: full stick = 35 / 50 / 70% duty; any non-zero input starts at 35% |
| F5 | Battery voltage → percentage in app; warn at 6.8V, stop motors at 6.4V (averaged over seconds) |

## Development Notes

- Start firmware in **Wi-Fi AP mode** (ESP32 creates its own hotspot, default IP 192.168.4.1). Switch to STA mode later if needed.
- **Heartbeat**: app sends move commands every 50–100ms while driving and a ping every 500ms when idle. ESP32 stops all motors if no valid message arrives for >1s.
- **Protocol (v2.3, open AP `Grani`, `ws://192.168.4.1:81`)**: app sends `move {vy, w}`, `stop` (immediate, no ramp), `gear`, `underglow`, `ping`. ESP32 pushes `status {battery, voltage, alert, gear}` every 2s and on connect / alert change. After `alert = "cutoff"` the ESP32 ignores `move` until reboot.
- Audio and LEDs are on separate 5V bucks to keep audio/LED load from browning out the ESP32.
- **Assembly is complete.** The steps (1–8), acceptance tests and a troubleshooting table are in `plan/實作步驟.md`. Re-run its step 8 acceptance table after any hardware or firmware change.
- **Flashing**: KCD1 OFF → USB → upload → unplug USB → KCD1 ON. If the upload fails, hold BOOT.
  - Never let the battery and USB feed VIN at the same time. That makes serial monitoring on battery impractical, so the firmware exposes its state over Wi-Fi instead (control page / `status`).
- **Outdoor use**: sidewalks and concrete only. Avoid curbs, large joints, grass, gravel and puddles (electronics aren't waterproof). Keep the car in sight; the heartbeat stops it if Wi-Fi drops.
- **Low voltage**: the BMS hard-cuts at roughly 2.5–3.0V per cell (whole car shuts off). The firmware stops the motors earlier (6.4V pack) and warns the app. Still turn the main switch off after use, and charge with it off.

## Known Issues & Fixes

Hit during bring-up.

- **FastLED must stay at 3.7.8.** PlatformIO's `espressif32` platform ships Arduino core 2.0.17 (ESP-IDF 4.4). FastLED 3.10.x detects RMT via `SOC_RMT_SUPPORTED`, which only exists in IDF 5, so on IDF 4.4 it falls back to the generic bit-banged driver (serial prints `WARN: Using GENERIC fallback clockless controller`). The timing is wrong, every bit reads as 1, and the whole strip lights full-brightness white. 3.7.8 uses the `idf4_rmt` driver and works. Don't bump FastLED unless also moving to Arduino core 3.x (IDF 5); after any LED library/core change, check serial for that warning. A full-white strip means bad data, not wiring order — tell the user to unplug USB (60 px white ≈ 3.6A).
- **Upload fails with `Wrong boot mode detected (0x13)` or `Invalid head of packet (0xE8)`** (the latter seen 2026-10-19, after the step 6–7 wiring was soldered): this board's auto-reset doesn't enter download mode. Hold BOOT during `Connecting...` until `Writing at`, or BOOT + tap EN, then upload. Permanent fix: 10µF between EN and GND.
- **First build** downloads the toolchain (~15 min). A transient `SSL: CERTIFICATE_VERIFY_FAILED` on every mirror cleared on retry; if persistent, suspect antivirus HTTPS scanning.
- **Agents on Windows**: `pio` is not on PATH in Git Bash — use `~/.platformio/penv/Scripts/pio.exe`. Never leave the shell's cwd inside `firmware/.pio/` (e.g. after reading library sources): Windows locks the folder and PlatformIO can't replace the library (`WinError 32`). If a library update half-failed, `cd` out, delete `.pio/libdeps/esp32dev/<lib>`, rebuild. Builds longer than a few minutes should run in the background.
- **BMS stays off after wiring (2026-10-09)**: a cold joint on the BMS 0V pad caused it. The pad carries two twisted black leads.
  - Symptoms: ⊕/⊖ read 6.7V while the cells were at 7.08V. With USB-C in, ⊕/⊖ read 9.4V (the charger's no-battery voltage) and the cell voltage did not rise.
  - Measuring on the solder blob read normal; a continuity test from the back-side pad ring to the wire finds it.
  - Fix: pre-tin the twisted leads, flux, ~370°C, and reflow until the solder wets the pad. After that, charging pulled ⊕/⊖ to ~7.6V with the red CR LED on.
  - The MRB045 reads ~9.4V at BAT/GND with no battery; that's normal for this boost charger. Only ≥12V means it is set to 3S.
- **KCD1 is not the lighted type (2026-10-11)**: the docs had assumed a 3-pin lighted rocker with its lamp pin to GND.
  - Continuity on the real part: ON = pins 1-2, OFF = pins 2-3, 1-3 never.
  - That makes it an SPDT changeover, so the old "lamp pin → GND" step would have shorted the battery whenever the switch was OFF.
  - Before assigning any 3-pin switch's pins, continuity-test every pair in both positions.
- **ESP32 VIN wired to the battery + bus (2026-10-19, caught before the battery went in)**: the user put ESP32 pin 19 on the big bus instead of the buck B 5V sub-bus.
  - Symptom on USB alone: the test page read the "battery" at about 5.0V, and the strip lit even though buck A had no battery input.
  - Moved to the sub-bus. Battery + bus to GND then read 4.6V while the 5V sub-bus read 5.04V. That is normal: USB back-feeds through buck B's high-side body diode, about 0.4V below the sub-bus.
  - Check on USB alone: the battery + bus must read **below** the 5V sub-bus. Equal or higher means 5V is tied to the battery bus somewhere. Find it by lifting the bus wires one at a time and measuring each freed end.
  - For the first battery power-up, lift both bucks' OUT+ wires and confirm OUT+ = 5.0V with ESP32 pin 19 = 0V before re-soldering.
- **One DRV8833 LED blinking, the other steady (2026-10-19)**: the blinking module's VCC joint to the battery bus was bad. That module was fed only through its ~13kΩ EEP pull-up and sat at the edge of undervoltage lockout. Reflowing the VCC joint fixed it, and both LEDs stay lit. Both modules share one bus, so a blink on only one points to that module's own VCC/GND joint.
- **Motors hum but don't turn (2026-10-20)**: the first test firmware drove the DRV8833 in fast decay (PWM on IN1, IN2 low) at 20kHz and 45%. The motor current collapsed every off-period, and the TT motors only hummed with the wheels lifted at 8.3V. Switched to slow decay: forward = IN1 high and IN2 PWM at (255 − duty); reverse is the mirror; stop = both low (coast). Use slow decay in the real firmware too.
- **DRV8833 #1 dead (2026-10-20)**: after the slow-decay fix, both rear motors (#2) turned but both front motors (#1) only hummed.
  - #1 had 8.2V on VCC–GND and correct IN signals. Unloaded, OUT1–OUT2 read about −5V in reverse, but the module could not drive a motor.
  - A brand-new motor with no capacitor also only hummed.
  - Replacing #1 with the spare fixed it.
  - #1 was the module with the earlier bad VCC joint (blinking LED). That joint is the prime suspect, though the cause is unconfirmed. Possible causes: an intermittent VM during driving, which loses the bulk cap and lets the motor's inductive kick overvolt the chip; long reflow heat; or a factory defect.
  - Isolate this kind of fault by moving a known-good motor to the other driver.
- **First APK build (2026-10-21)**: `flutter build apk --debug` took ~30 min the first time (Gradle 9.1 download); later builds are much faster. Run it in the background.
  - It builds even though `flutter doctor` reports "Android license status unknown".
  - Gradle warns that `photo_manager` still applies the Kotlin Gradle Plugin, and a future Flutter will refuse to build it. If that happens, upgrade photo_manager or swap the music scanner.
  - Still true for photo_manager 3.12.0, the latest on 2026-12-25.
- **`material.dart` deprecated (2026-12-25)**: since Flutter 3.47 it is replaced by `package:material_ui`. Android Studio showed this as "issues that can be fixed by running `dart fix`". The app is migrated; new files import `package:material_ui/material_ui.dart`.
- **Keep AGP at 9.4.x on Flutter 3.50.4**: 9.4 is the newest AGP this Flutter supports. Decline Android Studio's AGP upgrade prompt (on 2026-12-25 the project was found bumped to 9.5.3 and was reverted to 9.4.1).
- **Android Studio can't run the app (2026-12-25, fixed)**: two causes found in `idea.log` and `.idea`.
  - `app/android` was opened instead of `app`. That window is a plain Gradle project with no Flutter run button. Always open `app/`.
  - In `app/`, the Dart SDK pointed to the standalone scoop Dart (`scoop/apps/dart/current`), not the one inside Flutter. The plugin finds Flutter through the Dart SDK path, so it shut down its device daemon.
  - Fix: Settings → Languages & Frameworks → Flutter → SDK path `C:\Users\Gusty\scoop\apps\flutter\current`.
- **Release APK opens to a white screen (2026-10-23)**: debug worked, but release stayed on the white launch background.
  - Cause: `shared_preferences_android` 2.5.1 calls Kotlin through JNI (Pigeon JNI) but shipped no R8 keep rules. R8 removed `SharedPreferencesApiRegistrar.getAll`, so `SettingsStore.load()` threw `NoSuchMethodError` before `runApp`. Debug builds skip R8, so they were fine.
  - Fix: upgrade to 2.5.2, which adds consumer R8 rules (locked in `pubspec.lock`).
  - 2.5.5 dropped those rules again and relies on `jni` ≥ 1.1.1. Checked 2026-12-25 on Flutter 3.50.4: the release APK keeps `getAll` and starts normally.
  - Diagnose: `adb logcat -v brief --pid=$(adb shell pidof com.gray.grani)` shows the `Unhandled Exception`. `adb` is at `~/AppData/Local/Android/Sdk/platform-tools/adb`.
  - After any plugin upgrade, test a release build on the phone; more plugins (e.g. `path_provider_android`) are moving to JNI.
- **LED strip leads**: 3-wire connector is red = 5V, green = DIN, white = GND (verify silkscreen); the extra 2-wire pair is power injection — insulate each bare end separately if unused. Connect at the DIN (arrow start) end.

## Files to Read First

When starting work on a specific area:
- **Firmware logic**: read `plan/esp32_plan.md` §4–7 (power, motors, GPIO, current firmware settings) and `firmware/src/main.cpp`
- **App UI/UX**: read `plan/app_plan.md`
- **WebSocket protocol**: read `docs/websocket-protocol.md`
- **Parts/wiring reference**: `plan/esp32_plan.md` §3–4 and §6
- **Assembly steps, acceptance tests and troubleshooting (what the user is working on now)**: `plan/實作步驟.md`
- **ESP32 pins**: `plan/images/esp32_pinout.webp` (the user's board); diagrams should label physical pin numbers, not just GPIO numbers
