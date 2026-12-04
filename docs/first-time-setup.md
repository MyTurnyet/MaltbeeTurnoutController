# First-Time Setup Guide (Wireless — No Computer Required)

This guide walks a customer through configuring a new Maltbee Turnout
Controller board using only a phone or laptop's WiFi — no USB cable to a
computer, no serial terminal, no software to install. It documents the
**wireless commissioning** flow described in
`docs/software-class-list.md` ("Wireless Commissioning & Field
Identification").

> A USB (or other) *power* connection is still required — the board has to be
> powered on to do anything. What this guide avoids is plugging the board
> into a **computer** to run setup commands over a serial connection.

## What You'll Need

- The board, powered on (via whatever power connection it ships with).
- For each Tortoise, connect motor terminals **1** and **8** to the board's
  two motor outputs for that channel. Leave the board's feedback inputs unused.
- A phone, tablet, or laptop with WiFi.
- Your home WiFi network name (SSID) and password. The ESP32 only joins
  **2.4 GHz** networks — if your home network is 5 GHz-only, use your
  router's 2.4 GHz band/SSID instead.
- The address and port of your MQTT broker — the Loco2MQTT device's IP
  address and its broker port (the default MQTT port is `1883`). The board
  first tries to find the device by its name, `loco2mqtt.local`, and falls
  back to the address you enter here if that lookup fails.
- The LocoNet turnout address (1–2048) each of this board's turnouts should
  answer to, as set up in JMRI.
- A node ID for this board: a number from **1 to 16**, unique among all the
  turnout controller boards on your layout.

## Step 1: Enter Setup Mode

1. Make sure the board is already powered on and running normally — don't
   hold BOOT while plugging it in or resetting it.
2. Press and hold the board's **BOOT** button for about 3 seconds, then
   release it.

Releasing BOOT after that hold reboots the board into setup mode: it skips
normal startup and starts its own WiFi network instead of joining yours.

## Step 2: Connect to the Board's WiFi Network

Look for a WiFi network named:

```
MTC-Setup-XXXX
```

where `XXXX` is 4 characters unique to that board (taken from its hardware
address) — this is how you tell multiple new boards apart if you're setting
several up at once. The network is open (no password needed).

Connect your phone or laptop to it.

## Step 3: Open the Setup Page

Most phones and laptops will automatically pop up a "sign in to network"
page within a few seconds of connecting — that's the board's setup form.

If it doesn't appear automatically, open a web browser and go to:

```
http://192.168.4.1
```

## Step 4: Fill Out the Form

Enter:

- **Node ID** — the 1–16 number you chose for this board.
- **WiFi SSID** and **WiFi Password** are your home network credentials. The
  password field is blank when you reopen setup. Leave it blank to keep the
  saved password, or enter a new one to replace it. To switch to a network
  that does not require a password, leave the field blank and select
  **Clear saved password for an open network**.
- **Broker Host** / **Broker Port** — enter an IPv4 address or a hostname
  and a port (usually `1883`). Leave both host fields blank to use mDNS
  discovery alone.
- Under **Advanced: Turnout Wiring**, each channel's **LocoNet Address**.
  Leave it blank for a channel that isn't used; the board ignores that
  channel's commands.
- Each turnout has one ESP32 direction output. The pin selectors start with
  the board's standard wiring on a fresh installation and preserve saved
  choices on a configured board. Use **not wired** for an unused pin and
  replace any pin marked **unavailable** before saving.

Press **Save**.

- If everything is valid, the page will show `REBOOTING` and the board will
  restart, join your home WiFi, and connect to the broker.
- If validation fails, you'll see a message starting with `ERROR:`. Check
  the node ID, the output GPIO assignments, and the LocoNet addresses.
  Return to the form and try again.
- If the board cannot read a saved password, enter it again or explicitly
  clear it for an open network. If it reports a flash write error, it stays
  in setup so you can retry the save.

## Step 5: Confirm It's Running

Once rebooted, the red `STATUS` LED at the board edge tells you what's
going on:

| LED behavior | Meaning |
|---|---|
| Off | Normal — running quietly, nothing to report. |
| Blinks its node number (N short blinks, pause, repeat) | Someone short-pressed BOOT to ask "which board is this?" — see below. |
| Fast, steady blinking (no pauses) | **Duplicate node ID** — another board on the network is announcing the same ID (this can appear up to about 30 seconds after the board starts). The board stops applying turnout commands. Re-enter setup mode (Step 1) and give this board a different ID. |
| Three quick flashes | The controller applied a changed direction. A repeat command can reassert the output without flashing. |

The small blue LED on the ESP32 module itself is not a status light — it
shares a wire with the motor-driver enable, so **solid blue means the board
is powered up and able to drive turnouts.** If it is dark while the board is
running normally, no turnout can move; that's a fault worth reporting. It is
also dark on purpose while you're in setup mode (Step 1), where the board
deliberately won't drive anything.

To confirm a board's identity once it's running normally, **briefly** press
BOOT. The LED blinks complete groups for the node ID, up to about 7.4
seconds for ID 16. If the board misses a gesture during a network outage,
release BOOT and try again.

Turnout status shows the last direction the controller commanded. The ESP32
has no turnout contact feedback to confirm that the points moved or detect a jam.

## Recovering Saved Directions

If the saved directions are missing, unreadable, or for different wiring,
the shared motor enable stays off. The first boot after upgrading from
firmware that did not save directions uses this recovery procedure.
In normal operation, the board waits for fresh MQTT directions for every
wired turnout with an address. Once it has all required directions and
successfully saves them, it can enable the bridges automatically.

For a **wired turnout without an address**, provide an initial direction
through either setup path:

- **Wireless:** Enter wireless setup and open **Turnout direction recovery**.
  Stage the channel's Closed or Thrown direction. Restart the controller
  after staging the local directions. Motors stay off throughout wireless setup.
- **USB serial:** At 115200 baud, enter `recovery` to see status or
  `recovery 1 closed` to stage channel 1. Use `thrown` for the other direction.
  When all directions are available, the controller can enable automatically.

Mark unused direction outputs **not wired**, including any default GPIO
assignments for channels without a motor. The blue LED indicates shared
bridge enable. The `mtc` USB serial messages show reset reason, recovery
state and pending channels (bit 0 is channel 1), and command receive,
gate and GPIO-write events. A trace with `dropped=` above zero has lost earlier
events. It records the output level the firmware wrote.

If you run older firmware after upgrading, it can move points without
updating the new direction record. Before returning that board to service,
start the newer firmware in wireless setup with motor power disconnected.
Use **Reset saved directions** or USB `recovery reset`, then stage any
local directions and restart. Verify the staged directions before restoring
motor power. Keep using the same motor-power isolation if setup or recovery
fails.

## Changing Settings Later

You can re-run this whole process at any time — e.g. to move a board to a
new WiFi network, or fix a duplicate node ID — by repeating Step 1. Holding
BOOT for 3 seconds during normal operation, then releasing it, always
re-enters setup mode, even on a board that's already configured and
working.

After a firmware upgrade, the board reads settings saved by earlier versions,
including the direction GPIO, orientation, and LocoNet address for each
turnout. It ignores old feedback and timing settings. A save writes the
configuration in a new record and preserves older records for firmware rollback.
If you upgrade again after rolling back, the board uses the newer record
when one exists.

## Troubleshooting

- **Don't see `MTC-Setup-XXXX` in your WiFi list:** the hold probably
  wasn't caught, or was released too early. Make sure the board is fully
  powered on and running first, then press and hold BOOT for a full 3
  seconds and release it — check again after it reboots.
- **The setup page didn't pop up automatically:** browse to
  `http://192.168.4.1` manually (Step 3).
- **Turnouts don't move even though the board is online:** check two things
  on the setup form's **Advanced: Turnout Wiring** section. First, each
  channel needs a **LocoNet Address** — a channel with a blank address
  never receives commands. Second, the channel's output pin and orientation
  must match how the Tortoise is wired. Re-enter setup mode
  (Step 1) to fix either one.
- **Need to replace the saved WiFi password:** re-enter setup mode (Step 1),
  enter the new password, and press **Save**.
