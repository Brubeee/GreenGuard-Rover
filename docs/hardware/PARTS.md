# Current GreenGuard parts

Quantities reflect the design and the [November order snapshot](CURRENT_ORDER_SNAPSHOT_2026-11-15.md), with December integration additions. Check physical dimensions against your parts.

| Qty | Part | Role and status |
| --- | --- | --- |
| 1 | Classic ESP32 DevKit / NodeMCU ESP-32S, ESP32-D0WD-V3, 4 MB | Motor control, sensors, BLE and local Wi-Fi |
| 1 | SmartElex 10D dual-channel driver, PWM/RC version | Drives two parallel motors per side |
| 4 | JGB37-520, 12 V / 107 RPM, Robu SKU 1770444 | Rear pair and front rocker pair. Listed 6 mm D-shaft, 12 V maximum, supplier-reported 1.2 A stall per motor |
| 4 | Existing 60 mm wheels with D-shaped hubs | Check actual bore, engagement and wheel clearance |
| 2 | HC-SR04 | Side-facing range sensors |
| 2 sets | 1.5 kΩ and 2.2 kΩ resistors | One ECHO divider per sonar. See the wiring handoff for the bench-only resistor pairing |
| 1 + 1 | SmartElex NEO-M9N SMA breakout and SMA antenna | 3.3 V UART wiring. Coarse GPS location |
| 1 | Waveshare ESP32-S3-CAM with OV5640 | Original external path camera, documented reference |
| 1 optional | AI-Thinker ESP32-CAM | Alternative external path camera. Firmware built, live link remains unverified |
| 1 | MPU6050 breakout | User-reported I²C wiring. Firmware integration remains open |
| 1 | SmartElex TPS565201-based 5 V buck module | Logic and sonar supply |
| 1 | Pro-Range 3S2P 4400 mAh Li-ion pack, 11.1 V nominal | Full charge 12.6 V. Identify the Amass Nylon-T discharge connector and verify the motor branch voltage |
| 1 each | Main fuse, BLX-A fuse holder, and SPST rocker | Existing hardware references. DC ratings remain unverified |
| 1 or 2 | Android phones | Existing OPPO F31 5G for operator/notebook. Separate forward-facing phone for Wi-Fi path guidance when using two-phone mode |
| 1 set | Current split chassis, rocker, cover and mast | [17 STL files and an assembly list](../../cad/print-ready/PARTS_AND_ASSEMBLY.txt). Print 18 pieces including both keys |
| 4 | JGB37-520 saddle brackets | [Same STL for all four positions](../../cad/jgb37-520-bracket/README.md). Check fit first |
| 2 + 1 set | Steel splice strips and M3 mechanical hardware | Two 80 × 16 × 3 mm strips for the Neptune baseline. See the [strip drawing](../../cad/neptune-assembly/steel_splice_drawing.svg) and the [split-kit joint hardware list](../../cad/print-ready/PARTS_AND_ASSEMBLY.txt) |

The November snapshot records auxiliary cart components, including KF301 terminals, capacitors, tie-downs and the 3S protection board. The v19 carrier PCB remains a mechanical reference and its connector mapping predates the ordered hardware.
