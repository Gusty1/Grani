# AGENTS.md — Project Context for AI Agents

## What Is This Project?

**Grani** is a personal hobby project: a Wi-Fi-controlled RC car built on an ESP32 microcontroller, with a companion Android app written in Flutter.

- The car uses a **Mecanum wheel 4WD chassis** for omnidirectional movement (forward, backward, rotate, strafe).
- Control is via **Wi-Fi WebSocket** from the Flutter app to the ESP32.
- **Bluetooth A2DP** is used independently for music playback through on-board speakers (handled by a separate XY-BT-Mini module, not the ESP32).
- All hardware has been purchased. Total cost: NT$3,318.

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
│   ├── src/main.cpp       ← Entry point — currently a stub
│   └── platformio.ini     ← Board: esp32dev, libs: FastLED, WebSockets, ArduinoJson
├── app/                   ← Flutter Android app — directory exists, not yet initialized
├── plan/
│   ├── esp32_plan.md      ← Full hardware spec, parts list, wiring, execution phases
│   └── app_plan.md        ← Flutter screen layouts and UX logic
├── docs/
│   └── websocket-protocol.md  ← (planned) shared protocol spec between firmware and app
└── README.md
```

## Current Progress

**Phase 1 (Procurement) — COMPLETE**
All hardware has been purchased and is on hand.

**Phase 2 (Power system assembly) — NOT STARTED**
Build the 2S2P 18650 battery pack, BMS board, buck converters, and switches.

**Phase 3 (Chassis assembly) — NOT STARTED**
Assemble the Mecanum wheel chassis, mount motor driver boards.

**Phase 4 (ESP32 firmware) — STUB ONLY**
`firmware/src/main.cpp` exists with a Serial.begin and two empty TODO functions. No real logic yet. PlatformIO project is configured with the correct libraries.

**Phase 5 (Audio) — NOT STARTED**
Wire XY-BT-Mini → PAM8403 → speakers.

**Phase 6 (Flutter app) — NOT STARTED**
`app/` directory exists but `flutter create` has not been run yet.

**Phase 7 (Integration testing) — NOT STARTED**

## Key Hardware Facts

- **ESP32**: 38-pin Type-C variant with CP2102 USB chip (3 units: 1 main, 1 dev/test, 1 spare)
- **Motor drivers**: 2× DRV8833 dual-channel boards (drives 4 TT motors total), 1 spare
- **Power**: 4× Samsung 25R 18650 in 2S2P config → 7.4V ~5000mAh. BMS board handles charging via built-in USB-C port.
- **LEDs**: WS2812B round modules for head/tail lights (×6), WS2812B strip for underglow (×3 × 1m). Firmware must cap strip brightness at 50% to stay within the 5V buck converter's current limit.
- **Switch**: SS12D07 is rated ~0.5A — only suitable for the ESP32/logic rail, NOT the motor main rail.

## Mecanum Wheel Motor Layout

Viewed from above, rollers must form an **X pattern**. Motor directions for each movement:

| Action | FL | FR | RL | RR |
|--------|----|----|----|----|
| Forward | ↑ | ↑ | ↑ | ↑ |
| Backward | ↓ | ↓ | ↓ | ↓ |
| Rotate Left | ↓ | ↑ | ↓ | ↑ |
| Rotate Right | ↑ | ↓ | ↑ | ↓ |
| Strafe Left | ↓ | ↑ | ↑ | ↓ |
| Strafe Right | ↑ | ↓ | ↓ | ↑ |

## Planned Features (firmware)

| ID | Feature |
|----|---------|
| F1 | Wi-Fi WebSocket motor control (6 directions + stop) |
| F2 | Head/tail WS2812B LED color + brightness |
| F3 | Bluetooth A2DP music (handled by XY-BT-Mini, not ESP32) |
| F4 | Underglow LED strip effects (solid/breathe/chase/flash) |
| F5 | Speed gear 1–3 (40% / 70% / 100% PWM cap) |
| F6 | Total odometer stored in SPIFFS (write every 100m or on shutdown) |
| F7 | Battery voltage via ADC voltage divider → percentage shown in app |

## Development Notes

- Start firmware in **Wi-Fi AP mode** (ESP32 creates its own hotspot). Switch to STA mode later if needed.
- Implement a **WebSocket heartbeat**: if no command received for >1s, auto-stop all motors. Prevents runaway if phone disconnects.
- SPIFFS write budget: ~100k writes. Do NOT write odometer every second.
- WS2812B data lines need a 100Ω series resistor (modules purchased are the no-capacitor variant).
- Audio section should use a **separate 5V buck converter** to isolate it from the motor power noise.
- The BMS STDBY pin logic may be inverted on some boards — test before finalizing the charge indicator LED circuit.

## Files to Read First

When starting work on a specific area:
- **Firmware logic**: read `plan/esp32_plan.md` sections 4–10
- **App UI/UX**: read `plan/app_plan.md`
- **WebSocket protocol**: read `docs/websocket-protocol.md` (once created)
- **Parts/wiring reference**: `plan/esp32_plan.md` sections 3–4
