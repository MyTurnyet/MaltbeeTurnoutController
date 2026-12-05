# ESP32 Turnout Controller — Software Class List

> Source of truth: [ESP32 Turnout Controller — Software Class List](https://docs.google.com/document/d/1jbSANH3e8IK4dgGmmz0WCU5wKDMwLRFA2LSdcXLwdoc/edit) (Google Doc). Pulled into the repo on 2026-08-15, re-synced same day to pick up the Node Configuration/Commissioning and Wireless Commissioning sections (superseding an earlier revision at doc id `1pA2lRrbFkzAZD5v-xEVw-N_5N47QN5GiCVkWwlXZWMM`). Re-sync this file if the doc changes again.

> The repository copy describes the current Loco2MQTT integration and direction-only turnout control. The linked Google Doc predates these changes.

## Loco2MQTT integration and shared libraries (2026-10-28)

The board no longer talks to JMRI's MQTT topics directly. It listens for the states **Loco2MQTT** publishes and reports its last commanded directions, using code shared with the MaltbeeController project through two public PlatformIO libraries pinned by tag in `platformio.ini`:

- [`mcs-core`](https://github.com/MyTurnyet/mcs-core) — the `Clock` port (`unsigned long nowMilliseconds()`).
- [`mcs-net`](https://github.com/MyTurnyet/mcs-net) — `MqttTransport`/`MdnsResolver` ports, `BrokerAddressResolver`, the `MqttLink`/`WiFiLink`/`EspMdnsResolver` adapters, the Loco2MQTT `/state` listener (`BasicLoco2MqttStateSource<N>`), presence (`NodePresenceTopics`, `NodePresenceAnnouncer`, `NodeIdentityGuard`) and test fakes (`testing/FakeClock.h`, `FakeMqttTransport.h`, `FakeMdnsResolver.h`).

| Concern | Now | Replaced |
|---|---|---|
| Commands in | `Loco2MqttCommandSource` listens on `loconet/turnout/<LocoNet address>/state` (payload `CLOSED`/`THROWN`) and calls `TurnoutCommandSink` through a `GatedCommandSink` | `MqttCommandSource` on `track/turnout/<id>` |
| Command receipts | The board publishes `mtc/<node id>/turnout/<LocoNet address>/received` with the received `CLOSED` or `THROWN` payload. This topic is publish-only and receipts are non-retained. | |
| Positions out | `Loco2MqttPositionReporter` publishes `mcs/turnout/<LocoNet address>/position` (`CLOSED`/`THROWN`), never retained; `PeriodicPositionRepublisher` re-sends all positions on connect and every 30 s | `MqttPositionReporter` (retained, `track/turnout/<id>`) |
| Presence | `NodePresenceAnnouncer` publishes `online` and the board's MAC suffix on `mcs/turnout/<node id>/status` and `/mac`, never retained, on connect and every 30 s; the client id is `maltbee-turnout-<last 4 of MAC>` | retained `node/<id>/status` plus a 500 ms boot-time check |
| ID clash | `NodeIdentityGuard` latches when a different MAC appears on this node's `/mac` topic; `NodeIdentityGate` then closes the `GatedCommandSink` and `ControllerNode::blocked()` drives the fast blink. Detection is continuous, so a clash can appear up to ~30 s after boot | `NodeIdCollisionGuard`, `NodePresenceReporter`, `MqttNodePresenceReporter` |
| Broker address | `BrokerAddressResolver` tries mDNS `loco2mqtt.local` first (at most once per 60 s) and falls back to the configured broker host | configured host only |
| LocoNet addresses | `NodeConfig::locoNetAddresses()` (0 = unconfigured, otherwise 1–2048, no duplicates); set with the serial command `address <n> <locoNetAddress>` or the setup page's per-channel LocoNet Address field | — |

Loco2MQTT re-publishes every known state about every 30 s. Duplicate commands reassert the output level without generating an extra change report. The controller republishes commanded directions on reconnect and periodically.

Receipts include valid repeated commands and commands blocked by the identity gate.
They describe the board's received direction. GPIO writes and physical movement
are separate observations.

Commissioning and the turnout domain were deliberately **not** shared with MaltbeeController (different config shapes, commands and storage); revisit if the two converge.

Companion to the project notes and the breadboard prototype doc. This
**supersedes** the earlier generic-HAL draft (`docs/esp32-hal-class-list.md`,
now removed): the actual project is the **ESP32 Turnout Controller**
(WiFi/MQTT/JMRI-integrated driver for Circuitron Tortoise stall motors), and
this file reflects the concrete class breakdown from that design, not a
speculative board-agnostic HAL.

Language/toolchain: C++ / PlatformIO. Domain layer is hardware-free and
compiles on the host via PlatformIO's native environment for fast TDD.

Design principles applied throughout:

- **Layering, one direction.** Domain → Adapters → Composition root.
  Dependencies point inward only. Rule of thumb: if a file includes
  `<Arduino.h>`, it isn't domain code — mechanically checkable in CI.
- **Small interfaces per capability**, not per physical pin. `DigitalOutput`
  knows about voltage levels, not turnouts — all turnout semantics live in
  the domain, where they're testable.
- **Dependency Inversion** — domain code depends on pure virtual interfaces
  only, never directly on Arduino/hardware APIs.
- **"Ask, Don't Tell"** — e.g. `Turnout` doesn't expose state for something
  else to poll and diff; it reports changes outward via `PositionReporter`.
- **Composition over inheritance** — inheritance used only to implement
  interfaces.
- **Immutability** — all value objects are immutable, copyable, trivially
  constructible.
- **No statics**, with one documented exception: a single file-scope
  composition root object in `main.cpp`, required by Arduino's
  `setup()`/`loop()` structure. One static as an entry point is categorically
  different from statics scattered through the domain.
- **No dynamic allocation after boot** — the object graph is built once at
  startup.
- **No mocking frameworks** — every port is small enough that a hand-written
  fake implementing the same interface satisfies it in tests.

---

## Value Objects

Immutable, copyable, trivially constructible. No identity, no behaviour
beyond arithmetic on their own values.

| Type | Holds | Why it exists |
|---|---|---|
| `TurnoutId` | small integer | Type safety — can't be passed where a pin number belongs |
| `TurnoutPosition` | Closed \| Thrown | Two-valued, has `opposite()`. The *commanded* concept |
| `Instant` | milliseconds since boot | Wraps the raw counter so `Clock` has a real return type |
| `Duration` | milliseconds | `Instant - Instant = Duration`. Comparable |
| `Level` | High \| Low | Electrical, not logical — deliberately distinct from `TurnoutPosition` |
| `Orientation` | Normal \| Inverted | Maps a commanded `TurnoutPosition` to an output `Level` |
| `TurnoutConfig` | id, output pin, orientation | One turnout's whole configuration |

`Orientation` keeps the logical direction independent of the electrical
level so an inverted installation still reports the commanded direction.

---

## Ports — Driven Side

Pure virtual interfaces the domain calls outward through.

| Interface | Method(s) | Real implementation | Test double |
|---|---|---|---|
| `Clock` | `unsigned long nowMilliseconds()` (from `mcs-core`) | `ArduinoClock` (millis; also offers `Instant now()`) | `FakeClock` (`mcs-net`) — advances only when told |
| `DigitalOutput` | `void write(Level)` | `EspDigitalOutput` | `RecordingOutput` — remembers writes |
| `DigitalInput` | `Level read()` | `EspDigitalInput` | `ScriptedInput` — returns a queued sequence |
| `PositionReporter` | `void report(TurnoutId, TurnoutPosition)` | `Loco2MqttPositionReporter` | `FakePositionReporter` |
| `ConfigStore` | `load()` / `save()` | `NvsConfigStore` | `InMemoryConfigStore` |

**Deliberately dumb ports.** `DigitalOutput` knows about voltage levels, not
turnouts. `FakeClock` makes timer tests deterministic by advancing only when
the test tells it to.

**Note:** this table does not include `PwmOutput` — the currently-scaffolded
`lib/McsCore/src/ports/PwmOutput.h` predates this design and isn't part of it.
Tortoise stall motors are driven via simple direction-level `DigitalOutput`,
not PWM speed control.

## Ports — Driving Side

| Interface | Method | Implemented by | Called by |
|---|---|---|---|
| `TurnoutCommandSink` | `void command(TurnoutId, TurnoutPosition)` | `TurnoutRegistry`, `GatedCommandSink` | `Loco2MqttCommandSource` |

Only one, intentionally. Every external command path — MQTT now, LCC or
fascia buttons later — arrives through this single door.

---

## Domain Classes

### `Deadline`

A one-shot timer for status LED activity. `arm(Instant, Duration)` starts
it, and `expired(Instant)` checks it using wrap-safe elapsed time.

### `Turnout`

Initializes the GPIO to the level for `Closed`. A new command writes the
orientation-correct output level and reports that direction immediately.
`reportCurrent()` republishes the last commanded direction. The controller
receives no physical turnout feedback.

### `TurnoutRegistry`

Owns all eight `Turnout` objects in a fixed-size array. Implements
`TurnoutCommandSink`. `Loco2MqttCommandSource::poll()` queues incoming
commands through `command(TurnoutId, TurnoutPosition)`. `tick()` applies
the latest queued direction for each turnout. The registry drops commands
for other nodes and channel numbers outside 1–8.

### `TopicScheme` (retired 2026-10-28)

Replaced by `PositionTopic` (outbound `mcs/turnout/<address>/position`) and mcs-net's `Loco2MqttTurnoutAddress` (inbound `/state`). Original description: builds and parses MQTT topics. `parse(topic) -> optional<TurnoutId>`,
`topicFor(TurnoutId) -> string`. Pure string work, no network — separated so
topic conventions are testable on the host without a broker.

### `PayloadCodec`

Encodes the commanded `TurnoutPosition` as `CLOSED` or `THROWN`. Inbound decoding goes through mcs-net's `Loco2MqttPayloadCodec`.

---

## Adapters

Thin. Any `if` statement here is a smell — it probably belongs in the
domain.

| Class | Wraps | Notes |
|---|---|---|
| `ArduinoClock` | millis | Elapsed time uses unsigned 32-bit subtraction across rollover |
| `EspDigitalOutput` | digitalWrite | Sets pinMode in constructor |
| `EspDigitalInput` | digitalRead | Reads the BOOT button |
| `NvsConfigStore` | ESP-IDF NVS | Reads legacy configuration and writes a versioned direction-only record |
| `WiFiLink` | WiFi association | Now in `mcs-net` |
| `MqttLink` | broker connection | Now in `mcs-net`; sets a Last Will and Testament, resolves the broker via mDNS first |
| `Loco2MqttCommandSource` | subscription | Drains mcs-net's `Loco2MqttStateSource8`, calls `TurnoutCommandSink` |
| `Loco2MqttPositionReporter` | publish | Implements `PositionReporter`; not retained |
| `Loco2MqttCommandReceipt` | publish | Queues up to 16 receipts per tick, including gate-blocked commands, and publishes them non-retained to `mtc/<node id>/turnout/<address>/received` while connected; drops them otherwise |

NVS stores configuration and the last durably accepted directions in separate
records. The direction record belongs to a specific wiring and address mapping.
Normal boot can restore a complete matching record. Recovery keeps bridges
disabled until all wired outputs have known directions and a complete record
has been committed. The controller publishes commanded directions.

**Why positions are not retained:** Loco2MQTT's broker ignores the retain flag, so
`PeriodicPositionRepublisher` re-sends every position on connect and every 30 s
instead. (Under the earlier JMRI-direct design, positions were retained so a
late-connecting JMRI wouldn't sit on a stale assumption.)

---

## Composition Root

```cpp
class ControllerNode {
public:
    ControllerNode();       // constructs the whole graph
    void begin();
    void tick();
};
```

One file-scope instance in `main.cpp` — the single documented exception to
"no statics." `loop()` calls `tick()` and nothing else. No `delay()` anywhere
in the system.

---

## Test Doubles (no mocking framework)

| Double | Approx. lines | Purpose |
|---|---|---|
| `ManualClock` | ~10 | `advance(Duration)` — makes time a test input |
| `ScriptedInput` | ~15 | Queue of levels to return |
| `RecordingOutput` | ~10 | Last written level, write count |
| `CapturingReporter` | ~15 | Ordered list of reports received |
| `InMemoryConfigStore` | ~15 | Map-backed store |

Under a hundred lines total. If any double starts wanting call-order
assertions or argument matchers, that's the signal the boundary is wrong —
not that a mocking library is needed.

---

## Key Resolved Decisions (context for the class list above)

- **Commands and reports:** The registry keeps the newest pending command per
  turnout. The controller publishes the direction it commands and has no way
  to detect a jam or verify the points reached that direction.
- **Node identity:** one firmware image for every node; identity is a plain
  config field (1–16, chosen from a dropdown during wireless commissioning —
  see [Wireless Commissioning & Field Identification](#wireless-commissioning--field-identification)
  below), stored behind `ConfigStore`. Avoids per-node builds. The device's
  MAC address is used only transiently, to name the temporary setup AP
  before a node has an assigned id. *(Revises the earlier "bench serial `id`
  command" decision — that workflow still exists for bench/manufacturing use,
  see [Node Configuration & Commissioning](#node-configuration--commissioning),
  but is no longer the primary field workflow.)*
- **Turnout numbering:** node-prefixed (Node N owns N01–N16) rather than flat
  blocks — readable without arithmetic, and growth doesn't force
  renumbering.

---

## Firmware Verification

Run `pio test -e native` for direction control, MQTT reporting,
commissioning, and configuration compatibility. Run `pio run -e esp32dev`
to compile the ESP32 boot path and hardware adapters.

## Still Open (not yet blocking class design)

| # | Item |
|---|---|
| 10.2 | Does a confirming payload cause JMRI to fire listeners twice? |
| 10.4 | Send/receive MQTT topics: same, or split? |
| 10.5 | Full serial commissioning command set beyond `id` — see [Node Configuration & Commissioning](#node-configuration--commissioning) below |
| 10.6 | ~~`millis()` 49-day rollover handling in `ArduinoClock`~~ — **Resolved.** The rollover risk wasn't in `ArduinoClock` itself (`Instant`'s `+`/`-` already wrap correctly via plain unsigned arithmetic) but in `Deadline::expired()`, which compared `Instant`s directly (`now >= deadline_`) instead of via subtraction. Fixed with a signed-difference comparison, safe across a single wraparound for any deadline under ~24.8 days out (every duration this firmware arms is sub-minute). Covered by `test_deadline`'s two wraparound test cases. |

The remaining MQTT questions can be checked with `mosquitto_sub` and the
JMRI turnout table.

---

## Node Configuration & Commissioning

Resolves open item 10.5. Covers how a single firmware image becomes a
*specific* node — its identity, WiFi, broker address, and all eight
`TurnoutConfig`s — and how that configuration gets created and updated in
the field without recompiling.

### New Value Object: `NodeConfig`

```cpp
struct NodeConfig {
    NodeId id;
    WifiCredentials wifi;      // ssid, password
    BrokerAddress broker;      // host, port
    array<TurnoutConfig, 8> turnouts;
};
```

Immutable, like every other value object in this design. Updates go through
`with...()` methods that return a new instance (`withId(NodeId)`,
`withWifi(WifiCredentials)`, `withTurnout(index, TurnoutConfig)`) rather than
mutating in place.

- `NodeConfig::factoryDefault()` — a pure function (not shared mutable
  state, so it doesn't violate "no statics") returning what a brand-new,
  uncommissioned node loads.
- `validate(): vector<ConfigError>` — pure function catching pin conflicts
  (two turnouts claiming GPIO 13), an out-of-range node id, etc., before
  anything is saved. Fully host-testable with no hardware.

This sits directly on top of the existing `ConfigStore` port —
`NvsConfigStore` now persists a `NodeConfig` rather than a single
`TurnoutConfig`.

### Commissioning Classes

Same domain/adapter split as the rest of the system.

| Class | Layer | Responsibility |
|---|---|---|
| `CommandLineParser` | Domain (pure) | Parses a raw text line (e.g. `"turnout 1 pin 13 orientation normal"`) into a `ParsedCommand` value. No I/O — trivially host-tested with plain strings in, enum/struct out. |
| `CommissioningSession` | Domain | Holds a draft `NodeConfig`, applies a `ParsedCommand` to produce an updated draft, decides when to call `ConfigStore::save()`. Tested with a scripted list of commands and a `CapturingConfigStore` double — no serial hardware needed. |
| `SerialCommissioningAdapter` | Adapter | Reads bytes off `UartPort`, buffers into lines, hands each line to the parser → session, writes responses back. Thin — just plumbing, per the "any if here is a smell" rule for adapters. |

### Command Set

| Command | Effect |
|---|---|
| `id <n>` | Set node id |
| `wifi <ssid> <password>` | Set WiFi credentials |
| `broker <host> <port>` | Set MQTT broker address |
| `turnout <n> pin <gpio> orientation <normal\|inverted>` | Set one turnout's config |
| `show` | Print the current draft config |
| `save` | Persist the draft via `ConfigStore` |
| `reboot` | Restart so the saved config takes effect |

Older serial turnout commands are still accepted. Their feedback pin,
settle, and timeout values are ignored.

### Why `reboot`, Not Live-Apply

The object graph is built once at startup and never reallocated ("no
dynamic allocation after boot"). Commissioning deliberately does **not**
hot-swap a live `Turnout` or `TurnoutRegistry`. The session only writes a
draft to NVS — nothing takes effect until `ControllerNode`'s constructor
runs again via a soft reboot (`ESP.restart()`), not a live re-wire. This
keeps the composition root's "build once" guarantee intact and avoids an
entire class of "config changed under a running object" bugs.

### Per-Node Workflow

1. Plug into USB, open a serial terminal.
2. `show` — view current config (factory defaults on a fresh board).
3. Set what's needed: `id 3`, `wifi ...`, `broker ...`, `turnout 1 pin 13 fb 36 ...` × 8.
4. `save` — writes the validated `NodeConfig` via `NvsConfigStore`.
5. `reboot` — `ControllerNode` rebuilds from the new config.

One firmware image serves every node; this commissioning step is what
differentiates them — the existing `id 2` example generalized to the whole
config surface, not just node id.

**Note:** the workflow above (USB serial) remains useful at the bench for
manufacturing/testing, but for an end customer with no programming
background, use the wireless workflow below instead — it reuses the same
`CommissioningSession` and `ParsedCommand` domain classes, just fed from a
different adapter.

---

## Wireless Commissioning & Field Identification

Addresses two problems that come up specifically when these nodes are built
by someone else and installed by a non-technical customer:

1. Configuring WiFi/broker/turnout settings without a serial terminal.
2. Telling nodes apart physically once several are installed under the
   layout.

No new hardware is required — this reuses the ESP32 dev board's existing
BOOT button and status LED.

### Entering Setup Mode

Press and hold **BOOT** for about 3 seconds during normal operation, then
release it — not while powering on. (GPIO0, the BOOT pin, is also the
ESP32's own boot-strapping pin: holding it low through a power-on or reset
puts the chip's ROM bootloader into permanent UART download mode before any
application code runs, so this gesture can only be detected live, after the
board has already booted normally — the same reason
`ButtonIdentifyRequestTrigger`'s short-press already works this way.)
Releasing after a qualifying hold reboots the node, which then skips normal
startup and instead:

1. Starts its own WiFi access point named `MTC-Setup-<last 4 hex digits of MAC>`
   (e.g. `MTC-Setup-3F2A`). The MAC is used here only because the node
   has no assigned node id yet — it's never used as identity once
   configured.
2. Runs a captive portal: connecting a phone/laptop to that AP auto-opens a
   setup page, same pattern as consumer WiFi devices (Shelly, Tasmota,
   ESPHome, etc.).
3. Serves a form: home WiFi SSID/password, broker address, a **node id
   dropdown (1–16)**, and per-turnout pin/orientation fields (optional if
   the customer is wiring to your standard harness with defaults).
4. On submit, the node validates and reboots into normal operation with the
   new config.

A factory-fresh board with no valid config yet (`BootMode::NeedsCommissioning`)
still watches for this same hold-and-release gesture — it's the only way
such a board reaches wireless setup, since it has no `ControllerNode`
running yet either.

If several new boards are being set up at once, the customer identifies
*which* physical board they're talking to by its blinking "setup mode" LED
and the AP name shown in their WiFi list — both trace back to a specific
board without needing to already know its id.

### New Classes

| Class | Layer | Responsibility |
|---|---|---|
| `BootButtonGestures` | Domain | Classifies short and long releases from one timestamped BOOT sample. A sampling gap invalidates the current press. |
| `SetupModeRequestStore` | Port | Reports whether a request was saved and distinguishes consumed, absent, and unreadable setup intent. |
| `NvsSetupModeRequestStore` | Adapter | Commits the request and verifies that it can be consumed once in a separate NVS namespace. |
| `CaptivePortalServer` | Adapter | Runs the AP, DNS capture, and HTTP server; serves the setup page |
| `WebFormCommissioningAdapter` | Adapter | Parses HTTP POST fields into the same `ParsedCommand` values used by `CommandLineParser`, hands them to `CommissioningSession` |
| `DeviceIdentity` | Port | `MacAddress mac()` — read-only hardware identity, used only for setup-AP naming |
| `EspDeviceIdentity` | Adapter | Reads the ESP32's burned-in MAC |

`WebFormCommissioningAdapter` and `SerialCommissioningAdapter` are siblings —
both translate an external input format into `ParsedCommand`s for the same
`CommissioningSession`. The domain doesn't know or care which one was used.

### Field Identification: Blink-Out

A **short press** of BOOT during normal operation (shorter than the
setup-mode hold, so it doesn't trigger setup mode) makes the status LED
blink the
node's id N times, then pause and repeat for a few seconds. Lets someone
standing under the layout confirm "this is node 4" without a phone, once a
node has actually been assigned an id.

Reuses the same `SetupModeTrigger` GPIO read, distinguished by hold
duration — short press vs. the longer hold-then-release that (re-)enters
setup mode — so no new physical input is needed.

| Class | Layer | Responsibility |
|---|---|---|
| `IdentifyRequestTrigger` | Port | `bool requested()` — was BOOT short-pressed this tick? |
| `ButtonIdentifyRequestTrigger` | Adapter | Same physical pin as `ButtonSetupModeTrigger`, different timing window |
| `BlinkOutIdentifier` | Domain | Given a `NodeId` and a `Clock`, produces the on/off `Level` sequence for the LED over time. Pure — testable with `ManualClock`, no LED hardware needed. |

### MQTT Activity Indicator

A **three-quick-flash** pattern on the status LED signals "this node just
received and acted on a turnout command from JMRI" — the lowest-priority use
of the shared LED, shown only when neither the collision-error pattern nor
the identify-blink is active (a command received while either of those is
showing is simply not flashed; there's no queuing). Lets a customer confirm
at the board, without a laptop, that MQTT commands are actually reaching a
given node.

| Class | Layer | Responsibility |
|---|---|---|
| `FlashBurst` | Domain | Given on/off durations and a flash count, produces a one-shot on/off `Level` sequence that settles dark after the burst — unlike `BlinkOutIdentifier`, it does not pause and repeat. Pure — no `Clock`, no hardware. |

### Motor Driver Enable

All four TB6612 modules share one `STBY` net, on GPIO 2, with a 10 kΩ
pull-down: while it is low every half-bridge is disabled and no Tortoise can
move regardless of what the turnout outputs are doing. The status LED lives
on GPIO 23 and must never be put on GPIO 2 — a blink pattern there disables
the bridges. The ESP32 dev board's onboard blue LED shares the `STBY` net, so
it reads as a "bridges enabled" lamp.

| Class | Layer | Responsibility |
|---|---|---|
| `MotorDriverEnable` | Domain | `enable()` / `disable()` over a `DigitalOutput` — owns the intent "the TB6612 bridges are live". Writes nothing on construction, so the composition root states the opening level explicitly. Pure — no `Clock`, no hardware. |

`src/main.cpp` disables the bridges before constructing turnout outputs.
`TurnoutRegistry` restores or stages directions and writes each wired output
before enabling shared `STBY`. Wireless setup, incomplete commissioning, and
incomplete direction recovery keep the bridges disabled. Incomplete MQTT
recovery input belongs to one connection generation, exposed by the
`mcs-net` v0.4.0 pin.

`StatusLedArbiter` preserves collision and identify priority. It displays
whole identify groups and flashes only after an applied direction change.
The serial command trace records receipt, gate decisions, GPIO writes and
persistence failures.

### Duplicate Node ID Detection

A dropdown makes a duplicate id easier to create by accident than the old
rotary switch did (no physical board-by-board differentiation forcing the
installer to notice). Caught via MQTT rather than in the dropdown itself,
since only the broker sees all nodes at once:

- **Superseded 2026-10-28** (see the Loco2MQTT section at the top). The board now
  announces `online` and its MAC suffix on `mcs/turnout/<id>/status` and
  `/mac`, never retained, on connect and every 30 seconds, and listens on its
  own `/mac` topic.
- If a message carries a *different* MAC, the node latches a collision: it stops
  applying turnout commands and blinks the error pattern (distinct from the
  identify blink). Because the check is continuous, a clash can show up
  up to ~30 s after boot.
- Live "which boards are online" view:
  `mosquitto_sub -t 'mcs/turnout/+/status'`.

| Class | Layer | Responsibility |
|---|---|---|
| `NodePresenceAnnouncer` | `mcs-net` | Publishes `online` and the MAC suffix, not retained, on connect and every 30 s |
| `NodeIdentityGuard` | `mcs-net` | Latches a collision when a MAC other than its own is observed |
| `NodeIdentityGate` | Adapter | `CommandGate` that closes once the guard has latched |
| `GatedCommandSink` | Domain | Forwards commands to the registry only while the gate is open |

*Earlier design (retired):* `NodePresenceReporter`, `MqttNodePresenceReporter` and `NodeIdCollisionGuard` published a retained `node/<id>/status` and checked for a clash once at boot.

### Updated Per-Customer Workflow

1. With the controller running, hold BOOT for about three seconds and release.
   The controller saves the setup request and then starts its own AP after restart.
2. Customer connects phone to that AP, captive portal opens automatically.
3. Fill in WiFi, broker, node id (1–16 dropdown), turnout settings → submit.
4. The node validates, saves, reboots, and announces presence over MQTT.
   A detected duplicate ID blocks new commands and turnout position reports.
5. To confirm identity later: short-press BOOT, count the LED blinks.

No serial terminal, no typing commands, no programming knowledge required.

---

## Historical scaffold notes

This section records the initial design and build. The current firmware uses
the direction-only behavior described above.

The HAL-foundation scaffolding work (`docs/superpowers/plans/2026-08-13-hal-foundation-scaffold.md`)
landed three ports before this design doc existed in the repo, and the
value-objects-and-`Debouncer` plan (`docs/superpowers/plans/2026-08-15-turnout-value-objects-and-debouncer.md`)
has since implemented Build Order steps 1–3. Current state as of this sync:

- **`Clock`** (`lib/McsCore/src/ports/Clock.h`): **migrated**, matches this
  design — `virtual Instant now() const = 0`.
- **`Instant` / `Duration` / `Level`** (`lib/McsCore/src/domain/`):
  **implemented**, matching this design's Value Objects table. Only the two
  value objects `Debouncer` actually needed were built — `TurnoutPosition`
  and `TurnoutState` are intentionally not yet implemented (needs-driven,
  not speculative).
- **`Debouncer`** (`lib/McsCore/src/domain/Debouncer.h`): **implemented**,
  matches this design's signature (`sample(Level, Instant)`, `stable() const`).
- **`Deadline`** (`lib/McsCore/src/domain/Deadline.h`): **implemented**,
  matches this design's signature (`arm(Instant, Duration)`, `disarm()`,
  `expired(Instant) const`). Build Order step 4 done.
- **`TurnoutPosition`** (`lib/McsCore/src/domain/TurnoutPosition.h`):
  **implemented** — `closed()`/`thrown()` factory methods rather than the
  Value Objects table's bare `Closed | Thrown` enum notation, since it needs
  a member method (`opposite()`); matches `Duration`/`Instant`'s
  explicit-construction-plus-methods style.
- **`Orientation`** (`lib/McsCore/src/domain/Orientation.h`): **implemented**,
  matches this design's signature (`toLevel(TurnoutPosition) const`,
  `toPosition(Level) const`, round-trip verified). Build Order step 5 done.
- **`DigitalInput`** (`lib/McsCore/src/ports/DigitalInput.h`): **implemented**,
  matches this design (`Level read()`). Test double is named
  `FakeDigitalInput` (`test/support/FakeDigitalInput.h`), not this doc's
  `ScriptedInput` — same naming divergence already accepted for `Clock`
  (`ManualClock` → `FakeClock`) and `DigitalOutput` (`RecordingOutput` →
  `FakeDigitalOutput`).
- **`FeedbackSensor`** (`lib/McsCore/src/domain/FeedbackSensor.h`):
  **implemented**, matches this design's signature (`sample(Instant)`,
  `optional<TurnoutPosition> observed() const`). Build Order step 6 done —
  first class composing a port with domain logic.
- **`TurnoutState`** (`lib/McsCore/src/domain/TurnoutState.h`): **implemented**
  as a bare `enum class` (like `Level`) — no methods described for it beyond
  holding one of its four values.
- **`TurnoutMotion`** (`lib/McsCore/src/domain/TurnoutMotion.h`):
  **implemented**, matches this design's transition table and signature
  (`commandTo(TurnoutPosition, Instant)`,
  `update(optional<TurnoutPosition>, Instant)`, `state() const`). Build
  Order step 7 done — all 15 transition-table tests independently
  hand-traced against the committed implementation during review.
- **`DigitalOutput`** (`lib/McsCore/src/ports/DigitalOutput.h`): **not yet
  migrated** — still `virtual void set(bool state) = 0`. This design wants
  `void write(Level)`. `Level` now exists (unlike at the last sync), so
  nothing blocks this migration except that no class currently in the repo
  consumes `DigitalOutput` — it'll naturally get migrated alongside whichever
  Build Order step first needs it (`FeedbackSensor` reads via `DigitalInput`
  first; `Turnout`/an ESP32 adapter is the more likely trigger for
  `DigitalOutput`).
- **`PwmOutput`** (`lib/McsCore/src/ports/PwmOutput.h`): **still not part of
  this design.** Tortoise motors are direction-driven, not speed-driven.
  This port (and `FakePwmOutput`) has no consumer anywhere in the class list
  above and remains a candidate for removal rather than something to keep
  building on.
