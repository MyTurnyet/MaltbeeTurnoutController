# Maltbee Turnout Controller bench test guide

Use a spare controller and a bench turnout with no train on it. **For the first session, do steps 1–3 on the firmware already installed.** The goal is to capture a failed throw while it is still happening. Do the v0.2.0 upgrade, outage, and rollback checks afterward.

## 1 Set up the turnout and MQTT recording

1. Fill in the worksheet below. The board's physical channel number and the LocoNet address used in JMRI are separate values. Use the configured direction GPIO and confirm the board revision before using the pin map.
2. With power off, leave the Tortoise connected and clip an isolated multimeter in **DC volts** mode across motor terminals **1 and 8**. Keep red and black on the same leads for the whole test so the sign of the reading shows direction. If using a scope, use a differential probe across the motor outputs. Keep grounded scope clips off both motor leads.
3. Start an MQTT subscription if `mosquitto_sub` is available. Replace `BROKER_IP` and `ADDRESS` with the real values, and replace `1883` if the broker uses a different port. This command only listens. Operate the turnout from JMRI and confirm the subscription shows `CLOSED` and `THROWN`.

   ```sh
   mosquitto_sub -h BROKER_IP -p 1883 -v -t 'loconet/turnout/ADDRESS/state'
   ```

| Date and time | Board revision | Installed firmware | Physical channel | LocoNet address | Direction GPIO |
| --- | --- | --- | --- | --- | --- |
| | | | | | |

[Board channel and inverter map](../../internal_documents/pcb-design-decisions-node-controller-rev-a.md#channel-allocation)

## 2 Record two working throws and one missed throw

1. Select **Closed** in JMRI. Record the signed motor voltage immediately and at five seconds, and note where the points landed.
2. Select **Thrown** and take the same readings. When both directions work, the readings at the motor should typically be similar in magnitude and opposite in sign. The wiring determines which sign corresponds to Closed.
3. Cycle at the faster pace that usually triggers the problem. **On the first miss, stop clicking and leave the final command in place.** Record the last MQTT message, signed motor voltage immediately and at five seconds, and whether the points eventually reached the requested direction. If you miss the initial meter reading, leave that cell blank and record the steady reading. A phone video of the meter and turnout can help correlate what happened.

| Run | Last MQTT payload | Motor voltage immediately | Motor voltage after 5 s | Where the points landed |
| --- | --- | --- | --- | --- |
| Good Closed | | | | |
| Good Thrown | | | | |
| Miss | | | | |

If the fault does not recur, record the number of cycles, approximate pace, and which channel you tried. Keep the baseline setup available for another attempt.

## 3 Trace a sustained miss

Leave the failed command selected. If the pins are accessible, measure the ESP32 direction GPIO and both TB6612 direction inputs **relative to board ground**. Continue measuring motor voltage **across the two motor leads**. Compare the failed direction with the working direction.

| What you see | What to measure or check next |
| --- | --- |
| The ESP32 direction GPIO never changes | Save the exact MQTT topic and payload. Check the configured channel, serial output, and any sign of a reset. |
| The GPIO changes and both TB6612 inputs read the same | Record both levels. Check the 74HC04 inverter path, its connections, and solder joints. |
| The TB6612 inputs are opposite, but motor voltage stays near zero | Compare voltage across the board's motor output with voltage at the connected Tortoise. If both are low, measure the bridge's motor supply and shared `STBY`. If the board output is correct, check the connector and harness. |
| The opposite polarity appears briefly and disappears | Compare when it drops with the MQTT messages, reset output, or a drop in motor supply or `STBY`. |
| The motor has sustained opposite voltage and the points still do not move | Check the Tortoise and linkage. |

**Send back** the worksheet and the three readings, plus the MQTT or serial output around the miss. Include GPIO and driver input readings if you can reach them. The motor readings alone are enough to start.

## 4 Flash v0.2.0 and verify guarded recovery

Do this after the baseline capture. Identify the known-good firmware image you can reinstall before replacing it. Disconnect the spare board's **motor supply** while keeping ESP32 logic powered. From the Maltbee repository with the v0.2.0 firmware source, identify the spare controller's USB port. Close any monitor already using it before uploading.

```sh
pio device list
pio run -e esp32dev -t upload --upload-port YOUR_USB_PORT
pio device monitor --port YOUR_USB_PORT --baud 115200
```

- [ ] In the serial monitor, enter `recovery`. On a first upgrade with no saved directions, look for the pending directions and confirm the **blue bridge-enable LED stays off**.
- [ ] Send a fresh JMRI command to each wired channel with a LocoNet address. For a wired channel without an address, enter a local direction, such as `recovery 1 closed`. Substitute the actual channel and intended direction. Mark unused outputs **not wired**.
- [ ] If there are two or more wired channels, leave one direction pending. Confirm the blue LED stays off. Supply the final direction and confirm the LED comes on automatically. With one wired channel, check before and after its first fresh direction.
- [ ] Subscribe to the board's command receipts as well as the `/state` topic. Replace `NODE_ID` with the board's node ID. Each receipt shows the direction the board received, including commands blocked by a duplicate node ID. A receipt does not confirm a GPIO write or points movement.

  ```sh
  mosquitto_sub -h BROKER_IP -p 1883 -v -t 'loconet/turnout/ADDRESS/state' -t 'mtc/NODE_ID/turnout/ADDRESS/received'
  ```

- [ ] Verify the staged directions before restoring motor power. Then repeat the slow and rapid cycles. On a miss, note whether the final `/state` has a matching receipt. Save any `mtc` serial lines around a missed throw, including the reset reason and receive or GPIO-write events if present.

[Recovery commands and LED behavior](../first-time-setup.md#recovering-saved-directions)

## 5 Check setup during outages and exercise rollback

Keep motor power isolated for these checks. Use the spare setup so the layout's Wi-Fi and broker stay available.

- [ ] **Wi-Fi unavailable.** With the spare controller already running, hold BOOT for about three seconds and release. Record whether `MTC-Setup-XXXX` appears after restart, how long it takes, and whether USB serial stays responsive. If the gesture misses, release and retry. Record that too.
- [ ] **Wi-Fi available and test broker unreachable.** Repeat the same BOOT check with the spare still connected to Wi-Fi. Restore the broker afterward and check that the controller can recover when it receives fresh directions.
- [ ] **Rollback and re-upgrade.** With motor power still off, reinstall the known-good older firmware, then reinstall v0.2.0. Enter wireless setup and choose **Reset saved directions**, or enter `recovery reset` over USB while in setup. Stage any local directions again, restart into normal operation, and verify that recovery waits for the remaining directions. Restore motor power only after verifying the intended directions and bridge-enable behavior.

| Check | Result | Notes or log filename |
| --- | --- | --- |
| Initial recovery and bridge enable | | |
| BOOT with Wi-Fi down | | |
| BOOT with broker unreachable | | |
| Rollback and re-upgrade | | |
| Miss after upgrade, if any | | |

[Rollback procedure](../first-time-setup.md#recovering-saved-directions) · [Task tracker](weighted-task-list.md)
