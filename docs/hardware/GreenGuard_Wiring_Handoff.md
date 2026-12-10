# GreenGuard wiring handoff

See [Current wiring](WIRING.md) for the later AI-Thinker camera, MPU6050 and Android Wi-Fi additions.

Wiring reference for the ESP32 DevKit, Waveshare camera, SmartElex 10D, four motors, two ultrasonic sensors, GPS, battery, fuse, and rocker switch.

## Prompt to give GPT

> Use this document to walk me through wiring my GreenGuard rover. I am a beginner. Start with the parts I can wire with power disconnected, then explain what to measure and test before moving on. Tell me which physical terminal each wire goes to and show simple diagrams for shared connections. Use the GPIO numbers in this document. If a pin label, connector orientation, or part rating depends on the exact hardware revision, tell me what marking or photo to check before I connect it. I currently have one 1 kΩ resistor and one 2.2 kΩ resistor.

## The hardware and what has been tested

| Part | Role |
|---|---|
| Classic ESP32 DevKit, ESP32-D0WD-V3, 4 MB flash | Main controller. Runs `GreenGuardRover`, reads the sensors, controls the driver, and connects to the phone over BLE. |
| Waveshare ESP32-S3-CAM-OV5640 | Runs `GreenGuardPath` and sends guidance to the DevKit over UART. The OV5640 attaches via its existing ribbon cable. |
| SmartElex 10D Smart Motor Driver with PWM/RC inputs | Two channels. Channel 1 drives the left side. Channel 2 drives the right side. The board covered here has a four-position MODE DIP switch and a white five-pin PWM/analog connector. |
| Four JGB37-520 brushed DC motors, 12 V, 107 RPM | Front left, rear left, front right, and rear right. |
| Two HC-SR04 modules | Left and right side sonar. Each has a 5 V ECHO output that needs a divider. |
| SmartElex NEO-M9N GPS breakout and SMA antenna | GPS coordinates and fix status. Uses 3.3 V supply and UART. |
| SmartElex TPS565201 5 V buck | Regulated 5 V for logic and sensors. |
| Pro-Range 3S2P 4400 mAh Li-ion pack | 11.1 V nominal and 12.6 V fully charged. Use the identified discharge connector for the rover. |
| Fuse holder and rocker switch | Main fuse and master on/off switch in the battery positive wire. The exact DC ratings are still open. |

The Waveshare flash verified and produced live guidance frames on USB. The DevKit flash verified and printed its startup message on USB. The rover sketch passed simulated row motion and stop scenarios. The physical UART link, motor directions, and assembled power harness still need bench verification.

## 1. Wire the battery, fuse, rocker switch, and power branches

Keep the battery disconnected while wiring. This is the target harness layout once the power parts are qualified.

```text
Battery discharge +
  │
  └── Inline DC fuse near the battery
        │
        └── DC-rated rocker ON/OFF switch
              │
              └── Switched positive distribution point
                    ├── 5 V buck VIN+
                    └── Motor-supply regulator IN+
                          └── Regulated motor supply OUT+ → SmartElex 10D VIN

Battery discharge − → common ground distribution point
  ├── 5 V buck VIN−
  ├── Motor-supply regulator return, per its pinout
  └── SmartElex 10D power GND
```

1. Identify the battery discharge positive and negative using the pack markings and verify polarity with a meter. Keep the charge connector separate from rover power.
2. Wire battery positive to one end of the inline fuse holder. Wire the other end of the holder to one contact of the rocker switch. The remaining switched contact feeds the positive distribution point. A plain two-terminal SPST switch has one contact on each end of this path. If the switch has three terminals, confirm the pinout from its part number or markings first. Some illuminated switches have a separate lamp terminal.
3. The main fuse, holder, and switch need documented DC ratings for this pack, wiring, and load. The cart's `5×20 mm 10 A 250 V AC` glass fuse and BLX-A holder have unverified DC suitability here. The rocker’s DC switching rating is unverified. Choose fuse size for the protected wiring and startup current, with a DC interrupt rating appropriate to the available battery fault current. Protect smaller branch wires separately where the main fuse cannot protect them. [DC wiring and fuse selection](https://www.victronenergy.com/media/pg/The_Wiring_Unlimited_book/en/dc-wiring.html)
4. Keep motor current on the dedicated power harness. Use a common ground reference for the power and signal circuits, with a direct motor-driver power return to the ground distribution point. Use suitable connections and strain relief. Leave a little slack where the rocker suspension moves.
5. The selected motors have a 12 V maximum according to the project’s supplier record. The 10D accepts 7–22 V at `VIN`, while the fully charged battery reaches 12.6 V. The motor supply therefore needs to stay within the motor limit and be qualified for startup current and braking. The previously proposed approximately 11.5 V converter is still unverified for this use. For an isolated first motor check, use a suitable current-limited bench supply at up to 12 V, with the rover battery disconnected. [SmartElex 10D power terminals](https://robu-prod-media.s3.ap-south-1.amazonaws.com/uploads/2023/09/10D_MotorDriver_RP_Manual.pdf#page=5)

Keep the full battery-powered motor branch unpowered while the fuse, switch, and motor supply are unresolved. The logic and wiring checks below can proceed on a verified supply.

## 2. Connect the regulated 5 V and grounds

Connect switched battery positive to buck `VIN+` and common ground to `VIN−`. Measure approximately 5.0 V between `VOUT+` and `VOUT−` with the loads disconnected before attaching the boards. Follow the silkscreen since the physical left and right positions reverse when the module is flipped. [SmartElex 5 V buck manual](https://robu-prod-media.s3.ap-south-1.amazonaws.com/uploads/2025/03/SmartElex-TPS565201DDCR-Buck-Module-5V-5A-manual-.pdf#page=2)

| Destination | Power connection |
|---|---|
| Both HC-SR04 modules | `VCC` to buck `VOUT+`, `GND` to common ground. |
| Waveshare ESP32-S3 | Regulated 5 V and return via a correctly wired USB-C power adapter at the board’s USB-C input. Its lithium-cell connector is for a 3.7 V cell. |
| ESP32 DevKit | Use regulated 5 V through USB, or through the specific board’s documented `5V` input and `GND`. Use one power input at a time. Disconnect the external 5 V feed and power it by laptop USB for flashing. |
| GPS breakout | `VCC` to 3.3 V, such as the DevKit’s `3V3` rail if it has adequate current margin. `GND` to common ground. |
| SmartElex 10D | Its screw-terminal `VIN` and `GND` are supplied by the motor branch above. The white connector carries the control signals and signal ground. |

[Espressif DevKit power options](https://documentation.espressif.com/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html) · [Waveshare board ports](https://docs.waveshare.com/ESP32-S3-CAM-OVxxxx) · [GPS breakout manual](https://robu-prod-media.s3.ap-south-1.amazonaws.com/uploads/2024/10/SmartElex-GPS-Breakout-%E2%80%93-NEO-M9N-SMA.pdf)

## 3. Set the 10D mode and wire the controls

With motor power disconnected, set MODE switches **1–4 to OFF, OFF, ON, ON** for **PWM Linear Independent**. Fit the **3.3 V logic-select shunts** on the input selector beside the white connector. In this mode `S1` and `S2` set channel speed, and `D1` and `D2` set channel direction. The DevKit code generates 400 Hz PWM and sends zero duty when stopped. [10D mode table](https://robu-prod-media.s3.ap-south-1.amazonaws.com/uploads/2023/09/10D_MotorDriver_RP_Manual.pdf#page=9) · [Independent PWM behavior](https://robu-prod-media.s3.ap-south-1.amazonaws.com/uploads/2023/09/10D_MotorDriver_RP_Manual.pdf#page=13)

| DevKit GPIO | White 10D connector |
|---|---|
| `GPIO25` | `S1` / `PWM1` |
| `GPIO26` | `D1` / `DIR1` |
| `GPIO27` | `S2` / `PWM2` |
| `GPIO14` | `D2` / `DIR2` |
| `GND` | `GND` |

On the pictured driver, the white connector labels read `GND`, `D2`, `S2`, `D1`, `S1` from the RC sockets toward the USB socket. Identify the pins by the printed labels on the actual board and trace them through the supplied cable. [10D board diagram](https://robu-prod-media.s3.ap-south-1.amazonaws.com/uploads/2023/09/10D_MotorDriver_RP_Manual.pdf#page=5)

## 4. Connect the four motors in parallel

Every motor has two wires. Each motor goes **across** the two terminals for its side. The front and rear motors on the same side share those terminals. `A` and `B` are switched motor outputs. The direction depends on which way each motor's two wires are connected and how it is mounted.

```text
Left side                           Right side

M1A ───────┬───────────┐            M2A ───────┬───────────┐
           │           │                       │           │
       [Front left] [Rear left]            [Front right] [Rear right]
           │           │                       │           │
M1B ───────┴───────────┘            M2B ───────┴───────────┘
```

If two wires do not fit securely in a screw clamp, join them in a suitable splice and run one short lead from the splice to that terminal. With the wheels lifted, verify both wheels on each side would move the rover forward during a forward command. If one runs backward, disconnect power and swap only that motor's two leads.

## 5. Connect the Waveshare camera UART

| Waveshare UART header | ESP32 DevKit |
|---|---|
| `U0TXD` / `GPIO43` | `GPIO21` / camera UART RX |
| `U0RXD` / `GPIO44` | `GPIO22` / camera UART TX |
| `GND` | `GND` |

`TX` goes to `RX` in both directions. The link runs at **115200 baud**. The USB connection is used for camera diagnostics. The SD card is left unused so its shared pins can carry UART. Keep the OV5640 ribbon in the board’s camera connector. [Waveshare documentation](https://docs.waveshare.com/ESP32-S3-CAM-OVxxxx)

## 6. Connect left and right ultrasonic sensors

| Sensor pin | Left sensor | Right sensor |
|---|---|---|
| `VCC` | Regulated `5 V` | Regulated `5 V` |
| `GND` | Common ground | Common ground |
| `TRIG` | DevKit `GPIO32` | DevKit `GPIO18` |
| `ECHO` | DevKit `GPIO33` **through its own divider** | DevKit `GPIO19` **through its own divider** |

Put one resistor between `ECHO` and the junction. Put the other resistor between the junction and `GND`. The DevKit input wire attaches at the junction. **Never wire the 5 V ECHO signal straight to a GPIO.**

```text
HC-SR04 ECHO ── R top ──●──── DevKit GPIO33 or GPIO19
                        │
                     R bottom
                        │
                        GND
```

| Pair | Nominal GPIO voltage from a 5.00 V ECHO | Use |
|---|---|---|
| **1.5 kΩ top, 2.2 kΩ bottom** | **2.97 V** | Preferred for the final build. Get one pair for each sensor. |
| **1 kΩ top, 2.2 kΩ bottom** | **3.44 V** | This is the pair currently on hand. Use it for one controlled bench check if the regulated supply measures close to 5.0 V and the DevKit’s 3.3 V rail is normal. It leaves less headroom. At a 5.25 V ECHO the calculated output is 3.61 V, above the nominal 3.3 V GPIO’s documented 3.6 V upper input value. |
| 2.2 kΩ top, 1 kΩ bottom | 1.56 V | Too low for a reliable HIGH on the ESP32. |

To check the divider with a multimeter, leave the GPIO and sensor disconnected. Temporarily feed regulated 5 V into the end marked `ECHO` and measure the junction relative to `GND`. Remove the temporary feed before wiring the real signal. This checks the divider and polarity. A normal multimeter may average short ECHO pulses, so a low meter reading on a running sensor does not establish its peak voltage. If there is only one resistor pair, test one sonar at a time. The full rover uses two separate pairs. [ESP32 input voltage specifications](https://documentation.espressif.com/esp32_wroom-32_datasheet_en.pdf#page=26)

## 7. Connect GPS and phone

| SmartElex GPS label | Connection |
|---|---|
| `VCC` | Regulated `3.3 V` |
| `GND` | Common ground |
| `TX` | DevKit `GPIO16` / UART RX |
| `RX` | DevKit `GPIO17` / UART TX |
| `SMA` | GPS antenna, placed with a clear view of the sky |

Follow the breakout labels instead of assuming a wire-color order. GPS UART runs at **9600 baud**. The phone communicates over Bluetooth as **GreenGuard Rover**. Its own camera and speaker handle photo observations and spoken results. [SmartElex GPS manual](https://robu-prod-media.s3.ap-south-1.amazonaws.com/uploads/2024/10/SmartElex-GPS-Breakout-%E2%80%93-NEO-M9N-SMA.pdf)

## 8. Parts to leave aside during the first build

- **MPU6050:** The current rover firmware leaves it unused.
- **Separate 3S protection board:** Leave it disconnected until the pack’s internal protection and cell connections are confirmed. Keep the assembled battery pack intact. Verify the charger is suitable for this exact 3S Li-ion pack and charge connector before using it.
- **Loose 100 µF capacitors and spare KF301 terminal blocks:** These have no required connection in the first bench harness. Add them only as part of a verified circuit or mechanically secured terminal assembly.
- **Older GreenGuard PCB/carrier wiring sheets:** The prior v19 sheets use a different GPIO map and refer to XIAO and 7Semi hardware. The tables above match the firmware flashed for the current system.

## 9. First power-up sequence

1. **Unpowered check.** Identify every label. Check polarity and verify the intended ground connections. Inspect the wiring for loose strands and shorts. Confirm each ECHO divider separately.
2. **Logic-only check.** Keep the motor supply disconnected and the driver's control plug unplugged while the driver is unpowered. Verify the 5 V output before connecting the boards. Power the DevKit and Waveshare, then connect the sensors. Look for the DevKit startup banner and live camera frames, and check GPS and sonar status in the phone app. Both boards use USB serial at 115200 for diagnostics.
3. **Driver-only check if needed.** Lift the wheels or secure one motor. Leave the ESP32 control cable unplugged. With driver power off, set all four MODE switches to `OFF` for Test Mode. Connect the current-limited bench supply and briefly use the onboard test button for the wired channel. Disconnect power and restore `OFF, OFF, ON, ON` before reconnecting the ESP32. [10D test buttons and modes](https://robu-prod-media.s3.ap-south-1.amazonaws.com/uploads/2023/09/10D_MotorDriver_RP_Manual.pdf)
4. **Integrated check with wheels raised.** Verify forward direction and test Phone Stop and Bluetooth disconnect before any floor run. Keep the physical power switch accessible. The phone Stop command is a software control.
5. **If Start is unavailable.** Select a field and connect to the rover. The firmware requires fresh samples from both sonars and fresh camera guidance with confidence of at least `320` out of `1000`. The observed camera bench readings were `287–306`, so that particular view would keep Start blocked. Check the camera view and the crossed UART wires before treating this as a motor driver fault.

The simulator also showed that rebooting the camera by itself can reset its sequence counter. The running rover may reject those new low-numbered frames, time out, and latch a stop. With motor power off, restart both controllers and recheck the inputs before attempting another bench run.

## Local project references

- `../../firmware/greenguard_current/GreenGuardRover/GreenGuardRover.ino` contains the DevKit pin assignments and start/stop logic.
- `../../firmware/greenguard_current/GreenGuardPath/GreenGuardPath.ino` contains the Waveshare UART pins and rate.
- `../../firmware/greenguard_current/README.md` documents the active wiring profile.
- `CURRENT_ORDER_SNAPSHOT_2026-11-15.md` records the current hardware selection.
- `PARTS.md` records the supplier motor voltage limit and outstanding external-harness checks.
