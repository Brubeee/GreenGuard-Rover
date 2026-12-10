# GreenGuard Waveshare and BLE setup

See the [December wiring and software notes](../../docs/hardware/WIRING.md) for the AI-Thinker option and Android Wi-Fi modes.

This folder is the current source set for the ordered hardware in [November order snapshot](../../docs/hardware/CURRENT_ORDER_SNAPSHOT_2026-11-15.md). It does not replace the older DRV8833/XIAO firmware or historical experiments; those are retained in their existing folders.

## What each program does

| Part | Code | Job |
| --- | --- | --- |
| Waveshare ESP32-S3 camera board | `GreenGuardPath/GreenGuardPath.ino` | Reads the OV5640 camera, estimates the row corridor from green pixels, and sends steering, confidence and plant-visibility readings to the NodeMCU over UART. |
| Shared camera-to-rover messages | `common/guidance_wire.h` | Checksummed message format and replay protection shared by the two boards. |
| NodeMCU ESP32 | `GreenGuardRover/GreenGuardRover.ino` | Reads camera guidance, the two HC-SR04 sensors and GPS; controls the SmartElex 10D; exposes Start/Stop and status to the phone over Bluetooth. |
| Phone app | `../../phone_app/rover-control.mjs` and `../../phone_app/app.js` | Lets the farmer connect, start/stop, see GPS and sonar status, select a field, and classify a photo with the selected crop. |

The phone’s selected crop filters the results from the supplied `best.pt` whole-photo classifier. The phone also supports a farmer-confirmed count of visible plants in an observation photo. The [phone app guide](../../phone_app/README.md) covers both workflows. MPU6050 code is intentionally excluded.

The path-camera setup initializes I2C and enables the Waveshare board’s I/O-expander output 6 before starting the OV5640. Camera pixels are decoded as big-endian RGB565, matching the ESP32 camera driver’s default frame-buffer byte order. If camera power or initialization fails, this board sends no fresh guidance and the rover remains stopped.

## Wiring

All GPIO numbers below refer to the labels on the boards. Join all grounds together. Do not connect the battery voltage to an ESP32 GPIO or the camera board.

### NodeMCU to SmartElex 10D control header

| NodeMCU | SmartElex 10D |
| --- | --- |
| GPIO25 | PWM1 / S1 |
| GPIO26 | DIR1 |
| GPIO27 | PWM2 / S2 |
| GPIO14 | DIR2 |
| GND | signal GND |

Set the 10D to **PWM linear independent** mode using its mode switches: SW1=0, SW2=0, SW3=1, SW4=1. Install the 3.3 V logic-select jumpers. Set switches and jumpers with motor power disconnected. Channel 1 drives the two left motors in parallel; channel 2 drives the two right motors in parallel. The motors connect to the 10D output terminals, never to the NodeMCU or carrier PCB. In this mode, the manual gives an 8–94% PWM input range for 8–100% motor speed; the code maps speed requests through that range.

### NodeMCU to the camera board

| NodeMCU | Waveshare camera board |
| --- | --- |
| GPIO21 (UART1 RX) | GPIO43 / U0TXD |
| GPIO22 (UART1 TX) | GPIO44 / U0RXD |
| GND | GND |

The two signal wires cross TX-to-RX. The camera board’s SD card is unused because GPIO43/44 are shared with its UART header. Set **USB CDC On Boot = Enabled** so the camera sketch’s `Serial` diagnostics use native USB and do not contend with `Serial1` on GPIO43/44. Power the camera board from regulated 5 V during rover operation.

### Two HC-SR04 side sensors

| Sensor | TRIG | ECHO through divider |
| --- | --- | --- |
| Left | NodeMCU GPIO32 | NodeMCU GPIO33 |
| Right | NodeMCU GPIO18 | NodeMCU GPIO19 |

Each HC-SR04 is powered from 5 V and ground. Its ECHO output is 5 V, so protect each ESP32 input with two resistors:

```text
HC-SR04 ECHO ---- 1 kΩ ----+---- NodeMCU ECHO GPIO
                           |
                          2 kΩ
                           |
                          GND
```

Repeat that divider for the other sensor. This brings the ESP32 input to about 3.3 V. Do not connect ECHO directly to GPIO33 or GPIO19.

### SmartElex NEO-M9N GPS

Use the labels on the ordered SmartElex breakout and its supplied four-wire cable:

| GPS label | NodeMCU |
| --- | --- |
| TX | GPIO16 (UART2 RX) |
| RX | GPIO17 (UART2 TX) |
| GND | GND |
| VCC | 3.3 V supply |

Attach the supplied antenna to the SMA connector and place it outside the covered electronics space with a clear view of the sky. The NEO-M9N serial stream is read at 9600 baud. A GPS fix can take time outdoors. The rover marks a fix valid only while a checksummed NMEA fix has arrived within the last 5 seconds; an old location is not presented as current after GPS updates stop.

### Power

- Feed the NodeMCU and HC-SR04s from the listed regulated 5 V buck. Feed the Waveshare board through its USB-C input from regulated 5 V.
- Keep motor power on the SmartElex 10D motor-supply terminals. Do not power motors from the 5 V logic supply.
- The selected battery is a 3S pack that reaches 12.6 V when fully charged, while the JGB37-520 listing gives 12 V as the motor maximum. Before powering the motors, provide a motor branch limited to no more than 12 V (the proposed approximately 11.5 V buck is an external harness part), or obtain written confirmation from Robu that 12.6 V is allowed. The 10D’s own 7–22 V input range does not change the motor’s limit.
- The rocker switch is the physical power switch. The phone Stop button is a software command and is not an emergency disconnect.

## What the row program does

1. The phone must be connected, a field selected, and confident fresh camera guidance plus fresh readings from both ultrasonic sensors received before **Start row** becomes available. The rover starts stopped after reset.
2. The camera estimates the open lane from plant-green pixels. The NodeMCU adjusts the left and right drive speeds using that steering estimate.
3. A missing return from either side sensor together with a long camera view with almost no green starts a slow end-gap crawl. After an estimated 1.5 m, the rover stops briefly while continuing to refresh its safety inputs, then makes the return pass in reverse so the phone stays on the same side of the plants.
4. After the second long gap, the rover stops and reports **Row complete**. Move it to the next row yourself and press **Start row** again.
5. Press **Stop rover** at any time. A queued Stop always takes priority over a queued Start. The firmware also stops on a dropped Bluetooth connection, stale camera messages, stale ultrasonic readings, or invalid camera guidance.

A **Stopped for safety** state is latched. The phone disables **Start row** in that state. Find and correct the cause, switch rover power off and back on to clear the latch, reconnect, and confirm fresh sensor readings before starting again. Reconnecting Bluetooth alone does not clear a latched fault.

The gap distance is an estimate from motor command, 107 RPM gearing and 60 mm wheels because the current parts list has no wheel encoders. Real travel speed depends on load, soil, battery voltage and motor variation. The first physical run must be supervised; adjust `kNominalFullSpeedMps`, steering gain and thresholds only after observing measured behavior.

This version does not autonomously find the next row or make a headland turn. It automates the forward and reverse pass within the current row and leaves row-to-row repositioning to the operator. The GPS is for coarse location/status, not exact plant-level mapping.

## Phone app

Open `/phone_app/` from an HTTPS address in Chrome on the OPPO Android phone. Web Bluetooth does not work from an ordinary insecure LAN page. Connect to **GreenGuard Rover**. The field must be selected before **Start row** is enabled. A BLE disconnection commands the NodeMCU to stop.

The NodeMCU and phone app must use the matching current code. In the 16-byte BLE status packet, byte 1 bit 3 means both ultrasonic readings are fresh and camera guidance is fresh and confident enough to begin. The phone keeps **Start row** disabled until it receives that readiness flag.

The app stores field notes locally in the browser. A separately supplied local ONNX conversion of `best.pt` provides possible matches for the farmer’s selected crop. The app can read the photo result and confirmed photo count aloud using an installed phone voice.

## Uploading the code

Use a current Arduino IDE with Espressif's ESP32 boards package 3.x.

### NodeMCU

1. Open `GreenGuardRover/GreenGuardRover.ino`.
2. Select **ESP32 Dev Module** (the classic ESP32 board), choose its USB port and upload.
3. Open Serial Monitor at 115200 baud for startup messages.

### Waveshare camera board

1. Open `GreenGuardPath/GreenGuardPath.ino`.
2. Select **ESP32S3 Dev Module**, enable **USB CDC On Boot**, set **USB Mode = Hardware CDC and JTAG**, enable OPI PSRAM, and use a partition scheme with at least 3 MB for the application.
3. Upload through USB-C. The `guidance_wire.h` file beside this sketch makes it independently compilable. The NodeMCU sketch has the same local header; `common/guidance_wire.h` is the canonical copy in this project.
4. Open Serial Monitor at 115200 baud. It should print camera status and guidance values.

Flash both boards, power them from regulated 5 V, and verify camera-to-NodeMCU UART messages before connecting motor power. Then raise the rover so the wheels are clear of the ground and verify direction, Stop, and the BLE-loss stop before any floor run. Hardware commissioning is still required; this source has not been uploaded to the purchased boards in this turn.

## Reference material

- Waveshare board specifications and code resources: [ESP32-S3-CAM-OVxxxx docs](https://docs.waveshare.com/ESP32-S3-CAM-OVxxxx), [official board support header](https://github.com/waveshareteam/Waveshare-ESP32-components/blob/master/bsp/esp32_s3_cam_ovxxxx/include/bsp/esp32_s3_cam_ovxxxx.h), [official schematic](https://files.waveshare.com/wiki/ESP32-S3-CAM-OVxxxx/ESP32-S3-CAM-OVxxxx_Rev1.1.pdf).
- Camera initialization reference: [official Waveshare Arduino camera example](https://github.com/waveshareteam/ESP32-S3-CAM-OVxxxx/blob/main/examples/Arduino-v3.2.0/examples/02_CameraWebServer/02_CameraWebServer.ino). Espressif describes RGB565 frame buffers and their default big-endian byte order in its [camera conversion header](https://github.com/espressif/esp32-camera/blob/master/conversions/include/img_converters.h).
- Waveshare's [UART tutorial](https://docs.waveshare.com/ESP32-Arduino-Tutorials/UART-Communication) explains how `Serial` moves to native USB with USB CDC enabled, keeping debug output separate from the camera-to-NodeMCU UART.
- SmartElex 10D input mode and wiring: [Robu 10D manual](https://robu.in/wp-content/uploads/2023/09/10D_MotorDriver_RP_Manual.pdf).
- Selected GPS breakout: [Robu SmartElex NEO-M9N document](https://robu.in/wp-content/uploads/2024/10/SmartElex-GPS-Breakout-%E2%80%93-NEO-M9N-SMA.pdf).
