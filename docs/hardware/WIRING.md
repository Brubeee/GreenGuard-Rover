# Current GreenGuard wiring

Use this table for the December configuration. The [earlier wiring handoff](GreenGuard_Wiring_Handoff.md) has terminal orientations, the power layout, and Waveshare details. The [illustrated guide](GreenGuard_Electronics_One_Part_Per_Page.pdf) shows chassis placement and assembly. Its camera page shows the Waveshare arrangement. See [parts and quantities](PARTS.md) for component status.

## ESP32 DevKit signals

| Device | Device terminal to DevKit signal |
| --- | --- |
| SmartElex 10D left channel | S1/PWM1 → GPIO25, D1/DIR1 → GPIO26 |
| SmartElex 10D right channel | S2/PWM2 → GPIO27, D2/DIR2 → GPIO14 |
| Left HC-SR04 | TRIG → GPIO32, ECHO → GPIO33 via its own divider |
| Right HC-SR04 | TRIG → GPIO18, ECHO → GPIO19 via its own divider |
| SmartElex NEO-M9N | GPS TX → GPIO16, GPS RX ← GPIO17. 3.3 V and common GND |
| Waveshare ESP32-S3/OV5640 | U0TXD/GPIO43 → GPIO21, U0RXD/GPIO44 ← GPIO22. Common GND and regulated 5 V via the camera's documented USB-C input |
| Black AI-Thinker ESP32-CAM option | Camera IO13 TX → GPIO21 RX, common GND and regulated 5 V at camera 5V. Leave DevKit GPIO22 open for one-way guidance and keep the camera SD slot empty |
| MPU6050 wiring reported by user | SDA → GPIO23, SCL → GPIO13, VCC → 3V3, GND → common ground. Rover firmware currently ignores the IMU |

Each HC-SR04 needs 5 V power and its own ECHO divider. In the preferred handoff divider, use 1.5 kΩ from ECHO to the GPIO node and 2.2 kΩ from that node to ground. The phone-path mode sends guidance over Wi-Fi instead of this camera UART. Treat the two camera-board wiring rows as alternatives.

## Power and motor harness

Battery positive goes through the main fuse and rocker before the two parallel feeds. Feed the 10D's VIN/GND from the motor branch, and feed the 5 V buck from the logic branch. Join the returns and the 10D signal ground. The logic buck supplies the ESP32s and sonars, with the GPS on 3.3 V. On the 10D, set the 3.3 V input shunts and configure mode 1–4 OFF/OFF/ON/ON for PWM Linear Independent with power disconnected. The left pair of motors connects in parallel to M1A/M1B and the right pair to M2A/M2B. Check the physical switch beside the driver PWR LED.

A fully charged 3S pack reaches 12.6 V. Keep the motor feed disconnected until it is limited to the verified 12 V motor maximum. DC interruption and switching ratings for the fuse and rocker remain open. Verify the branch voltage, wheel directions and stop behavior with the wheels clear before an operating test.

## December integration

The Android path phone estimates row guidance locally. The operator phone runs the notebook and controls the ESP32 over its local Wi-Fi. The DevKit code starts stopped and requires fresh guidance for the assisted row path. The separate browser-based hold-to-drive mode and the short bench motor-pulse interface use the same board and power wiring.

Previous checks recorded working sonar status and a driver that worked after a brief startup ERR flash. The black camera firmware built in isolation. Live camera guidance, IMU readings, and a complete two-phone run on the assembled rover still need verification. See the [Android build and setup notes](../../phone_app/android_rover/README.md).
