# GreenGuard for the Elegoo Neptune 3 Pro — review candidate

Nine distinct STL parts are in `parts/`, one of each. They preserve the R5 rover and printed mast at full scale. The R5 main chassis is now two keyed sections and its cover is two sections; the front rocker remains one piece, oriented diagonally. The assembled FreeCAD and STEP files also include labelled reference-only purchased parts and the phone proxy; do not print the combined assembly.

| Printed part | Exported print bounding box, mm |
|---|---|
| Rear chassis with alignment keys | 212.13 × 212.13 × 106 |
| Front chassis with key sockets | 213 × 166 × 107 |
| Rear cover | 145 × 160 × 8 |
| Front cover | 145 × 160 × 8 |
| Front rocker | 212.13 × 212.13 × 31 |
| Chassis mast-clamp jaw | 17.5 × 40 × 44 |
| Lower telescopic mast | 200 × 16 × 16 |
| Upper mast and phone carrier | 210 × 28 × 26.2 |
| Movable phone jaw | 16 × 28 × 5 |

Print at 100%, individually. Rear chassis and rocker are already oriented 45 degrees; do not rotate them back to axis alignment. They have limited bed margin: a large brim or supports outside the part may exceed the bed. A generic CuraEngine test, 225 × 225 × 280 mm, 0.4 mm nozzle, 0.2 mm layers, PETG-like settings, 4 walls, 30% grid, supports enabled and no brim, produced toolpaths for all nine parts and all recorded XY motion was within 0–225 mm. This is not a Neptune-specific printer profile or an actual print. Use the real Neptune 3 Pro profile and inspect supports, first-layer contact, bed margins, adhesion, hole quality and support removal in its slicer. A front section has small pivot-foot contacts and needs a stable support/adhesion plan. The test G-code was deliberately excluded and must never be used for printing.

## New chassis splice and load paths

The chassis split is at x = −65 mm, just behind the integral mast base. Two small integral printed tongues and matching pockets help align the floor sections. The joint also needs **two fabricated steel strips**, each **80 × 16 × 3 mm**, with **four 3.4 mm holes**. Hole centres are 10, 27, 53 and 70 mm from one end, on the width centreline. The drawing `steel_splice_drawing.svg` shows the dimensions. These strips are metal hardware, not extra printed parts. Do not substitute thin printed plates for the steel.

Place one strip beneath each side of the floor, spanning the split. Use eight M3 through-bolts total, washers on both sides and eight M3 lock nuts; M3 × 16–18 mm is a trial only, since actual screw heads, washers, stock thickness and thread engagement vary. Insert the screw heads from the bay side, with the nuts beneath the steel. Assemble the split chassis and strips **before installing the electronics and motors**. Simplified tool-shaft checks show some electronics obstruct access from above once fitted; hand, handle and actual fastener access have not been verified. The strip is centred across the joint with two bolts on each side. The locating tongues take alignment/contact loads, the steel plates bridge the seam, and the floor ends bear under compression. The joint still depends on the bolts and surrounding printed material for load transfer; no joint strength has been proven.

```mermaid
flowchart TD
 WL[Rear wheels and motors] -->|Four M3 bolts per bracket| RR[Rear chassis section]
 WF[Front wheels and motors] -->|Four M3 bolts per bracket| ROCK[One-piece front rocker]
 ROCK -->|M3 pivot, metal sleeve and spacers| FF[Front chassis section]
 RR <-->|Two integral keys, two 80 × 16 × 3 mm steel strips; 8 M3 bolts, washers and lock nuts| FF
 M[Phone and printed telescopic mast] -->|M3 height pin; 4 M3 clamp bolts| FF
 FF -->|4 M3 bolts and 2 metal backing strips| FOOT[Mast base reinforcement]
 RR -->|2 original M3 cover screws| CR[Rear cover]
 FF -->|2 original M3 cover screws| CR
 FF -->|4 original M3 cover screws| CF[Front cover]
```

Cover halves are individually held down by the existing roof fasteners and are not structural members. Their flush seam is not a waterproof seal. Each original cover screw remains necessary.

As an **illustrative screening estimate only**, assume a 3 kg robot and a 3 g single-wheel event (about 88 N). A rear load 35 mm from the seam gives roughly 3.1 N·m at that seam. If all that moment were carried by one 16 × 3 mm strip at a 3.4 mm hole, a simple net-section elastic bending calculation gives about 163 MPa; real load sharing, bending axis, local contacts, holes, fastener bearing and impact are more complex. This is not a material rating or proof and the actual mass, steel grade and forces are unknown. Twisting, bump impacts, vibration, printed layer separation and bolt loosening require physical testing. If the joint flexes, cracks or fails a realistic load test, use a stronger engineered metal bridge or revise the frame; more infill alone is not proof of strength.

## Mast and existing hardware

The mast uses three printed pieces: a 16 mm lower tube, a D-profile upper shaft with an integrated upright phone carrier, and one movable phone jaw. Its modelled range is about 65–90 mm phone width and three M3 height-pin positions. Use the shortest setting initially, with an M3 through-bolt, washers and a lock nut. The holder uses two M3 through-bolts with washers and lock nuts. See `MAST_BASELINE_README.md` for details; its OLD printer-size and old four-part chassis statements are superseded by this document. Fit, phone buttons/cameras, sliding clearance, bending and vibration remain physically untested. Keep the R5 metal backing strips under the mast foot and all original M3 fasteners.

Motor brackets and several electronics mounts still use assumed dimensions from R5. Simplified model checks cannot confirm their physical fit. Fit the chassis joint before installing electronics. Preserve one ultrasonic sensor per side, the switch opening, motor wire passages and front rocker.

## Quick joint test and checks

`optional_joint_test/` has two splice samples to check tongue fit and one bolt on each side, plus two short mast samples to check the D-profile slide and M3 height-pin fit; they are test pieces, not rover components or strength proof. The plate-hole pattern is provided as the metal drawing. Before depending on the structure, check the actual printed joint, bolt/nut engagement and tool access, then test the assembled bot under representative loads. Digital checks found nine single closed meshes, no modeled static intersections for the new pieces, clear nominal 3.1 mm bolt-shaft and 7 mm washer envelopes, and sampled straight tool obstruction by electronics. See the JSON reports for exact scope. Neither the chassis nor mast has been physically load tested.

`build_neptune.py` is the editable FreeCAD Python generator. It uses the R5-plus-mast baseline FCStd inside `baseline/`. Each physical component remains a separate printable STL. Source, reports and optional coupons are included; no scratch printer G-code is packaged.
