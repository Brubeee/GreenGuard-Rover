# GreenGuard JGB37-520 motor bracket

Use `GreenGuard_JGB37-520_Motor_Bracket.stl` in millimetres. The same part fits the four motor positions in the Neptune 3 Pro chassis CAD. Print one for a fit check, then make three more from the same STL. Use the STEP file to edit the geometry.

Keep the side-down orientation in the STL so the layers run across the bend. Start with PETG, 0.20 mm layers, five walls and support in the horizontal openings. Remove the support from the shaft opening and all screw seats before assembly.

- The chassis flange uses four Ø3.5 mm clearance holes on 28 × 24 mm centres.
- The motor face uses six Ø3.5 mm clearance holes on a Ø31 mm circle and a Ø13.5 mm collar opening offset by 7 mm. Fit the motor with its shaft offset down. The six recesses suit low-profile M3 heads up to Ø6.2 mm and 2.1 mm high. Check thread depth on the actual gearbox to select screw length.
- Check that the bracket seats flat, the gearbox collar clears the opening, the screw heads sit flush or below the wheel-facing surface, and the wheel spins freely with the hub fully engaged. The modeled collar-to-wheel gap is 0.35 mm. Check static load and flex before driving the rover.

The exported STL is a single closed mesh and passed a CuraEngine test slice. FreeCAD checks against the Neptune chassis found no bracket interference in any of the four positions or at sampled front-rocker angles from −4° to +4°. Physical fit and load capacity are unverified.

[JGB37-520 family dimension drawing](https://media.digikey.com/pdf/Data%20Sheets/Seeed%20Technology/108990017_Web.pdf)
