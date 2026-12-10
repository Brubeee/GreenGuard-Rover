# R5 with printed telescopic mast — review candidate

This package contains seven separate STL files, one of each: the four unchanged R5 rover parts and three new mast parts. No chassis or cover split has been made. The assembly FCStd and STEP include labeled purchased-hardware and phone proxies: they are for assembly inspection, not printing as a combined object. The assumed phone proxy is 158 x 75 x 12 mm; real phone dimensions, buttons, camera and clamp grip have not been confirmed.

**Printer constraint:** The Elegoo Neptune 3 Pro build volume is 225 x 225 x 280 mm. The R5 chassis (293 x 240 x 107 mm) and cover (290 x 160 x 8 mm) exceed the bed in the supplied orientations. Do not scale the files; the requested R5 parts remain unsplit. The rocker (60 x 240 x 31 mm) has an approximately 212.1 x 212.1 mm footprint at 45 degrees, before brim or slicer margins. The three mast parts have exported bounding sizes 200 x 16 x 16 mm, 210 x 28 x 26.2 mm, and 16 x 28 x 5 mm; check supports and margins in the actual slicer.

## New parts

1. Printed_Mast_Lower_16mm.stl: 200 mm long, 16 mm OD with solid 55 mm clamping section. The printed shaft is gripped by the R5 removable jaw. Above that is a D-shaped bore and one cross-hole for the height-lock bolt.
2. Printed_Mast_Upper_And_Phone_Carrier.stl: D-shaped shaft, three cross-holes at 20 mm intervals, and an integrated upright carrier facing forward. The holder has an integral lower lip and two slots.
3. Printed_Phone_Adjustable_Jaw.stl: one full-width movable upper jaw. Its nominal adjustable phone-width range is approximately 65 to 90 mm; lip depth is 16 mm, intended for a phone thickness up to about 12 mm with padding and adjustment space. Actual fit and camera clearance have not been verified. Phone is in landscape orientation.

The lower and upper shaft nominal circular diameters are 11.0 and 10.4 mm, with matched flats and 0.3 mm nominal flat clearance. Actual printed fit and clean removal of internal supports are unknown. The three modeled pin positions give approximately 102, 82 and 62 mm overlap. Use only aligned pin holes, retain the bolt with a lock nut, and start at the shortest setting. This does not guarantee wobble-free operation or safety under impacts.

## Mast assembly and fasteners

- Clamp the solid base of the lower mast in the R5 chassis socket using the existing removable jaw and its four M3 bolts, washers and captive/lock nuts. Keep the R5 steel backing strips under the mast foot; see the baseline R5 assembly instructions. Do not overtighten or crush plastic.
- Slide the upper shaft into the D bore. Align one of its three holes with the lower tube hole and fit one M3 through-bolt, two washers and an M3 lock nut (M3 x 25 mm is a trial; confirm usable thread engagement). A bolted joint may loosen; no strength or vibration rating is established.
- Place the full-width jaw over the carrier slots. Fit two M3 through-bolts with washers and lock nuts through the jaw and slots, using trial M3 x 30 mm lengths. Their actual head and nut clearance and thread engagement must be checked. Position the phone on the lower lip, slide the jaw to grip its other edge and tighten both bolts. Use thin nonadhesive cushioning; avoid pressing the display, buttons or camera. Check clearance of the rear camera for the actual phone.
- The lid opening passes around the lower mast, but the integrated phone holder will not pass through the opening. To remove the lid, first take the entire mast assembly out of its chassis clamp, or remove the upper shaft by releasing its height bolt, then lift the cover over the lower mast. Actual hand access and cable routing are not modeled.

## Orientation and cautions

The shafts are exported lying lengthwise on the bed to orient layers along their length. The lower tube's D-shaped bore and horizontal bolt holes may need carefully removable supports and post-processing; a brim and suitable support may be needed. The upper carrier has overhangs. The jaw is oriented on its broad face. PETG, 0.2 mm layers, 4–5 or more walls and good layer bonding are starting settings, not proven strength; use supplier-appropriate support and infill. The part must be able to grip, support and retain the actual phone during bumps; a physical fit and load/vibration test is required before relying on it. If the joint or phone holder flexes or cracks, reinforce with metal or redesign it.

Digital checks found all seven STLs closed and single-component. The three pin positions and jaw-bolt shafts were checked against simplified nominal geometry; a simplified phone did not intersect the holder. This does not verify bolt heads, screw lengths, all mechanical clearances, real camera view, strength, fatigue, tipping or service access. Previous R5 hardware interfaces (motor bracket, electronics, switch and others) remain provisional. This is a review candidate, not a certified or physically tested final rover.

The CAD source is build_printed_mast.py; it uses the R5 baseline assembly and four baseline STLs included in baseline/ and FreeCAD 1.1 Python. verification_report.json and mast_digital_report.json record scoped checks. The previous R5 assembly notes are included for the unchanged chassis and must be read with the mast purchasing instructions superseded by this document.
