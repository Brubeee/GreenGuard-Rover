# Android rover app

The native wrapper runs local web assets inside Android WebView so the two roles can use the camera and the rover's Wi-Fi. The full build offers the operator notebook and a path role. The path-only build opens its camera workflow directly.

Build with Python, a local JDK, Android platform JAR and Android SDK build-tools. Run `python phone_app/android_rover/build_apk.py --help` for the required path arguments. Add `--path-only` for the forward-facing phone and use a fresh build directory for each variant. To add the optional crop classifier to a full local build, see the [model guide](../models/README.md).

Join the `GreenGuard-Rover` Wi-Fi network using the per-device password reported by the DevKit serial console at startup. The ESP32 serves its prototype controls on `http://192.168.4.1`. See the [current wiring guide](../../docs/hardware/WIRING.md) before powering the drive system.
