# Network Protocol

Newline-delimited JSON over TCP, **port 8080**, one PC client at a time.
Protocol version **1**.

Discovery: `desktop-robot.local`, advertised over mDNS as `_desktop-robot._tcp`
with TXT records `robot_id`, `version`, `protocol`.

```bash
# quick manual session
nc desktop-robot.local 8080
{"type":"command","command":"ping"}
```

---

## Framing

- One JSON object per line, terminated by `\n`. `\r` is ignored.
- Messages may arrive **split across packets** or **several per packet**; both are
  handled.
- Lines longer than 512 bytes are rejected with `message_too_long`, and the parser
  resynchronises at the next newline — the connection stays usable.
- A `protocol` field is optional. If present it must be `1`.

On connect the robot immediately sends a `robot_info` greeting, so a client needs
no configuration to know what it reached.

---

## Commands

Sent as `{"type":"command","command":"<name>", ...}`.

| Command | Value | Effect |
|---------|-------|--------|
| `hello` | — | Returns `robot_info` |
| `ping` | — | Returns `ack` |
| `get_status` | — | Returns `status` |
| `get_robot_info` | — | Returns `robot_info` |
| `get_imu` | — | Returns `imu` |
| `face` | emotion name | Sets the resting emotion |
| `animation` | animation name | **Plays that specific animation** |
| `sound` | sound name | Plays a buzzer pattern |
| `sleep` | — | Animated wind-down to sleep |
| `wake` | — | Wakes; panel powered before the animation |
| `set_brightness` | integer 0–255 | Display brightness |
| `notification` | — | Notification reaction; wakes first if asleep |
| `next_task` | — | Advances the task index |
| `task_action` | — | Acts on the current task |

`animation` is **not** collapsed into an emotion. `{"command":"animation","value":"shake_reaction"}`
plays `shake_reaction` from the registry. See [ANIMATIONS.md](ANIMATIONS.md) for all
60 names.

Emotion names: `neutral` `happy` `sad` `angry` `sleepy` `surprised` `curious`
`confused` `excited` `scared` `shy` `proud` `thinking` `focused` `love` `bored`
`tired` `embarrassed` `asleep`

Sound names: `startup` `wake` `sleep` `pet` `notification` `shake` `fall` `task`
`success` `error` `blip` `curious` `sad` `laugh`

### Event form

`{"type":"event","event":"notification"}` is accepted and behaves identically to
the command form, so a PC client can use whichever reads better.

### Heartbeat

`{"type":"heartbeat"}` → `{"type":"heartbeat_ack","protocol":1}`.
The robot drops a client after 120 s of silence.

---

## Responses

```json
{"type":"ack","command":"face","status":"ok","protocol":1}
{"type":"error","error":"unknown_emotion","command":"face","protocol":1}
```

### Error codes

| Code | Meaning |
|------|---------|
| `invalid_json` | Line did not parse |
| `unsupported_protocol` | `protocol` field was not 1 |
| `unsupported_type` | `type` was not command/event/heartbeat |
| `missing_command` | No command or event name given |
| `unsupported_command` | Command not recognised |
| `unknown_emotion` | No such emotion |
| `unknown_animation` | No such animation |
| `unknown_sound` | No such sound |
| `invalid_value` | Value missing or wrong JSON type |
| `value_out_of_range` | Value outside the permitted range |
| `message_too_long` | Line exceeded 512 bytes |
| `server_busy` | Another client is already connected |

Every command either does something and acks, or refuses with one of these. There
are no handlers that silently succeed while doing nothing.

### `status`

```json
{"type":"status","robot_id":"ROBOT_001","state":"IDLE","emotion":"neutral",
 "animation":"none","asleep":false,"task":0,"brightness":200,"wifi":true,
 "ip":"192.168.1.42","rssi":-42,"uptime":236,"free_heap":279328,
 "min_free_heap":278836,"fps":50,"firmware":"2.0.0","protocol":1}
```

### `robot_info`

```json
{"type":"robot_info","robot_id":"ROBOT_001","firmware":"2.0.0",
 "hostname":"desktop-robot","mac":"AC:27:6E:A7:46:8C","ip":"192.168.1.42",
 "tcp_port":8080,"http_port":80,"animations":60,"emotions":19,"task_count":4,
 "hardware":{"display":true,"imu":true,"touch":true,"buzzer":true,
             "imu_chip":"MPU6500/6880"},"protocol":1}
```

---

## Robot-generated events

Pushed unsolicited to the connected client as they happen:

```json
{"type":"event","event":"touch1_short","state":"IDLE","duration_ms":142,
 "uptime":301,"protocol":1}
```

| Event | Source | Priority |
|-------|--------|----------|
| `touch1_short` | GPIO1 short press (PET) | MEDIUM |
| `touch1_long` | GPIO1 long press (WAKE) | HIGH |
| `touch2_short` | GPIO8 short press (NEXT_TASK) | MEDIUM |
| `touch2_long` | GPIO8 long press (TASK_ACTION) | MEDIUM |
| `movement` | Linear acceleration above threshold | LOW |
| `tilt_left` / `tilt_right` | Crossed the tilt threshold | LOW |
| `tilt_forward` / `tilt_backward` | Crossed the tilt threshold | LOW |
| `tilt_release` | Returned toward level | LOW |
| `shake` | ≥3 direction reversals in 700 ms | MEDIUM |
| `strong_shake` | Same, with a high peak | HIGH |
| `free_fall` | Total acceleration collapsed ≥90 ms | HIGH |
| `impact` | Acceleration spike | HIGH |
| `fall` | **free_fall followed by impact** within 1200 ms | CRITICAL |
| `net_notification` | Notification accepted | HIGH |
| `net_sleep` / `net_wake` | Power command accepted | HIGH |
| `idle_timeout` / `drowsy_timeout` | Internal sleep timers | MEDIUM / LOW |
| `system_error` | Fault | CRITICAL |

`value` carries a magnitude in g where meaningful; `duration_ms` carries the press
length for touch events.

`client_connected` / `client_disconnected` exist internally but are **not** echoed
to the client that caused them.

An `impact` alone is a bump. Only `free_fall` **then** `impact` produces `fall`.

---

## HTTP API

| Route | Returns |
|-------|---------|
| `GET /` | Dashboard (self-contained HTML) |
| `GET /status` | Status JSON, plus live `imu` and `touch` objects |
| `GET /api/catalog` | `{"animations":[...60],"emotions":[...19]}` |
| `GET /api/cmd?c=<command>&v=<value>` | Runs a command; 200 + `ack`, or 400 + `error` |

`/api/cmd` builds protocol JSON and pushes it through the **same**
`ProtocolManager::handleLine()` the TCP client uses, so there is no second command
implementation to drift out of sync.

```bash
curl "http://desktop-robot.local/api/cmd?c=animation&v=celebration"
curl "http://desktop-robot.local/status"
```
