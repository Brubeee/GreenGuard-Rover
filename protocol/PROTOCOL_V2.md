# GreenGuard local message protocol, version 2

Version 2 is the current strict JSON-Line message format used by the host-side control reference. The shared acceptance fixtures are in [`fixtures/v2.json`](fixtures/v2.json); Python and browser-compatible JavaScript parsers must accept every `valid` message and reject every `invalid` message there.

Each line is one UTF-8 JSON object with exactly these envelope keys:

```json
{"v":2,"type":"heartbeat","source":"uno_q","session":"boot-1","seq":1,"sent_uptime_ms":20,"payload":{}}
```

The supported message types are `hello`, `heartbeat`, `row_hint`, `row_unavailable`, `capture_request`, `capture_result`, and `image_analysis`. The implementation in `source/greenguard_control/protocol.py` is the normative payload validator. Unknown envelope or payload keys are rejected. The maximum encoded line length is 4,096 bytes. Integers are bounded to their documented unsigned widths; finite numeric fields and their ranges are checked. Capture success requires an opaque `photo_id` that identifies a photo already saved by the sender. Image suggestions are whole-image label/score pairs; boxes are not part of v2.

`source` is a message label supplied by its sender. A value such as `uno_q` or `esp32` does not authenticate a device or authorize motion. Authentication and a deployed device identity protocol are not implemented here.

The experimental row-vision CLI can optionally write one compact v2 JSONL line for each result to an explicitly selected USB serial port; stdout JSONL remains the default. A row found below the sender's configured `min_confidence` is encoded as `row_unavailable` with reason `ambiguous`, not as a positive `row_hint`; the threshold is provisional and is not a motion-safety calibration. The sender opens no implicit port and does not read replies or send commands. The ESP32 sketch has mutually exclusive compile-time USB serial modes: the checked-in default is the legacy manual command mode, while `GG_SERIAL_MODE_ADVISORY=1` selects the advisory-only receive branch. In advisory mode the strict decoder accepts only `source="uno_q"` with `type="row_hint"` or `type="row_unavailable"`; all other sources and types are rejected. The receiver pins the first accepted session and then requires both `seq` and `frame_id` to increase strictly. It accepts LF and CRLF framing, drains an overlong line through the next LF, and discards partial lines after 250 ms. Freshness is measured from ESP32 local receive time and a row hint is stale at 1,000 ms; `sent_uptime_ms` is validated as protocol data but is not compared with ESP32 uptime. Advisory status is observational only and cannot reach motion, supervisor, M138, motor-pin, or legacy ARM/DRIVE command code. No default mode is changed by this contract note.

Development simulation provenance is deliberately kept outside the v2 wire envelope so v2 remains strict and unchanged. Host replay records and motor intents carry `provenance: "development_simulation"` and `simulation_only: true`; they are in-process objects and cannot be sent through a hardware transport. A future wire-level provenance field requires a separately specified protocol version.
