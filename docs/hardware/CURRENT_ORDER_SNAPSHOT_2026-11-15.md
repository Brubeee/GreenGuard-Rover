# GreenGuard order snapshot — 15 November 2026

This is the current configuration reference for chassis, PCB, and wiring work. It records the latest Robu cart capture and the user's subsequent confirmation that the parts were ordered. The PDF is a cart screenshot, not an order receipt; use the supplier invoice for exact payment/shipping status.

Source capture: `C:/Users/manan/Downloads/screencapture-robu-in-cart-2026-11-15-02_31_31.pdf`.

## Current cart items

| Item | Qty. | Cart line total (₹) | Current mechanical/electrical identity |
|---|---:|---:|---|
| [SmartElex 10D dual-channel motor driver](https://robu.in/product/smartelex-10d-smart-motor-driver-by-raspberry-pi/) | 1 | 1,459.00 | Robu 10D board; motors connect to its output terminals, not the logic carrier PCB |
| [SmartElex NEO-M9N GPS breakout, SMA](https://robu.in/product/smartelex-gps-breakout-neo-m9n-sma/) | 1 | 2,199.00 | GPS breakout; separate patch antenna is listed below |
| [SmartElex 5 V / 5 A TPS565201 buck module](https://robu.in/product/smartelex-tps565201ddcr-buck-module-5v-5a/) | 1 | 249.00 | Logic/sensor supply module |
| [5×20 mm 10 A 250 V AC glass fuses](https://robu.in/product/520mm-250v-10a-glass-tube-fuse-pack-of-10/) | 2 | 18.00 | AC listing does not establish a DC interruption rating |
| [Black BLX-A 5×20 mm fuse holder](https://robu.in/product/black-10a-250v-520mm-fuse-holder/) | 1 | 32.00 | Exact body/mounting drawing not confirmed |
| 3S 20 A 18650 protection board | 1 | 49.00 | Fit and cell-pack wiring still require review |
| [KF301 2-pin 5.08 mm terminal blocks](https://robu.in/product/kf301-2-pin-5-08mm-pitch-plug-in-screw-terminal-block-connector-pack-of-5/) | 10 | 70.00 | PCB or harness terminals; not ten motor-output terminals |
| SPST rocker switch | 1 | 12.00 | User-selected on/off switch; it is not a latching emergency stop |
| [100 µF, 25 V capacitors](https://robu.in/product/100uf-25v-electrolytic-capacitor-pack-of-10/) | 6 | 11.16 | Cart quantity retained for minimum-order pricing; not a chassis interface |
| 100 mm nylon cable ties | 1 pack | 30.00 | May be used for battery tie-down after checking the fit |
| [Pro-Range NMC 11.1 V 4400 mAh 2C 3S2P Li-ion pack](https://robu.in/product/pro-range-inr-18650-11-1v-4400mah-2c-3s2p-li-ion-battery-pack-with-dc-jack-female-and-nylon-t/), DC jack female and Amass Nylon-T discharge connector | 1 | 1,629.00 | Actual pack size and connector lead direction are not published in the cart capture |
| [JGB37-520 12 V 107 RPM geared motors](https://robu.in/product/jgb37-520-dc12v-107rpm-min-miniature-forward-and-reverse-brushed-dc-speed-reducer-motor/) | 4 | 1,944.00 | Robu listing; 6 mm D shaft. Use adjustable mounts until the physical motor case and hole pattern are confirmed |
| [Waveshare ESP32-S3 AIoT Camera Dev Board with OV5640](https://docs.waveshare.com/ESP32-S3-CAM-OVxxxx) | 1 | 2,439.00 | Robu SKU R265876; replaces the unavailable XIAO ESP32-S3 Sense |
| 3M GPS antenna, SMA male | 1 | 289.00 | Separate antenna for the GPS breakout |
| **Cart total** |  | **10,430.16** | Before checkout shipping/any later added items |

## Reused hardware and user confirmations

- Existing NodeMCU ESP32 is the main motion controller.
- Existing wheels: 60 mm outside diameter and D-shaped hub; the user estimated the hub/bore at about 6 mm. Wheel width, hub engagement depth, and offset remain unknown.
- Two HC-SR04 ultrasonic sensors and the tiny MPU6050 breakout are reused.
- OPPO F31 5G is the phone camera; target phone-camera lens height is about 20–40 cm.
- User says the NRL kit charger works and will be reused.
- 3D printing is free; aluminum extrusion is skipped.

## Superseded selections and files

- XIAO ESP32-S3 Sense is unavailable in the required time; the Waveshare ESP32-S3/OV5640 board is the selected replacement.
- 7Semi NEO-M9N is superseded by the SmartElex NEO-M9N SMA breakout and the separate 3M SMA antenna.
- The prior 3S 2200 mAh LiPo entry is superseded by the 3S2P 4400 mAh Li-ion pack in the latest cart.
- PCB candidate v19 still has XIAO and 7Semi-labelled connectors. **Do not treat it as the final PCB for this ordered configuration.** Its 100 × 100 mm outline and 90 × 90 mm mounting-hole pattern are used only as a provisional mechanical envelope until a compatible PCB revision is made.
- `CURRENT_PROJECT_BUDGET.md` and the 8 November sections of `CURRENT_HARDWARE_DECISIONS.md` are historical budget/design snapshots. See [current parts](PARTS.md) for the December configuration.
- M3 fastener packs do not appear in the 15 November cart capture. The final chassis needs a defined way to fasten the motor clamps, mast braces, and carrier board; confirm existing hardware or add it before releasing the print files.
