# Maltbee Turnout Controller

Firmware for an ESP32-WROOM-32 board that drives up to eight Tortoise slow-motion switch machines. It receives JMRI turnout commands through Loco2MQTT, publishes a receipt for each command it receives, and publishes the last commanded direction for each turnout. Each Tortoise uses its two motor connections, terminals 1 and 8.

Built with Test-Driven Development and Hexagonal Architecture — domain and application logic is tested natively on a desktop, independent of the ESP32 hardware.

## Requirements

- PlatformIO
- ESP32-WROOM-32 dev board
- C++17 compiler (for native tests)

## Building and Testing

```bash
pio test -e native            # run native unit tests
pio run -e esp32dev           # build firmware
pio run -e esp32dev --target upload
pio device monitor
```

On Windows, if `pio test -e native` builds but the test binary fails to run, make sure your MinGW `bin` directory is ahead of any other GCC/MinGW installs on `PATH` — see `CLAUDE.md` for details.

## First-Time Setup

Setting up a board for the first time? See
[docs/first-time-setup.md](docs/first-time-setup.md) — a wireless,
no-computer-required walkthrough for customers.

## How the firmware is organized

- `src/main.cpp` selects the boot mode, assembles the ESP32 adapters, and runs the polling loop.
- `lib/McsCore/src/domain/` contains turnout direction control and commissioning logic. `lib/McsCore/src/adapters/` connects it to GPIO, Wi-Fi, MQTT, USB serial, and flash storage.
- `test/` exercises the domain and portable adapters on a desktop. The `esp32dev` build separately checks the Arduino code and hardware wiring in `main.cpp`.

See [the software class list](docs/software-class-list.md) for the Loco2MQTT topics and class responsibilities.
