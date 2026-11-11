# PCB Design Decisions — Node Controller Rev A

Companion to the project notes (rev 2) and the breadboard prototype doc. Covers build-sequence step 5: KiCad layout and fabrication.

Created 21 August 2026, on completion of the breadboard prototype through §7.
**Updated 21 August 2026** — open item 3a closed (measurements below); LM2596 moved off-board; power input split into two separate terminals.

---

## 0. Status

**Not yet started in KiCad.** One thing still gates the schematic:

1. **Breadboard §8/§9 feedback verification.** Until `fb1` and `fb2` track `cmd` reliably in the serial monitor, two of the five claims in the prototype doc's §10 are unproven — including whether the input-only pins behave with external pull-ups, which is eight resistor footprints on this board.

**Open item 3a footprint measurements — closed.** See §6. Everything else on this page is decided.

---

## 1. Scope

One node: 8 turnout channels, WiFi/MQTT, position feedback. Socketed ESP32 and TB6612 modules. No enclosure.

**LM2596 buck converter is off-board.** Mounted as a separate unit immediately ahead of where the node board itself mounts, wired in via the 5 V input terminal. See §4. This removes the module from the socket-everything rule in project notes §3.8 — there is no LM2596 footprint, socket, or mounting-hole allowance on this PCB.

**Explicitly out of scope for Rev A:**

- **Frog polarity.** Not routed through this board at all. Wire it at the machine off contact set 1 if it's ever wanted. Keeping locomotive-level DCC current off a logic board is worth more than the convenience, and it saves 24 terminal poles.
- **Two-sensor feedback.** Needs a second GPIO and a terminal pole per channel. A first board shouldn't be padded with speculation — that's what Rev B is for.
- **Fascia indication.** Contact set 1 could drive a bicolour LED passively, with no controller involvement. Wire it at the machine if wanted.
- **On-board 5 V regulation.** See above — the LM2596 lives off-board now.
- **Reverse-polarity protection on the 5 V input.** See §4. Deferred to Rev B.

---

## 2. Connector edge

**Screw terminals, 5.08 mm pitch, horizontal wire entry.**

Confirmed against the actual parts on hand (§6): pitch, depth, and per-pole width all land cleanly on 5.08 mm and its multiples, and the interlock joint between adjacent blocks introduces no discontinuity — chaining blocks keeps pins on a continuous 5.08 mm grid straight across a multi-block run.

### Pole budget

| Block | Poles | Contents |
| :---- | :---- | :---- |
| 8 × 4-pole (one per channel) | 32 | Motor +, motor −, feedback, feedback common |
| 1 × 2-pole | 2 | 12 V bus in |
| 1 × 2-pole | 2 | 5 V bus in |
| **Total** | **36** | |

Was 34 (one combined 2-pole for power). Now two separate 2-pole blocks — see §4 for why.

At 5.08 mm, 36 poles is 182.9 mm of edge, splitting across two edges as ~91 mm each — still comfortably inside a 100 × 100 mm outline.

Four-pole blocks, one per channel, rather than ganged two-pole. Silkscreen reads `CH1  M1  M8  FB  COM` and a miswire is visible at a glance.

### Terminal pin mapping

| Pole | Tortoise pin | Note |
| :---- | :---- | :---- |
| M1 | 1 | Motor winding |
| M8 | 8 | Motor winding |
| FB | 6 | Contact set 2, one throw |
| COM | 5 | Contact set 2 common — to ground |

A per-channel ground pole rather than daisy-chaining commons under the layout. Costs 8 poles, saves a class of intermittent fault.

**Wire gauge:** 22–24 AWG for the machine harness (motor is ~15 mA, feedback is a dry contact). 18 AWG for the 12 V bus in.

---

## 3. Schematic structure — hierarchical

**Root sheet:** ESP32, 4 × TB6612, 2 × 74HC04, all decoupling, 12 V terminal block, 5 V terminal block, status LED, eight instances of the channel sheet. No LM2596 on this sheet — it's off-board.

**Channel sheet** (`channel.kicad_sch`, instantiated 8×): 4-pole screw terminal, 10 kΩ pull-up, and the nets between hierarchical pins.

| Hierarchical pin | Type |
| :---- | :---- |
| `CTRL_DIRECT` | input |
| `CTRL_INV` | input |
| `FB` | output |

`+3V3` and `GND` as global power symbols rather than hierarchical pins — less clutter across eight instances.

### Why the ICs stay on the root sheet

The obvious factoring — one sheet owning "everything for one turnout" — doesn't survive contact with the parts. A TB6612 is a *dual* bridge and a 74HC04 is a *hex* inverter, so neither maps to one channel. Put a TB6612 inside the channel sheet and eight instances demand eight modules; the design has four.

So the channel sheet owns only what is genuinely per-channel, and the shared plumbing lives above it. This mirrors the software, where `Turnout` is deliberately thin and the registry owns the fan-out.

### Channel allocation

| Ch | GPIO out | FB in | TB6612 | Bridge | 74HC04 | Inverter (in→out) |
| :---- | :---- | :---- | :---- | :---- | :---- | :---- |
| 1 | 13 | 36 | U1 | A | U5 | 1 → 2 |
| 2 | 14 | 39 | U1 | B | U5 | 3 → 4 |
| 3 | 27 | 34 | U2 | A | U5 | 5 → 6 |
| 4 | 26 | 35 | U2 | B | U5 | 9 → 8 |
| 5 | 25 | 16 | U3 | A | U5 | 11 → 10 |
| 6 | 33 | 17 | U3 | B | U5 | 13 → 12 |
| 7 | 32 | 18 | U4 | A | U6 | 1 → 2 |
| 8 | 4 | 19 | U4 | B | U6 | 3 → 4 |

U5 fills all six inverters; U6 uses two, four spare — matching the headroom-to-12-turnouts note in project notes §3.4.

Each `CHn_D` net fans out to two loads: the TB6612 input and the corresponding inverter input.

### Fixed ties

| Signal | Tie to |
| :---- | :---- |
| `PWMA`, `PWMB` (all 4 modules) | `+3V3` |
| `STBY` (all 4 modules) | `STBY` net → GPIO 2 |
| GPIO 2 | 10 kΩ pull-down to `GND` |
| U6 pins 5, 9, 11, 13 (unused inputs) | `GND` |
| U6 pins 6, 8, 10, 12 (unused outputs) | no connect |

**Ground the unused inverter inputs.** Floating CMOS inputs oscillate and draw supply current.

---

## 4. Power

**LM2596 is off-board.** The node no longer performs its own 12 V→5 V conversion. Two independent supplies arrive at the board's edge instead of one.

| Net | Source | Loads |
| :---- | :---- | :---- |
| `+12V` | J1 (2-pole, near TB6612 bank) | 4 × TB6612 `VM`, 4 × 470 µF |
| `+5V` | J2 (2-pole, near ESP32 socket) | ESP32 `VIN` |
| `+3V3` | ESP32 `3V3` | 2 × 74HC04 pin 14, 4 × TB6612 `VCC`, 8 × pull-ups, PWMA/PWMB |
| `GND` | shared, no dedicated terminal | everything |

### Why two terminals instead of one combined block

A single 3-pole block (12V / 5V / GND) was considered and rejected. Two separate 2-pole blocks, physically placed near what they feed — `+5V` by the ESP32 socket, `+12V` by the TB6612 bank — puts real distance between two different voltage sources rather than adjacent poles on one connector. A wiring mistake now requires running a wire across the whole board to the wrong end, not just missing a pole by one. Silkscreen reinforces it: bold, distinct `5V IN` and `12V IN` labels at opposite corners.

This also shortens both traces relative to a single central power entry, since each supply lands next to its own load.

### Protection — asymmetric, deliberately

| Net | Protection |
| :---- | :---- |
| `+12V` | 1 A fuse + reverse-polarity diode (Schottky or P-FET) |
| `+5V` | **None.** |

The 12 V input is exposed under the layout with no enclosure, and backwards 12 V into four `VM` pins is an expensive mistake to make once. The 5 V input is equally exposed and feeds the ESP32's `VIN` directly with nothing else on this board standing between a wiring error and the dev board.

A series diode was considered for the 5 V line and rejected for this revision: the ~0.3–0.5 V drop eats into the margin the ESP32's onboard AMS1117 needs (roughly 4.5–4.75 V in to hold a clean 3.3 V out), risking brownouts rather than preventing damage. The correct fix is a P-channel MOSFET, which avoids the drop — but that's a real design addition, not a drop-in part, and is **deferred to Rev B** (§10). For Rev A, physical separation and clear labeling are the mitigation.

### Decoupling

| Part | Qty | Placement |
| :---- | :---- | :---- |
| 100 nF | 2 | 74HC04 pins 14–7, as close as the footprint allows |
| 100 nF | 4 | TB6612 `VCC`–`GND`, one per module |
| 470 µF, ≥25 V | 4 | `+12V` to `GND`, one adjacent to each TB6612 |

The BOM was sized for a single-module prototype and lists one 470 µF. Four are needed.

---

## 5. Decided details

### Pull-ups — fit all eight

Channels 1–4 use GPIO 36/39/34/35, which are input-only with no internal pull-up. Channels 5–8 could use `INPUT_PULLUP`. That asymmetry breaks the "eight identical instances" story.

**Fit an external 10 kΩ on all eight.** An external pull-up on a pin that also has an internal one is harmless — the parallel combination is ~8 kΩ instead of 10 kΩ, and a Tortoise dry contact doesn't care. One sheet, eight identical instances, four extra resistors costing pennies, and no asymmetry to get wrong at assembly.

Firmware consequence: plain `INPUT` on all eight, never `INPUT_PULLUP`. `EspDigitalInput`'s pull-up flag is the same for every channel.

The alternative — a `HAS_PULLUP` DNP variant per instance — buys nothing and adds a BOM line that can be misread.

### STBY on GPIO 2

See project notes §4. Bridges stay disabled until firmware asserts them, so boot doesn't randomly throw turnouts. Solder jumper to 3.3 V as fallback if GPIO 2 misbehaves on this board.

**Caveat added 26 August 2026: not yet validated on real hardware, and firmware doesn't implement it.** Confirmed live that the current breadboard/breakout nodes have nothing wired to GPIO 2 at all — motor bridges are working without any GPIO-driven `STBY` control, so they must be enabled some other way on the actual builds (hardwired high, or an onboard pull-up on the TB6612 breakout modules). Grepping the firmware also turns up zero references to `STBY` or GPIO 23 (the documented status-LED pin) anywhere — the status LED is still hardcoded to GPIO 2 in `src/main.cpp`. Before committing this to fabricated copper, build and test the GPIO-2-as-`STBY`-with-pull-down wiring on the breadboard first, and implement the firmware-side assertion described in project notes §7 ("the composition root must drive GPIO 2 high in `begin()`... leave it low until the object graph is built") — neither has been done yet.

**Errata, 11 November 2026 — caveat above now closed, and it was the live bug.** Both halves of the 26 August caveat have been resolved, on the fabricated MTC main board V1.0:

- **The GPIO-2-as-`STBY` wiring is validated on real hardware.** Measured on Paige's board: 12 V at `VM`, 3.3 V at `VCC`, 5 V at ESP32 `VIN`; with the ESP32 and TB6612 modules removed, `STBY` to `GND` reads ~10 kΩ, i.e. `R_STBY` alone and no short. The solder-jumper fallback was not needed.
- **The firmware now implements the assertion** (`34f292c`). See project notes §7.

**What the caveat got right, and what it cost.** The caveat correctly observed that the status LED was still hardcoded to GPIO 2 in `src/main.cpp` while this board routes GPIO 2 to `STBY`. That combination was the root cause of a real field fault: the board accepted Loco2MQTT commands and flashed correctly, but no Tortoise ever moved, because `STBY` was only ever driven high for the duration of an LED flash (measured: ~0 V at idle, averaging ~1.6 V during a three-flash burst) and the bridges were disabled the rest of the time. Recording the mismatch without correcting the firmware left a known-wrong pin assignment live in `main.cpp` for roughly 2½ months.

**Consequence for the blue onboard LED.** The ESP32 dev board's onboard blue LED sits on GPIO 2 and therefore shares the `STBY` net. Once `STBY` is asserted in Normal mode it stays solid on — a free "bridges enabled" indicator. It must never be driven for a status pattern: blinking it disables all four bridges. All status patterns, in every boot mode, belong on GPIO 23.

### Status LED

5 mm red, board-mounted, GPIO 23 through 330 Ω to the anode, cathode to ground. Driven by the firmware as of `34f292c`; before that the firmware drove GPIO 2 instead (see the errata above). Verified on the fabricated board in diode mode — the anode faces `R_LED`, with continuity from the resistor side to GPIO 23. ~4 mA at 3.3 V — clearly visible without being glaring in a dark layout room. Standard `LED_D5.0mm` footprint, 2.54 mm lead spacing, no measurement needed.

Placement: board edge, opposite side from the terminal blocks, clear of the ESP32 body. A shadowed indicator is a useless one. Silkscreen `STATUS` and mark the cathode flat.

Red rather than blue or white deliberately — Vf ≈ 2.0 V leaves adequate headroom across the resistor at 3.3 V, where a 3.0 V Vf would make brightness swing with supply tolerance.

Optional: a two-pole footprint in parallel, left unpopulated, so a fascia indicator can be added later without a board revision. Costs nothing as DNP.

### ESP32 socket and USB-C overhang

Dev board confirmed USB-C (project notes §2), not micro-B as an earlier draft of this checklist assumed.

**Decided: let the connector overhang the board edge rather than cutting a slot.** Slide the ESP32 in its socket so the USB-C connector projects past the PCB edge into open air. No edge cutout needed, and the exact overhang dimension stops being a layout-blocking measurement — it only needs clearance, not a matched cutout.

Consequence for placement: inset the ESP32 socket footprint from that board edge by roughly the ESP32's own board-to-connector-edge distance (~5 mm, see §6) plus margin, so the *connector* overhangs but the *ESP32 board* stays fully seated on the socket. Check this against the nearest M3 standoff when placing parts on the 1:1 printed layout (§8) — confirm the overhanging connector and any cable plugged into it don't collide with the standoff.

### Mounting

4 × M3, one per corner, inset 5 mm from each edge.

**Unplated.** Plated-and-grounded holes would bond the ground plane to whatever the board is fastened to, and with track power and a booster in the same room that's an invitation to a ground loop. Unplated keeps the electrical system isolated.

~6 mm diameter keep-out clear of copper and components around each hole — screw heads and washers overhang, and the first washer fitted will otherwise short something.

M3 nylon standoffs (on hand). Nylon rather than metal, for the same isolation reason.

### No enclosure

Board mounts open on standoffs. Consequences:

- Label both power blocks clearly on silkscreen (`12V +` / `−` and `5V +` / `−`). Both are exposed, under the layout, near a track bus that may carry more current.
- Orient the board so terminal screws face outward — terminations will be made as much by feel as by sight.

---

## 6. Open item 3a — footprint measurements (closed)

All measured against parts on hand rather than datasheets. Every through-hole part checked landed cleanly on the 2.54 mm grid family — a useful pattern for anything ambiguous later.

| Part | Measured | Method |
| :---- | :---- | :---- |
| ESP32 dev board — row spacing | **25.4 mm** (0.1″ × 10) | Seated on perfboard, pin row 1 to row 11 |
| ESP32 dev board — body length | **≈45.72 mm** (35.56 mm pin span + 5.08 mm overhang each end) | Perfboard grid count, both ends |
| ESP32 dev board — body width | No side clearance — board edge sits at the pin row | Visual, top-down |
| ESP32 USB connector | **USB-C**, confirmed | Visual — corrects earlier micro-B assumption |
| ESP32 USB overhang past board edge | Not measured — moot, see §5 | Design choice: overhang past PCB edge rather than cutout |
| TB6612 × 4 — row spacing | **15.24 mm** (0.6″ × 6) | Perfboard grid count |
| TB6612 × 4 — pin order vs. silkscreen | **Confirmed correct, all four modules, checked individually** | Visual read-off against each module's own printed labels |
| Screw terminals — pitch | **5.08 mm** | Perfboard grid, pins land every other hole |
| Screw terminals — depth | **5.08 mm** (3 holes = 2 gaps) | Perfboard grid |
| Screw terminals — width per pole | **n × 5.08 mm** (2-pole = 10.16 mm, 3-pole = 15.24 mm) | Perfboard grid, confirms clean formula |
| Screw terminals — pin diameter | Fits standard perfboard hole (~1 mm) with no forcing | Fit test |
| Screw terminals — wire entry direction | **Horizontal** | Visual |
| Screw terminals — interlock pitch | **5.08 mm across the joint** — no discontinuity | Two blocks clipped together, perfboard grid |
| DIP-14 — row spacing | **7.62 mm** (0.3″ × 3) | Perfboard grid |
| DIP-14 — lead thickness / body width | Standard wide-body 0.3″ confirmed | Soldered to PCB without issue |
| 470 µF cap — body diameter | **10 mm** | Manufacturer spec |
| 470 µF cap — body height | **12.5 mm** | Manufacturer spec |
| 470 µF cap — lead spacing | **5.08 mm** (0.2″) | Perfboard grid — clean drop into holes 1 and 3, no lead spring |
| LM2596 module | **N/A — moved off-board**, see §1 | — |

---

## 7. Fab (open item 3b)

Nothing on this board is fine-pitch and the 12 V rail carries ~400 mA. Default 6/6 mil rules at any house are far more than adequate. **Choose on cost and lead time, not capability.**

Target outline: under 100 × 100 mm, where the low-cost price breaks sit. At 36 poles / 5.08 mm split across two edges (~91 mm each), still comfortably inside that target.

---

## 8. Build order

Test-first in spirit — catch errors at instance one, not eight.

1. ~~Complete 3a measurements; record above.~~ **Done — see §6.**
2. Build or verify footprints against measured parts.
3. Draw the channel sheet. ERC clean with a **single** instance.
4. Instantiate the remaining seven.
5. Draw the root sheet. Full ERC.
6. Layout: mounting holes and terminal edges placed first, then modules, then routing.
7. **Print the layout 1:1 and place real parts on the paper.** Catches footprint errors for the cost of a sheet of paper. Check ESP32/USB-C overhang clearance against the nearest standoff at this step.
8. Gerber review, then order.

---

## 9. ERC notes

- `PWR_FLAG` on `+12V`, `+5V` and `+3V3`. None of them originates from a symbol KiCad recognises as a source — both power nets now arrive from external terminal blocks rather than an on-board regulator, and the ESP32 is a module.
- Add the four mounting holes to the schematic now. Retrofitting them after layout means moving traces.

---

## 10. Deferred to Rev B

| Item | Why not now |
| :---- | :---- |
| Bare SSOP-24 TB6612FNG instead of modules | Cheaper and more compact, but 0.65 mm pitch soldering and support passives |
| Two-sensor feedback | Second GPIO and terminal pole per channel |
| Fascia indicator terminal | DNP footprint reserved on Rev A |
| Frog polarity routing | Deliberate — keeps track current off the board |
| MOSFET reverse-polarity protection on `+5V` | Real design addition, not a drop-in part; Rev A relies on physical separation and labeling instead |