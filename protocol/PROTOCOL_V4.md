# GreenGuard local message protocol, version 4

Protocol v4 is a separate operational message contract. It defines identity, session, row-observation, stop, capture, fault/recovery, and advisory-analysis messages. The normative validators are `source/greenguard_control/protocol_v4.py` and `phone_app/protocol-v4.mjs`; both consume the same cases in [`fixtures/v4.json`](fixtures/v4.json). Protocol v2 and v3 remain separate and unchanged.

V4 is contract-only. It does not implement BLE or serial transport, authentication, device discovery, camera triggering, sensor acquisition, model execution, or motion control. A declared capability is a wire value, not evidence that its sender actually implements that capability. Successful source validation proves only schema and reference-guard behavior.

## JSONL envelope and receiver rules

Each record is one UTF-8 JSON object followed by a newline, with exactly these keys:

```json
{"v":4,"type":"capabilities","source":"phone","device_id":"phone-1","boot_id":"phone-boot-1","session_id":null,"seq":1,"correlation_id":null,"sent_uptime_ms":10,"expires_in_ms":2500,"payload":{"features":["capture_handshake"]}}
```

Lines are limited to 4,096 encoded UTF-8 bytes. Duplicate keys, unknown keys, invalid UTF-8 or JSON, non-finite numbers, malformed identifiers, and out-of-range numbers are rejected. IDs use 1–64 ASCII letters, digits, `_`, or `-`. `seq` is uint32 and must increase strictly for each `{source, device_id, boot_id}` sender identity; it cannot wrap within a boot. `sent_uptime_ms` is uint64 and records only the sender's clock. `expires_in_ms` is in `[1, 30000]`.

The receiver guard accepts an explicit age measured by its own monotonic clock since arrival and rejects a message when that age exceeds `expires_in_ms`. A receiver must never compare sender uptime clocks across devices to decide freshness. A transport adapter must retain arrival time and invoke the guard before acting. The reference guard rejects duplicate request correlations and can check a response against the pending operation's expected `correlation_id` and `session_id`; failed checks do not advance replay state.

`session_id` is null only for capability declarations. `correlation_id` is null only for unsolicited capabilities, row messages, and fault reports. Request/response messages echo the same correlation ID. It is an in-scope correlation and replay aid, not authentication.

## Message roles

| Type | Sender | Purpose and payload |
| --- | --- | --- |
| `capabilities` | phone, ESP32, UNO Q | `{features}`. Phone may declare `capture_handshake`, `advisory_analysis`; ESP32 may declare `session_control`, `stop_handshake`, `capture_handshake`, `fault_recovery`; UNO Q may declare `row_observation`, `fault_recovery`. At most eight unique features. |
| `session_request` | phone | `{action}` where action is `start`, `pause`, or `resume`. |
| `session_state` | ESP32 | `{request_seq, state, state_seq}`; state is `stopped`, `active`, `paused`, or `ended`. This reports session state separately from receipt of the request write. |
| `row_observation` | UNO Q | `{frame_seq, observed_at_uptime_ms, row_found, confidence, error_norm}`. Confidence and normalized error are bounded to `[0,1]` and `[-1,1]`. |
| `row_unavailable` | UNO Q | `{frame_seq, reason}` with a bounded camera/frame/model/estimate error reason. |
| `stop_request` | phone | `{reason}` where reason is `operator`, `link_loss`, or `fault`. |
| `stop_state` | ESP32 | `{request_seq, state, state_seq, motion_permission, outputs_enabled}`. Both safety fields must be `false`; state is `stop_latched` or `not_confirmed`. This is a reported logical state and does not prove physical stopping. |
| `capture_offer` | ESP32 | `{capture_id, reason}` with reason `operator_request`, `inspection_checkpoint`, or `fault_review`; it may include `alley_index` and/or `distance_m` as event metadata. |
| `write_ack` | ESP32 or phone | `{acknowledged_type, acknowledged_seq, disposition, error_code}`. ESP32 can acknowledge session/stop/recovery requests and capture results; the phone can acknowledge a capture offer. A queued acknowledgment means only that the receiver parsed or queued a write. |
| `capture_result` | phone | `{offer_seq, capture_id, status, photo_id, error_code}`; it may echo `alley_index` and/or `distance_m` from the offer. `captured` requires a photo ID and no error; `unavailable` or `failed` requires an error and no photo ID. The host assertion is not proof of camera integration. |
| `capture_receipt` | ESP32 | `{result_seq, status, error_code}`. `accepted`/`rejected` describes application-level result acceptance and is distinct from a write acknowledgment. |
| `fault_report` | ESP32 or UNO Q | `{fault_id, code, severity}`. Severity is `advisory`, `stop_required`, or `latched`; this reports a fault and does not itself recover or authorize motion. |
| `recovery_request` | phone | `{fault_device_id, fault_boot_id, fault_id, action}` where action is `acknowledge` or `request_clear`. |
| `recovery_state` | ESP32 | `{fault_device_id, fault_boot_id, fault_id, request_seq, state, state_seq}`. `cleared` clears only the logical fault record and never grants motion or enables outputs. |
| `analysis_status` | phone | `{capture_id, status, result_id}`. Status is `pending`, `review_required`, `unavailable`, `unsupported`, or `failed`; it remains advisory workflow status, not a disease diagnosis or control input. |

`write_ack`, `session_state`, `stop_state`, `capture_result`, `capture_receipt`, and `recovery_state` carry a non-null correlation ID. A write acknowledgment is not an attained state; an attained state is not result acceptance; result acceptance is not a physical or clinical claim.

`alley_index` and `distance_m` are optional independent capture-event fields. When present, `alley_index` is a non-negative uint32 and `distance_m` is a finite, non-negative number of metres. Older V4 messages may omit either or both fields. The phone may retain and echo them in `capture_result`; validators do not require a value that was absent from the offer. These fields are event metadata only: they are not GPS coordinates, do not define a navigation position, and are not control inputs.

## Safety and evidence boundary

V4 contains no speed, steering, motor-enable, or motion-permission command. Its `stop_state` validator rejects either safety boolean being true. This preserves the disabled-output contract; it does not prove a real motor stop, physical settling, sensor health, image capture, model quality, or readiness for field use. The source label, IDs, sequence checks, and correlations do not authenticate a device. No V4 message is currently connected to firmware or the phone app's operational workflows.
