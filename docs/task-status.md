# Task Status

Reference snapshot of implementation tasks against `docs/software-class-list.md`,
generated 2026-08-15. Regenerate/update this file when tasks are completed or
the backlog changes — it's a point-in-time reference, not a live tracker.

## Completed

| Task | Status | Notes |
|---|---|---|
| `Duration` value object | ✅ Done | Commit `ce8957e`. Native-tested, reviewed clean. |
| `Instant` value object | ✅ Done | Commit `0d58e79`. Builds on `Duration`'s real interface. |
| `Level` value object | ✅ Done | Commit `cfbe96a`. Bare `enum class { Low, High }`. |
| Migrate `Clock`/`FakeClock` onto `Instant` | ✅ Done | Commit `7c00aa3`. Replaces raw `unsigned long nowMillis()`. |
| `Debouncer` domain class | ✅ Done | Commit `65e5e4e`. First real domain logic; TDD RED/GREEN verified. |
| Docs: reflect value-object/Debouncer additions | ✅ Done | Commit `9720e30`, merged via `33aa899`. |
| Sync class-list doc with design doc (first pass) | ✅ Done | Commit `49ab3c9` (pre-session) / `c955eed` housekeeping. |
| Sync class-list doc: add commissioning + wireless setup design | ✅ Done | Commit `a55e7db`. |
| `.gitignore`: ignore local git worktree scratch space | ✅ Done | Commit `c955eed`. |
| Add Deadline implementation plan | ✅ Done | Commit `111d4ef`. |
| `Deadline` domain class (Build Order 4) | ✅ Done | Commit `14379a8`. One-shot timer, TDD RED/GREEN verified genuinely. |
| Add TurnoutPosition/Orientation implementation plan | ✅ Done | Commit `2e939e1`. |
| `TurnoutPosition` value object | ✅ Done | Commit `b21b450`. Two-valued (`closed()`/`thrown()`), `opposite()`. Reviewed with zero findings. |
| `Orientation` value object (Build Order 5) | ✅ Done | Commit `e9e9c21`. `Level` ↔ `TurnoutPosition` translation; round-trip property verified by hand and by test. |
| Add DigitalInput/FeedbackSensor implementation plan | ✅ Done | Commit `9b787bc`. |
| `DigitalInput` port + `FakeDigitalInput` | ✅ Done | Commit `5ef2e73`. First new port since the original HAL scaffold; queued-sequence fake. |
| `FeedbackSensor` domain class (Build Order 6) | ✅ Done | Commit `d1aec44`. First class composing a port with domain logic; glitch-rejection test independently hand-traced by review. |
| Add TurnoutState/TurnoutMotion implementation plan | ✅ Done | Commit `642ef7a`. |
| `TurnoutState` value object | ✅ Done | Commit `26521f7`. Bare `enum class { Closed, Thrown, Moving, Unknown }`. |
| `TurnoutMotion` state machine (Build Order 7) | ✅ Done | Commit `64cb81b`. All 15 transition-table tests independently hand-traced against the committed code by an Opus review — zero findings. |
| Add TurnoutId/PositionReporter/DigitalOutput-migration/Turnout plan | ✅ Done | Commit `f526e03`. |
| `TurnoutId` value object | ✅ Done | Commit `ae051b3`. Small wrapper, same style as `Duration`/`Instant`. |
| Migrate `DigitalOutput`/`FakeDigitalOutput` onto `Level` | ✅ Done | Commit `212ab68`. Replaces `set(bool)`/`isSet()` with `write(Level)`/`level()`; closes the last "Known scaffolding debt" item besides unused `PwmOutput`. |
| `PositionReporter` port + `FakePositionReporter` | ✅ Done | Commit `9faa870`. Driven-side port; hand-written fake records `(TurnoutId, TurnoutState)` reports in order. |
| `Turnout` composition class (Build Order 8) | ✅ Done | Commit `45deaa4`. Composes `DigitalOutput&`/`FeedbackSensor`/`TurnoutMotion`/`PositionReporter&` via DI (no `TurnoutConfig` yet — needs-driven, see plan). Reports only on state change; first `tick()` always reports the starting state. |
| Add TurnoutCommandSink/TurnoutRegistry implementation plan | ✅ Done | Commit `72f12be`. |
| `TurnoutCommandSink` port + `TurnoutRegistry` domain class (Build Order 9) | ✅ Done | Commit `656dfc8`. First driving-side port (adapters call in); `TurnoutRegistry` owns a fixed `std::array<Turnout, 8>`, buffers commands in `command()`, drains + fans out in `tick()`. Ownership arithmetic (`id/100==nodeId`, index=`id%100-1`) hand-traced against real `Turnout`/`TurnoutMotion`/`FeedbackSensor` by review, zero Critical/Important findings. No `NodeId` value object yet — needs-driven, plain `int nodeId`. |
| Add TopicScheme/PayloadCodec implementation plan | ✅ Done | Commit `52f3921`. |
| `TopicScheme` + `PayloadCodec` domain classes (Build Order 10) | ✅ Done | Merge commit `d25f8a8` (branch `feature/topic-scheme-payload-codec`, commits `06b0332`/`0468ca8`). Pure, stateless, static-method classes — topic format `track/turnout/<id>` picked as a provisional resolution of open item 10.4 ("same, or split?"). Review: ready to merge, one non-blocking Important finding (plan-inherited) — `TopicScheme::parse` doesn't guard `std::stoi` overflow on a long numeric suffix; inert today (no consumer yet), revisit when `MqttCommandSource` (Build Order 11) is built. |
| Add NodeConfig/ConfigStore implementation plan | ✅ Done | Commit `a0b127d`. |
| `NodeId`/`WifiCredentials`/`BrokerAddress`/`TurnoutConfig`/`NodeConfig`/`ConfigStore` (Node Configuration & Commissioning groundwork) | ✅ Done | Merge commit `d5b2f1a` (branch `feature/node-config`, commits `9d2da6d`..`f42e7b2`, 6 tasks). `NodeConfig` composes the first four; `with...()` updates return modified copies (verified non-mutating); `factoryDefault()` deliberately fails `validate()` (`NodeId(0)`, sentinel `-1` pins) to force commissioning; `validate()` checks node-id range + cross-turnout pin conflicts only, needs-driven. `ConfigStore`/`FakeConfigStore` persist `NodeConfig` (not a single `TurnoutConfig`). Opus review independently re-derived the `Orientation`-equality-via-`toLevel` completeness claim, the pin-conflict counting algorithm, and `factoryDefault()`'s self-consistency — zero Critical/Important findings. |
| `ArduinoClock`/`EspDigitalOutput`/`EspDigitalInput`/`NvsConfigStore`/`WiFiLink`/`MqttLink`/`MqttCommandSource`/`MqttPositionReporter` (Build Order 11 — ESP32 adapters) | ✅ Done | Merge commit `c021286` (branch `feature/esp32-adapters`, 12 commits). Verified per-adapter via a build-check cycle (`pio run -e esp32dev` with temporary `src/main.cpp` wiring, reverted after) since there's no native equivalent for hardware-bound code; caught two real bugs this way (`MqttLink::connected()` needed to drop `const` — `PubSubClient::connected()` isn't const-qualified; `esp32dev` was silently building as `gnu++11` with no `-std=` override, fixed by adding `-std=gnu++17`). Also closed two scaffolding-debt items as prep: removed the unused `PwmOutput` port/fake, and guarded `TopicScheme::parse`'s `std::stoi` against `std::out_of_range` on an oversized numeric suffix. `src/main.cpp` is still the no-op composition-root stub — real wiring is backlog #16. |
| `ControllerNode` (Build Order 12) | ✅ Done | Commit `e24a465`. Wires the object graph at startup; `begin()`/`tick()` only, no blocking delays. The static-object exception documented in the architecture. |
| Bench serial commissioning (Node Configuration & Commissioning) | ✅ Done | Commits `71b967e` (`ParsedCommand`), `da837bd` (`CommandLineParser`), `b53c1ab` (`UartPort`/`FakeUartPort`), `4e76a38` (`CommissioningSession`), `ed88144` (`SerialCommissioningAdapter`), `136a81d` (`EspUartPort`). Implements full command set: `id`/`wifi`/`broker`/`turnout`/`show`/`save`/`reboot`. Wired into `src/main.cpp` by commit `5df0be8` — see the row below. |
| Wire bench serial commissioning into `src/main.cpp` | ✅ Done | Commit `5df0be8`. `SerialCommissioningAdapter`/`EspUartPort`/`CommissioningSession`/`NvsConfigStore` are constructed in `setup()` and `commissioningAdapter->poll()` is called every `loop()` iteration, in parallel with `ControllerNode::tick()` — not an alternate boot mode, since bench serial is a distinct UART channel from the turnout GPIO/MQTT graph `ControllerNode` owns. Build-check verified only (`pio run -e esp32dev`) — `main.cpp` has no native equivalent. |
| Wireless commissioning (Wireless Commissioning & Field Identification) | ✅ Done | Commits `4558481` (`MacAddress`), `180d21f` (`SetupApName`), `febe396` (`SetupModeTrigger`/`DeviceIdentity` ports), `8ec7951` (`ButtonSetupModeTrigger`), `f5706fe` (`WebFormCommissioningAdapter`), `3d4b063` (`EspDeviceIdentity`/`CaptivePortalServer`), `114ed7e` (`rebootRequested()` accessor parity fix). Reuses `CommandLineParser`'s `ParsedCommand` + `CommissioningSession` for web form parsing. `ButtonSetupModeTrigger`/`WebFormCommissioningAdapter`/`EspDeviceIdentity`/`CaptivePortalServer` not yet wired into `ControllerNode`/`main.cpp` (no boot-mode-selection logic exists yet to decide when setup mode should run instead of normal operation). |
| Field identification + duplicate node ID detection (Wireless Commissioning & Field Identification) | ✅ Done | Commits `d77dba5` (`BlinkOutIdentifier`), `3f3e5ff` (`IdentifyRequestTrigger` port), `134e418` (`ButtonIdentifyRequestTrigger`, native-tested, deliberate no-`ARDUINO`-guard deviation), `cc94660` (`NodePresenceReporter` port), `f159271` (`NodeIdCollisionGuard`), `6e62547` (`MqttNodePresenceReporter`, `#ifdef ARDUINO`-guarded, build-check-verified only, no native test). `BlinkOutIdentifier` maps `NodeId`+`Clock` to a blink `Level` sequence, testable with `ManualClock`; `NodeIdCollisionGuard` distinguishes collision-vs-self from collision-vs-unrelated node, pure. None of these are wired into `ControllerNode`/`main.cpp` yet (mirrors #15→#16 and #17→#18 splits — no boot-time id-collision-checking or runtime identify-blink-handling logic exists yet). |
| Config-validity boot gate (Backlog #22) | ✅ Done | Commits `df47bd4` (`BootMode`/`BootModeSelector` domain classes), `7cd9def` (wired into `src/main.cpp`). `ControllerNode` construction is now gated on config validity: if `NodeConfig::validate()` fails, board enters `BootMode::NeedsCommissioning` and runs only the serial commissioning channel, postponing adapter/MQTT construction until config is saved and valid. `BootModeSelector::select` is a pure function of `NodeConfig::validate()`'s result — no hardware/pin state involved. Tested with `test_boot_mode_selector` (native). |
| Wireless setup mode boot logic | ✅ Done | Commits `739b1df` (extend `BootMode`/`BootModeSelector` with `WirelessSetup` mode), `6fbcb44` (wire `ButtonSetupModeTrigger`/`WebFormCommissioningAdapter`/`EspDeviceIdentity`/`CaptivePortalServer` into `src/main.cpp`). `BootModeSelector::select` now takes a `wirelessSetupRequested` flag; if true, board enters `BootMode::WirelessSetup` and runs wireless commissioning via captive-portal web form; if false, falls back to normal-vs-needs-commissioning logic based on config validity. Holding BOOT through power-on signals wireless setup request. **Superseded by the "Wireless setup runtime trigger fix" row below** — that gesture turned out to be physically impossible on this hardware. |
| Wireless setup runtime trigger fix | ✅ Done | Commits `c949d73` (`SetupModeRequestStore`/`FakeSetupModeRequestStore`), `9f6fca3` (`NvsSetupModeRequestStore`), `4ff235a` (redefine `ButtonSetupModeTrigger` for runtime hold-and-release), `f64fa55` (wire into `src/main.cpp`). Fixes a hardware bug found by on-device testing: holding BOOT through power-on collides with the ESP32's own GPIO0 boot-strapping pin and puts the ROM into permanent UART download mode instead of ever running the app. Wireless setup is now entered by holding BOOT for 3s *during* normal runtime and releasing it, detected the same way `ButtonIdentifyRequestTrigger`'s short-press already was; the request is persisted via `NvsSetupModeRequestStore` across the `ESP.restart()` this triggers. Also removes the previous design's fixed ~2s delay on every boot, since boot-time button polling is gone. |
| Captive-portal factory-default turnout-fields fix (Backlog #24) | ✅ Done | Commit `2b51189`. `NodeConfig::validate()` now treats sentinel pin `-1` as "not yet wired" rather than a conflict, so a factory-default board (all 8 turnout slots at `-1`/`-1`) passes validation after only `id`/`wifi`/`broker` are set via the captive portal. Turnout pin wiring is still done afterward via bench serial's `turnout` command — no `CaptivePortalServer`/`WebFormCommissioningAdapter` changes needed. Resolved via product decision: loosen `validate()`'s sentinel handling rather than expand the portal form or fabricate non-conflicting `factoryDefault()` pins. |
| Field identification + collision guard wiring (Backlog #25) | ✅ Done | Commits `cc7ca03` (`MqttTopicRouter`), `319297e` (`MqttLink::subscribe`), `9d754f4` (migrate `MqttCommandSource`), `a7cbf8e` (`SteadyBlinker`), `d0453a4` (`ControllerNode` presence/collision wiring), `7e4136c` (`Deadline::armed()`), `45a0889` (`src/main.cpp` wiring). Status LED was GPIO 2 at the time of these commits; it moved to GPIO 23 in `34f292c` when GPIO 2 was given to the TB6612 `STBY` net it is actually wired to — see the errata in `internal_documents/pcb-design-decisions-node-controller-rev-a.md` §7. `MqttLink` now owns `PubSubClient`'s one callback slot via a new `MqttTopicRouter`, dispatching by exact topic match, so the presence-topic subscription and the 8 turnout-command subscriptions can coexist. A short BOOT press in `BootMode::Normal` blinks the node's id via `BlinkOutIdentifier` for 5 seconds; `ControllerNode::begin()` gives a pre-existing retained presence message a bounded 500ms window to arrive before announcing itself, and if `NodeIdCollisionGuard` reports a collision, skips both the announce and turnout-command subscription, exposing `blocked()` so `main.cpp` drives `SteadyBlinker`'s distinct steady-fast pattern on the same LED instead. |
| Identify short-press status republish | ✅ Done | Commits `c751d3c` (`Turnout::reportCurrent`), `0409b7e` (`TurnoutRegistry::reportAll`), `986418a` (`ControllerNode::republishAllStatus` + `src/main.cpp` wiring). The same short BOOT press that already blinks the node's id now also force-republishes every turnout's current MQTT status, bypassing the normal on-change-only report guard — lets JMRI (or a human on `mosquitto_sub`) get a full resync on demand. `Turnout::reportCurrent()`/`TurnoutRegistry::reportAll()` are native-tested; the `ControllerNode`/`main.cpp` call site is Arduino-only, build-check-verified only (`pio run -e esp32dev`), same convention as the original identify-blink wiring. |
| MQTT turnout-command activity LED | ✅ Done | Commits `9577bea` (`FlashBurst`), `07e3d7f` (`MqttCommandSource::consumeReceived()`/`ControllerNode::turnoutCommandReceived()`), `fe426b7` (wired into `src/main.cpp`), `b3a9b65` (`docs/first-time-setup.md`). Flashes the status LED three times (80ms on/off) when a node successfully decodes and dispatches a turnout command from JMRI over MQTT — lets a customer confirm at the board, without a laptop, that commands are reaching it. Lowest-priority use of the shared LED: shown only when neither collision-blink nor identify-blink is active, no queuing. `FlashBurst` is a one-shot N-flash pattern generator, same shape as `BlinkOutIdentifier`/`SteadyBlinker` but non-repeating. `MqttCommandSource`/`ControllerNode` changes and `src/main.cpp` wiring are build-check-verified only (`#ifdef ARDUINO`-gated / composition root, no native equivalent). Design: `docs/superpowers/specs/2026-08-18-mqtt-activity-led-design.md`. |
| Fix MQTT subscriptions lost after reconnect | ✅ Done | Commit `064337d`. Root cause of the field-reported "publishes fine, never receives commands" bug: `MqttLink::subscribe()` only sent a SUBSCRIBE packet if the client happened to already be connected, and `WiFi.begin()` is non-blocking, so the very first `connect()` attempt in `ControllerNode::begin()` almost always lost that race — the subscribe silently failed and was never retried on later reconnects. `MqttTopicRouter` gained `topics()`; `MqttLink::connect()` now replays every known topic through `client_.subscribe()` on every successful connect. Native-tested (`test_mqtt_topic_router`). |
| Prevent MQTT status echo from re-triggering turnout motion | ✅ Done | Commit `2014b21`. Fixing the above exposed a second, previously-latent bug: status and command share one topic (`track/turnout/<id>`) by design — confirmed live against JMRI, not something to change. With subscriptions actually working, every retained status the board published got delivered straight back to its own command handler, decoded as a valid command, and unconditionally restarted `TurnoutMotion`'s state machine, which republished, which re-echoed, forever (observed live: two turnouts oscillating `CLOSED`/`INCONSISTENT` nonstop with no JMRI action). `TurnoutMotion::commandTo()` now no-ops when already `AtRest` at the requested position. Native-tested (`test_turnout_motion`). |
| Turnout wiring fields on the setup page | ✅ Done | Commits `20d1960` (`Orientation::isInverted`), `14eaf5a` (`WebFormCommissioningAdapter::currentValues` populates turnout fields), `2159541` (`SetupFormRenderer` renders per-channel pin/feedback/orientation/settle/timeout fields, collapsed behind `<details>`, plus an in-page warning added after whole-branch review). Lets a builder configure turnout GPIO wiring through the same wireless setup page used for network settings, instead of only via one-bench-serial-command-at-a-time. Pin/feedback dropdowns are constrained to documented-safe GPIOs (excludes strapping/UART/reserved pins) rather than free text, and default to per-channel documented values / `normal` orientation / `500`ms settle / `4000`ms timeout when unconfigured — closing off the exact class of silent-misconfiguration bug (`pin=-1`, `timeout=200`) found in the MQTT debugging session above. **Behavior decision made during whole-branch review:** because a collapsed `<details>` section still submits its contents, every Save now commissions all 8 channels to their saved-or-default values, not just ones the builder touches — accepted as intended rather than reverted; a static in-page warning makes this explicit. Executed via `superpowers:subagent-driven-development` across 2 parallel git worktrees (independent tasks merged separately); all task and whole-branch reviews clean. Native-tested (`test_orientation`, `test_web_form_commissioning_adapter`, `test_setup_form_renderer`). Design: `docs/superpowers/specs/2026-08-26-turnout-wiring-setup-page-design.md`. Plan: `docs/superpowers/plans/2026-08-26-turnout-wiring-setup-page.md`. |
| Loco2MQTT integration (2026-10-28, slices 1–6) | ✅ Done | Adopted the shared `mcs-core`/`mcs-net` libraries (retired local `Clock`, `WiFiLink`, `MqttLink`, `MqttTopicRouter`, `FakeClock`); added per-turnout LocoNet addresses to the config (`address` command, `show`, NVS, setup page); replaced `MqttCommandSource` with `Loco2MqttCommandSource`; replaced `MqttPositionReporter` with `Loco2MqttPositionReporter` (`mcs/turnout/<address>/position`, not retained) plus `PeriodicPositionRepublisher`; replaced retained boot-time presence with the shared MAC-based announcer/guard and a `GatedCommandSink`; retired `TopicScheme`, `NodeIdCollisionGuard`, `NodePresenceReporter`, `MqttNodePresenceReporter`. Details: "Loco2MQTT integration" in `docs/software-class-list.md`. |
| TB6612 `STBY` assertion + status-LED pin fix | ✅ Done | Commits `0b61e77` (`MotorDriverEnable` domain class, native-tested), `34f292c` (`src/main.cpp` wiring: `kStandbyPin = 2`, `kStatusLedPin = 23`). Root cause of the field-reported "commands arrive, LED flashes, Tortoise never moves" bug: the status LED was hardcoded to GPIO 2, which the fabricated MTC main board V1.0 routes to `STBY` on all four TB6612 modules (10 kΩ pull-down). Nothing asserted `STBY`, so the bridges were enabled only for the duration of an LED flash — measured ~0 V idle, ~1.6 V average during a three-flash burst. The LED moved to GPIO 23 (the pin the schematic always specified) and GPIO 2 is now owned by `MotorDriverEnable`: `disable()` before `ControllerNode` builds the turnout outputs, `enable()` only in `BootMode::Normal` after `node->begin()`, left low in both setup modes. The ESP32 onboard blue LED shares the `STBY` net and now reads as a "bridges enabled" lamp — it must never carry a blink pattern. `main.cpp` wiring is build-check-verified only (composition root, no native equivalent). Errata: `internal_documents/pcb-design-decisions-node-controller-rev-a.md` §7 and project notes Rev 4. |

Build Order steps 1–11 (`docs/software-class-list.md`) are complete, plus the
Node Configuration & Commissioning groundwork (`NodeConfig`/`ConfigStore`)
and composition root wiring (`ControllerNode`/`main.cpp`), bench serial
commissioning domain and adapter classes, wireless commissioning domain and
adapter classes, field identification + duplicate node ID detection
domain classes/ports/adapters, and the MQTT turnout-command activity LED
(`FlashBurst`).
44 native test binaries pass as of this snapshot (adds `test_boot_mode_selector`
from config-validity boot gate; `test_parsed_command`,
`test_command_line_parser`, `test_fake_uart_port`, `test_commissioning_session`,
`test_serial_commissioning_adapter` from bench serial; `test_mac_address`,
`test_setup_ap_name`, `test_setup_mode_trigger_fakes`, `test_button_setup_mode_trigger`,
`test_web_form_commissioning_adapter` from wireless commissioning; and
`test_blink_out_identifier`, `test_identify_request_trigger_fake`,
`test_button_identify_request_trigger`, `test_node_presence_reporter_fake`,
`test_node_id_collision_guard` from field identification; and
`test_mqtt_topic_router`, `test_steady_blinker` from field identification
wiring (Backlog #25); and `test_flash_burst` from the MQTT turnout-command
activity LED feature — `test_esp32_build_check`, `EspUartPort`,
`EspDeviceIdentity`, `CaptivePortalServer`, and `MqttNodePresenceReporter`
are build-check-only, not native binaries).

## Backlog (not started)

Chained in dependency order — a task is only actionable once everything it's
blocked by is done.

| # | Task | Status | Blocked by |
|---|---|---|---|
| — | *(none currently — see "Known scaffolding debt" for deferred wiring/product-decision work)* | | |

## Known scaffolding debt

- `ControllerNode`'s debounce/retry durations (`kFeedbackDebounceMs = 20`,
  `kLinkRetryMs = 5000`) are private literals, not `NodeConfig` fields —
  revisit only if a real need for per-node tuning shows up.
- A board in `BootMode::NeedsCommissioning` (invalid config, no
  wireless-setup hold detected) currently gives no visual signal — it
  silently runs only the serial
  commissioning channel with no turnout/MQTT activity. A distinct LED blink
  pattern is not yet implemented — the status LED (GPIO 23, wired for field
  identification/collision-error blinking) could reuse the same physical LED
  with a third pattern, but no task currently owns this. This was an
  explicit, approved scope boundary for plan #22, not an oversight.
- **Uncommissioned turnout channels fail silently with no diagnostic.**
  `NodeConfig::factoryDefault()`'s sentinel `pin=-1`/`fb=-1` passes
  `validate()` (see the captive-portal fix above) but `EspDigitalOutput`/`EspDigitalInput`
  constructed with pin `-1` just silently do nothing on a real GPIO — MQTT,
  LED, and status reporting all work normally, so the board looks fully
  functional while never actually driving any turnout. Found live on a
  second node (2026-08-25/26) that was never commissioned past `id`/`wifi`/`broker`;
  diagnosed via the bench-serial `show` command, not obvious from symptoms
  alone. No task currently owns adding a boot-time or `show`-time warning
  for channels still at the sentinel default.
- **Default `movementTimeout` (200 ms) is far too short for a real Tortoise
  throw (~3 s observed).** Every commissioned channel needs its `timeout`
  explicitly set well above actual throw time (4000 ms worked in the field)
  or it will fault to `Unknown` on every real move even when everything else
  is wired correctly. Worth reconsidering `TurnoutConfig`'s default value,
  or at minimum calling this out explicitly in the commissioning docs.
