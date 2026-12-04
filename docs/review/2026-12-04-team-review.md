# Team Code Review — 2026-12-04

Reviewed revision: `71e9411` (just after `e9ecd4d` removed turnout feedback sensing).

## How this review was run

Three agents took part:
- **Reviewer A** and **Reviewer B** each reviewed the whole codebase on their own: `src`, `lib`, `test`, the docs, `platformio.ini`, and the pinned `mcs-net` source. A reported 14 findings and B reported 13.
- **The Critic** merged overlapping findings into 14 items (M1–M14) and checked the cited code. It then challenged severity, cost, and whether each proposal was needed yet (YAGNI) or out of proportion to the problem.

The debate ran in three rounds:
1. The Critic's challenges.
2. Each reviewer replied to every item with CONCEDE, DEFEND, or COMPROMISE.
3. The Critic gave a closing verdict on everything still contested.

The owner answered questions between rounds. Every item below ends as **AGREED** by all three agents or as an explicit **COMPROMISE**. No item is left unresolved.

No agent ran builds or tests during the review; they only read the code. Before the review, the code passed all 46 native test suites, and the `esp32dev` firmware built successfully.

### Owner decisions that shaped the outcome

| Question | Answer |
|---|---|
| Is Loco2MQTT `/state` retained? | No. The broker ignores the retain flag (`docs/software-class-list.md:170`), and Loco2MQTT re-publishes state about every 30 s. |
| Is "boot drives all CLOSED" intended? | Unsure. The owner left the decision to the agents. |
| Does JMRI read `mcs/turnout/<addr>/position`? | Not yet. The topic is informational, so reporting issues were downgraded. |
| Activity LED meaning | It should flash only on real direction changes. |
| v1/legacy config support | Keep it for now. Remove it **after the next firmware release**. |
| Broker host | mDNS is the primary way boards find the broker. An empty saved host is allowed. |

---

## Agreed findings

The "Raised by" column uses the reviewers' original finding numbers.

| # | Finding | Raised by | Severity | Outcome |
|---|---|---|---|---|
| M1 | Every reset drives all 8 turnouts CLOSED | A1, B1 | medium | AGREED: persist positions |
| M2 | `validate()` lets configs that can never connect boot into Normal mode | A2, B4 | medium | COMPROMISE |
| M3 | mcs-net blocks `loop()`, so a short tap can be read as a 3 s hold | A3, B5 | low-medium | COMPROMISE |
| M4 | Setup mode has no timeout | A4, B10 | low | AGREED (no AP password) |
| M5 | A corrupt v2 record hides a valid v1 record; v1/v2 can disagree after a rollback | A5, B3, B6 | low-medium | COMPROMISE |
| M6 | LED priority logic lives in `main.cpp` | A6, A7, B8 | medium | AGREED (extract the arbiter only) |
| M7 | A blocked (duplicate-ID) node keeps republishing | B2, A12, A13 | low-medium | AGREED (narrow fix) |
| M8 | The `TurnoutId` encoding is repeated; `TurnoutConfig::id` is dead | A8, B7 | low | AGREED (helper now, format change later) |
| M9 | The activity LED flashes on every re-publish | A9, B9 | low | AGREED (detect changes in Turnout/Registry) |
| M10 | Serial buffer is unbounded; rejected lines are echoed, including the password | A10 | medium | AGREED (hardening only) |
| M11 | Unwired channels report positions | A12, B4 | — | DROPPED (documented choice) |
| M12 | Docs, including CLAUDE.md, still describe the feedback era | A11, B13 | medium (CLAUDE.md) | AGREED |
| M13 | `Instant` has wrap-unsafe `<`/`>`; comments are stale | A13, B12 | low | AGREED |
| M14 | Platform and library versions are not pinned | A14, B11 | low | AGREED (pins only) |

### M1: Reboot drives every turnout CLOSED

The agents agreed to persist positions.

**What happens today**
- `Turnout` defaults to closed (`Turnout.h:53`), and `begin()` writes that level (`Turnout.h:23-26`).
- `main.cpp:173-179` enables the motor bridges right after that.
- Feedback sensing is gone and `/state` is not retained. So every reset swings each thrown turnout to closed. The real position comes back only at Loco2MQTT's next re-publish, up to about 30 s later.
- Resets are routine: every setup-mode save, serial `reboot`, BOOT-hold re-entry and firmware flash.

**Options debated**

*Option A: stay silent per channel until `/state` arrives (B's proposal)*
- Rejected because the hardware can't do it.
- Each turnout is a single GPIO whose level *is* the direction (`EspDigitalOutput.h:21-26`), so a channel has no "undriven" state.

*Option B: keep the shared STBY enable low until state arrives (A's proposal)*
- The Critic first called this infeasible, then conceded it would work.
- Rejected because it is operationally worse. The bridges would be dead for up to about 35 s on every boot. If the broker is down they stay dead until a timeout, and the board's startup would depend on the network.

*Option C: accept and document the ~30 s window*
- This is the fallback if persistence is ever declined.

*Option D: persist the last commanded positions (chosen)*

**Agreed design**
- Store one byte with one bit per channel (bit set = thrown).
- Store the *logical* position, not the pin level, so a change of orientation doesn't invert restored positions.
- Keep it in its own NVS namespace, separate from the config record, so rollback and `validate()` are unaffected.
- Write only when a position actually changes.
- A missing key or a read failure falls back to closed, which is today's behaviour.
- Restore the positions before enabling STBY.
- The store belongs on `TurnoutRegistry`, not on each `Turnout`, which avoids adding a port to eight constructors.

**For**
- Reboots stop moving turnouts.
- It is the only remaining defence against a reset moving points under a train.
- It also makes the setup-mode timeout (M4) and other restarts safe.

**Against**
- It adds a new port, an NVS adapter and a fake.
- Flash writes happen on each direction change. The agents judged this negligible because NVS spreads writes across flash and changes happen at human speed.
- The stored value can be stale after someone throws a turnout by hand. The next `/state` re-publish corrects it, so it is no worse than today.

### M2: `validate()` lets configs that can never connect boot into Normal mode

**What happens today:** `NodeConfig.h:113-127` checks only the node ID, pins and LocoNet addresses. Port 0 or 70000 is accepted, and so are a blank SSID or an over-length password. Four blank web-form octets produce the host `"..."`.

**Agreed rules for `validate()`:**
- Port must be 1–65535.
- SSID must be 1–32 bytes.
- Password must be at most 63 bytes, and empty is allowed. A's proposed 8-character WPA minimum was dropped because open networks are legitimate.
- A board with every channel unwired and only the ID set stays valid. B dropped the objection after the Critic pointed out this is a normal commissioning step.

**Compromise:** the blank or out-of-range octet check lives in the **web adapter** (`CaptivePortalServer.h:67-71`), not the domain. A plain domain rule that the host is non-empty would not catch `"..."` anyway.

**Owner decision:** no domain rule on the broker host, because mDNS is primary.

**For:** this closes a whole class of silent misconfiguration with cheap, pure, test-driven changes.

**Against:** a board saved with an unreachable config will drop into NeedsCommissioning after the upgrade. The agents agreed that is correct, but the commit message must say so.

### M3: mcs-net blocks `loop()`, so a short tap can be read as a 3 s hold

**What happens today**
- `EspMdnsResolver` can block for up to about 8 s while WiFi is down.
- `ButtonSetupModeTrigger.h:29-45` measures only `now - pressStart_`.
- The failure sequence: the button reads Low, then `loop()` stalls for more than 3 s, then it reads High. That brief tap is treated as a 3 s hold, and the board restarts into setup mode.
- Reviewer A raised this, and both B and the Critic confirmed it from the code.

**Compromise**
- Add a local poll-gap guard to `ButtonSetupModeTrigger`. If the time since the last Low sample exceeds a limit, restart the hold timer. This needs no mcs-net work.
- The real fix is making the mcs-net resolver non-blocking. That waits until a second reason to cut an mcs-net release exists.
- No reordering of network start versus enable until M1 has landed.

**For:** a cheap, testable guard against an accidental drop into setup mode during an outage.

**Against:** it treats the symptom, not the cause, and the stall itself remains.

### M4: Setup mode has no timeout

**What happens today:** setup mode exits only when the form is submitted (`main.cpp:263-271`). An accidental 3 s hold takes the node offline until someone power-cycles it.

**Agreed fix**
- After about 10 minutes with no HTTP request, restart.
- The setup flag is already cleared at boot, so the restart returns to Normal mode.

**Dropped:** an AP password. All three agreed it adds friction to the no-computer setup walkthrough, against a threat that requires being physically near the board.

**For:** the board recovers on its own from an accidental hold.

**Against:** someone filling in the form very slowly could hit the timeout. Re-arming on every request makes that unlikely.

### M5: Config load fallbacks

**Part 1, agreed**
- A corrupt or short v2 record currently returns `nullopt` and becomes a factory draft (`NvsConfigStore.h:57-84`), even when a valid v1 record exists.
- Fix: inside `NvsConfigStore`, fall through from v2 to v1 to legacy settings.
- This code is Arduino-only, so it has no native test coverage. Say so in the commit.

**Part 1 visibility, compromise**
- Now: print a serial banner at boot showing the boot mode and, in NeedsCommissioning, the `validate()` messages.
- Later: a distinct LED pattern, only if the owner still finds the dark LED confusing once the banner exists.

**Part 2, rejected by all three**
- A's `ConfigLoader` port, B's dual-writing of v1, and B's three-way `LoadResult` were all dropped.
- Reason: they add structure to a migration path that will be deleted after the next release, and dual-writing would store a second plaintext copy of the WiFi password.
- The rollback split-brain stays documented (`first-time-setup.md:134-141`) until v1 support is removed.

### M6: LED priority logic in `main.cpp`

**Agreed:** extract `StatusLedArbiter` (collision, then identify, then command flash, then off) out of `main.cpp:219-261` into the portable domain, with native tests.
- CLAUDE.md forbids business logic in the composition root.
- The arbiter is also where M9 gets tested.

**Dropped:** a portable `ControllerNode`/`NodeRuntime`, and an `index_sequence` helper for the eight hand-written channels. The agents judged both cosmetic and not yet needed, because the repeated wiring hasn't caused a bug.

### M7: A blocked node keeps republishing

**What happens today**
- `ControllerNode::tick()` runs `republisher_.update()` even while blocked (`ControllerNode.h:49-57`).
- `Loco2MqttCommandSource.h:12-13` and `task-status.md:52` both claim a blocked node stays silent, which is no longer true.
- Collision detection now runs on a non-retained 30 s heartbeat rather than the 500 ms boot check that `task-status.md:52` describes. The Critic found this; both reviewers missed it.

**Agreed fix:** skip republishing while a collision is latched, and fix the stale comments and docs.

**Dropped:** having the block expire on its own. A block that only a reboot clears is safer than two boards taking turns driving the same turnout.

**Deferred:** using the full MAC address for identity. Today only the last four hex digits are compared, so two boards that share them are never detected. This rides along with the next mcs-net release.

### M8: Repeated `TurnoutId` encoding

**Agreed**
- Now: add a `TurnoutId::forNode/node/channel` helper to replace the four places that derive the ID.
- Later: removing the stored `TurnoutConfig::id` from the record needs a new record version. It waits for the v1 removal.

### M9: Activity LED flashes on every re-publish

**Agreed design:** detect changes in `Turnout::moveTo` (returns "changed") and latch them in `TurnoutRegistry`. `ControllerNode::turnoutChanged()` replaces `turnoutCommandReceived()`.
- The Critic's per-channel array in the command source was conceded. The command source can't know the restored position, so it would flash falsely after every reboot.
- Repeated commands still rewrite the output, which corrects a hand-thrown turnout.

**For:** matches the owner's intent, and the change signal has a single source.

**Against:** this LED will no longer show that the link is alive, and the owner accepted that.

### M10: Serial input hardening

**Agreed**
1. Cap the serial line length. Today a long line with no newline keeps growing the heap.
2. Don't echo a rejected line. Today a mistyped `wifi` command prints the password back to the console and to the web page.

**Dropped:** A's rewrite of the web form to stop routing through text commands. It fails safely, and the reuse was a deliberate design choice.

### M11: Unwired channels report positions

**Dropped.** This is a documented choice (`task-status.md:103-106`), and `/position` has no consumer yet.

B also successfully argued against the Critic's proposed rule rejecting "address set but pin unwired". Entering an address before wiring a channel is a legitimate commissioning order.

### M12: Docs still describe the feedback era

**Agreed, do it first.**
- CLAUDE.md lines 39 and 53 still name `Debouncer` and `PwmOutput` as current, and every Claude session loads that file.
- In `software-class-list.md`: the "Historical" block and the fake names in the ports table are stale.
- In `task-status.md`: the test counts are stale, there is a broken `test_.` reference, and the collision row is wrong.
- Delete stale text rather than annotating it, because git keeps the history.

### M13: `Instant` ordering operators and stale comments

**Agreed**
- Delete the `<`/`>` operators on `Instant`. They are wrap-unsafe (`Deadline.h:29` already warns against them) and nothing uses them. Check `test_instant` and let the compiler confirm.
- Fix the rollover comment in `ArduinoClock`.
- The `.claude/opencode-review-last-commit.txt` marker stays, because it was committed on purpose in `fe0c2e7`.

### M14: Platform and library versions are not pinned

**Agreed:** pin `espressif32` and `PubSubClient` exactly. `NvsConfigStore.h:81-83` already contains a workaround that depends on the IDF version, so the risk is concrete.

**Dropped:** removing the vendored Catch2. If compiler warning flags are wanted, they go in a separate commit so the findings don't bury other changes.

---

## Ideas considered and rejected by consensus

| Idea | From | Why rejected |
|---|---|---|
| Keep each channel undriven until `/state` arrives | B1 | One GPIO per turnout can't be undriven |
| Hold STBY low until state arrives or a timeout passes | A1 | It works, but leaves the bridges dead for up to about 35 s every boot and makes boot depend on the network |
| Suppress position reports until state is known | Critic | `/position` has no consumer, and persistence makes the reports correct anyway |
| Password on the setup-mode AP | A4, B10 | Friction for customers against a threat that needs physical proximity |
| `ConfigLoader` port, v1 dual-write, three-way `LoadResult` | A5, B3, B6 | Too much machinery for a migration path that will be deleted; dual-write duplicates the password |
| Portable `ControllerNode`, `NodeRuntime`, `index_sequence` helper | A7, B8 | Not needed yet; the eight-way repetition hasn't caused a bug |
| Duplicate-ID block that clears on its own | B2 | Two boards could take turns driving the same turnout; a block cleared by reboot is safer |
| Web form submits typed commands instead of text | A10 | Fails safely; the reuse was deliberate |
| WPA 8–63 character password rule | A2 | Open networks are valid |
| `validate()` rejects "address set but pin unwired" | Critic | Blocks a legitimate commissioning order |
| Remove vendored Catch2 | B11 | Churn for no benefit |
| Remove the review-marker file | A13 | It was committed on purpose |

---

## Implementation plan (agreed order)

Sizes: **S** is about an hour or less. **M** is a few commits. Only task 12 needs a change in the `mcs-net` library repo. Every task follows test-driven development: write a failing native test first, wherever the code compiles natively. Commit using `/arlo-commits`.

1. **Doc correction** (M12). S.
   1. Fix CLAUDE.md lines 39 and 53 to name the current classes and remove the claim that `adapters/` and `application/` are empty.
   2. In `software-class-list.md`, delete the stale "Historical" bullets and fix the fake names in the ports table. Add that `/state` is not retained and is re-published about every 30 s, and describe the boot behaviour.
   3. In `task-status.md`, refresh the test counts, fix the `test_.` reference, record the classes removed in `e9ecd4d`, and correct the collision row at line 52. Note that v1 removal comes after the next release.

2. **Persist turnout positions** (M1). M.
   1. Test: `Turnout::begin(initial)` drives the level for `initial`.
   2. Test: `TurnoutRegistry` loads the mask from a fake `TurnoutPositionStore`, starts each turnout from its bit, and saves only when a position changes.
   3. Add the `TurnoutPositionStore` port (`load`, `save` of one byte) and its fake.
   4. Add `NvsTurnoutPositionStore` (Arduino-only, own namespace, `u8` key; a failed read falls back to closed).
   5. Wire it into `ControllerNode`, keeping enable after `begin()`.
   6. Add a "restore, then enable" comment at `main.cpp:175-179`.
   7. Update the boot-behaviour docs.

3. **`validate()` rules and web octet check** (M2). S.
   1. Tests for port, SSID length, password length, an empty password, and an all-unwired board.
   2. Add the rules.
   3. Web-adapter test: blank or out-of-range octets are rejected with a clear error.
   4. Add the octet check, plus `required`/`min`/`max` on the form inputs.
   5. In the commit message, note that unreachable saved configs now enter NeedsCommissioning.
   6. No broker-host rule.

4. **Blocked node stops republishing** (M7). S.
   1. Test that nothing is published while a collision is latched.
   2. Skip `republisher_.update()` while blocked.
   3. Fix the comments in `Loco2MqttCommandSource.h` and `task-status.md:52`.

5. **Extract `StatusLedArbiter`** (M6). M.
   1. Native tests for priority order, identify expiry and re-arm, and clock wraparound.
   2. Move the logic out of `main.cpp:219-261`. The inputs are blocked, identify, changed and now; the output is a `Level`.
   3. Replace the block in `loop()` with one call.

6. **LED flashes on real direction changes only** (M9; do it after tasks 2 and 5). S.
   1. Tests: a repeat reports unchanged, a position matching the restored one reports unchanged, and a real change reports changed.
   2. Make `moveTo` return a bool and latch it in the registry.
   3. Replace `turnoutCommandReceived()` with `turnoutChanged()`.
   4. Remove `received_`/`consumeReceived` from the command source and adjust its test.
   5. Update `first-time-setup.md:111`.

7. **Poll-gap guard in `ButtonSetupModeTrigger`** (M3, local). S.
   1. Fake-clock tests: Low at 0 then High at 5000 does not request setup mode. Continuous Low polls for 3 s does.
   2. Restart the hold timer when the gap since the last Low sample exceeds about 500 ms.
   3. Apply the same guard to `ButtonIdentifyRequestTrigger` if the code is nearly identical.

8. **Setup-mode idle timeout** (M4). S–M.
   1. `SetupSessionTimeout` built on `Deadline`, with tests.
   2. Any HTTP request re-arms it; expiry calls `ESP.restart()`.
   3. Document it in `first-time-setup.md`.

9. **Config load fallback and serial boot banner** (M5, part 1). S.
   1. In `NvsConfigStore`, fall through from v2 to v1 to legacy. This has build-check coverage only; say so in the commit.
   2. Print the boot mode at start-up, plus the `validate()` messages in NeedsCommissioning.
   3. Add a sentence about the rollback split-brain to the docs.

10. **Input hardening** (M10). S.
    1. Test and cap the serial line length.
    2. Test and redact rejected lines on both the serial and web paths.

11. **Small cleanups** (M13, M14, M8 helper). S each, as separate commits.
    1. Delete `Instant`'s ordering operators.
    2. Fix the `ArduinoClock` comment.
    3. Pin `espressif32` and `PubSubClient`, and note in CLAUDE.md how to bump them.
    4. Add the `TurnoutId::forNode` helper.
    5. Optional: compiler warning flags in a separate commit.

12. **mcs-net release** (M3 root cause and full-MAC identity). M. Do this only when a second reason to cut a release exists.
    1. Make the resolver return immediately and skip connecting while WiFi is down.
    2. Use the full MAC for identity and the MQTT client ID.
    3. Tag a release and bump the pin in both environments.
    4. Only then consider starting the network after enable, which depends on task 2.

13. **Remove v1/legacy config support** (after the next firmware release). M.
    1. Drop the v1 and legacy load paths and the v1 record.
    2. Drop the stored `TurnoutConfig::id` with a new record version and a migration test.
    3. Remove the rollback caveat from the docs.

## Remaining open question

Once the serial banner (task 9) exists, does a dark LED in NeedsCommissioning still need its own pattern? Decide after using the banner.
