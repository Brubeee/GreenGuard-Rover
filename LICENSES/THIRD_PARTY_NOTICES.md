# Third-party dependency and license notes

The R2 entries below are historical. This snapshot includes the ONNX Runtime Web vendor files and their upstream notice. The classifier weights are separate. Arduino, PlatformIO, JDK, Android SDK and FreeCAD are build tools supplied separately.

This inventory describes dependencies declared or required by the explicit GreenGuard OSHWA R2 source allowlist as of 2026-10-17. It is a source-package dependency notice, not a complete binary SBOM or a legal compatibility opinion. The archive contains GreenGuard source, CAD exports, and documentation; it does not contain the Python wheels, Node.js runtime, Arduino CLI/core/toolchain packages, or FreeCAD installation listed below.

## Python row-vision and tests

The two row-vision requirement files are alternatives: `requirements-rowvision.txt` selects the desktop OpenCV wheel, while `requirements-rowvision-linux.txt` selects its headless variant. `requirements-test.txt` supplies pytest. These files pin direct packages only.

| Dependency | Declared version and use | Verified license and source |
|---|---|---|
| NumPy | `numpy==2.2.6`; row-estimator array operations. | BSD license in the versioned [PyPI release metadata](https://pypi.org/project/numpy/2.2.6/). |
| OpenCV Python package | `opencv-python==5.0.0.93` or `opencv-python-headless==5.0.0.93`; camera/frame processing. | The wrapper scripts are MIT and OpenCV is Apache-2.0. Upstream states that wheels include FFmpeg under LGPL-2.1; non-headless Linux wheels also include Qt 5 under LGPL-3.0. The headless build disables GUI dependencies. Upstream points to its `LICENSE-3RD-PARTY.txt` for other bundled binary notices: [desktop package](https://pypi.org/project/opencv-python/5.0.0.93/), [headless package](https://pypi.org/project/opencv-python-headless/5.0.0.93/). |
| pySerial | `pyserial==3.5`; optional serial output from the host replay CLI. | BSD-3-Clause, identified in the [upstream v3.5 license](https://github.com/pyserial/pyserial/blob/v3.5/LICENSE.txt). |
| pytest | `pytest==9.1.1`; development and extracted-package tests only. | MIT, identified by the [upstream pytest project](https://github.com/pytest-dev/pytest) and its versioned [9.1.1 license](https://github.com/pytest-dev/pytest/blob/9.1.1/LICENSE). |
| Python interpreter | Python 3 is used by the host tools, package checks, and local PWA static-server instructions; NumPy 2.2.6 declares Python 3.10 or newer. No exact interpreter version is pinned. | Python is PSF-licensed; see the [Python license history](https://docs.python.org/3/license.html). The interpreter is external and is not included in the archive. |

No selected platform wheel was inventoried as a distributed binary. The exact OpenCV and NumPy wheel files and their platform-specific bundled components therefore remain unresolved for any later binary redistribution. Pytest's transitive test dependencies are not locked by `requirements-test.txt`; their installed versions and notices are not part of this inventory.

## Firmware and CAD build tools

| Dependency | Verified version and use | Verified license and source |
|---|---|---|
| Espressif Arduino-ESP32 core | `esp32:esp32@3.3.12`; external firmware compile platform, including core APIs and its optional BLE library. | Core package metadata states LGPL-2.1-or-later in the [3.3.12 package manifest](https://github.com/espressif/arduino-esp32/blob/3.3.12/package.json). The locally installed 3.3.12 `libraries/BLE/LICENSE` states Apache-2.0; corresponding [upstream BLE source](https://github.com/espressif/arduino-esp32/tree/3.3.12/libraries/BLE). |
| Arduino CLI | `1.5.1` in the local compile environment; external firmware build tool. | The locally installed CLI `LICENSE.txt` is GNU GPL-3.0. The [upstream v1.5.1 release](https://github.com/arduino/arduino-cli/releases/tag/v1.5.1) is the version reference. No CLI binary is included. |
| FreeCAD | The package build guide requires FreeCAD 1.1 and its Python modules to regenerate and validate CAD; exact build is not pinned. | LGPL-2.1-or-later for FreeCAD application source, per the [upstream license](https://github.com/FreeCAD/FreeCAD/blob/main/LICENSE). FreeCAD is external and not included. |

The firmware source does not package separate Arduino libraries: `Wire`, watchdog, and FreeRTOS interfaces come from the selected core/platform. The core toolchain includes further bundled components with their own terms. A complete core/ESP-IDF/toolchain component notice inventory and exact installed package hashes have not been established. The FreeCAD installer may also bundle separately licensed libraries; its exact build and component notices have not been inventoried.

## Browser application

The phone PWA vendors `onnxruntime-web@1.31.1` and its matching WebAssembly runtime under `phone_app/vendor/onnxruntime-web/`; the package declares MIT and the vendored [license notice](../phone_app/vendor/onnxruntime-web/LICENSE) is included. The optional ONNX classifier is a conversion of the user-provided `best.pt`; embedded checkpoint metadata declares AGPL-3.0, while its training-data provenance remains unresolved. The ONNX model is not covered by GreenGuard's MIT license and must not be treated as cleared for redistribution or public deployment. See [model metadata](../phone_app/models/metadata.json). Node.js 18 or newer is documented for development tools and is not included. Browser and operating-system versions are not pinned.

## Excluded software and unresolved inventory

This repository includes classifier metadata. The checkpoint, ONNX conversion and training dataset are omitted. The conversion was created with Ultralytics, PyTorch, and ONNX in a local development environment; those export-time packages are not runtime dependencies. The checkpoint's embedded license string and unresolved training-data provenance require separate review before any public release. The allowlist also does not include an exact UNO Q operating-system image or an exact phone/browser target.
