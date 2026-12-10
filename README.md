# GreenGuard Rover

GreenGuard is an ESP32 farm-scouting rover. This December 2026 snapshot collects the latest available mechanical files, rover and camera firmware, Android and browser applications, and the current wiring and parts references.

| Area | Start here |
| --- | --- |
| Printing | [17-part Neptune 3 Pro print set](cad/print-ready/PARTS_AND_ASSEMBLY.txt), [editable FreeCAD assembly and nine-part baseline](cad/neptune-assembly/READ_FIRST.md), [JGB37-520 motor bracket](cad/jgb37-520-bracket/README.md) |
| Electronics | [Current wiring](docs/hardware/WIRING.md), [parts and quantities](docs/hardware/PARTS.md), [illustrated electronics guide](docs/hardware/GreenGuard_Electronics_One_Part_Per_Page.pdf) |
| Rover code | [ESP32 DevKit and Waveshare firmware](firmware/greenguard_current), [AI-Thinker camera variant](firmware/greenguard_current/GreenGuardPathAiThinker) |
| Phone and desktop | [Browser app](phone_app/README.md), [Android roles and build](phone_app/android_rover/README.md), [desktop notebook](software/README.md) |
| ML and vision | [Model metadata and local setup](phone_app/models/README.md), [plant-counting research](phone_app/PLANT_COUNTING_MODEL_REVIEW.md) |

The 17-part STL kit is the newer print preparation, with 18 prints because the alignment key is used twice. The editable assembly represents the earlier nine-part design. The separate motor bracket has a STEP model and STL. Check the motor, mount, and phone fit before relying on the assembly. The wiring notes record the remaining motor-voltage and protection checks and distinguish bench evidence from a complete rover run.

The notebook, reviewable green-region count suggestions, and green-row path guidance are included. Crop classification requires the separately supplied weights documented in the model guide.

The [earlier R2 source release](https://github.com/Brubeee/GreenGuard-Farm-Scout/releases/tag/v2.0.0-rc.3) has its own design and evidence. See [license scope](LICENSES/LICENSE_SCOPE.md) and [file manifest](MANIFEST.json) for this snapshot.

Run the included source tests with Node.js 18+ and Python:

```powershell
node --test phone_app/tests/*.test.mjs
python -m pip install -r requirements-test.txt
python -m pytest software/tests -q
```
