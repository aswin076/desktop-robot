# Test Procedure

A feature counts as working when it produces the correct behaviour on the
physical robot — not when it compiles.

Each test below has an explicit pass condition. Anything marked **[VERIFIED]** was
measured on hardware during development; anything marked **[VISUAL]** or
**[AUDIO]** needs a human, because it cannot be confirmed over a serial link.

---

## 0. Hardware test mode

Run this first on a new build or after rewiring.

Hold **both touch pads** and press reset, or set
`Config::HARDWARE_TEST_MODE = true`.

```
pio run -t upload -t monitor
```

| Option | Pass condition |
|--------|----------------|
| `1` display | All five colour fills correct. **1px border visible on all four edges** (no clipping/offset). Brightness sweeps smoothly. Panel off/on works. Reported fps ≥ 30. |
| `2` touch | `dev` ≈ 0.00 untouched, > 0.20 touched, on both pads. One press → exactly one event. |
| `3` buzzer | **Silent for the full 3 s silence check.** Then all 14 sounds audible and distinct. |
| `4` imu | Bus scan finds the chip. `tot` ≈ 1.00 at rest. Tilt/shake/movement events fire correctly. |
| `5` wifi | Your SSID appears in the scan and connects. |
| `6` network | Prints reachable URLs. |

---

## 1. Display and face

`pio run -e facetest -t upload -t monitor` — face engine in isolation.

- **[VISUAL]** All 19 emotions cycle and are **individually distinguishable**. Name
  is shown top-left.
- **[VISUAL]** Transitions morph smoothly; nothing snaps mid-change.
- **[VISUAL]** Blinking looks natural and follows each eye's shape.
- **[VISUAL]** Nothing clipped at the screen edges. `surprised` and `excited` scale
  past 1.0 and are the tightest fits.
- **[VERIFIED]** Measured 48–50 fps, shown bottom-left and on serial.

---

## 2. Animation engine

`pio run -e animtest -t upload -t monitor`

- **[VISUAL]** `auto` mode walks all 60 in order. All are distinguishable.
- **[VISUAL]** `manual` then leave it alone: the robot feels alive but has calm
  periods. It should not fidget constantly.
- **[VERIFIED]** Priority: play `sleeping`, then `fall_reaction` → interrupts.
  Then `fall_reaction` followed by `look_left` → **refused**, logged as
  `refused look_left (busy with fall_reaction)`.
- **[VISUAL]** `m tilt_reaction` leans the opposite way to `tilt_reaction`.

---

## 3. Touch

`pio run -e touchtest -t upload -t monitor`

| Input | Expected |
|-------|----------|
| GPIO1 short | `touch1_short` → pet reaction + pet sound |
| GPIO1 long | `touch1_long` → wake animation + wake sound |
| GPIO8 short | `touch2_short` → task reaction, index advances 0→1→2→3→0 |
| GPIO8 long | `touch2_long` → task success |

- **[VERIFIED]** `dev` 0.00 idle, > 0.20 touched.
- **[VERIFIED]** A long press produces **exactly one** `touch1_long` and **no**
  `touch1_short` — the release is deliberately swallowed.
- Keep hands off the pads during the boot calibration message.

---

## 4. IMU

`pio run -e imutest -t upload -t monitor`

Set the robot flat and run `level` first. The board rarely sits perfectly flat, and
tilt is measured as deviation from this reference.

| Action | Expected |
|--------|----------|
| Lean left and **hold 5 s** | Exactly **one** `tilt_left`, then silence |
| Return to level | One `tilt_release` |
| Gentle slide | One `movement`, then 1.5 s cooldown |
| Genuine back-and-forth shake | `shake` |
| **One hard desk knock** | `impact` — and **not** `shake` |
| Short drop onto something soft | `free_fall` → `impact` → `fall`, in that order |
| Place down firmly, no drop | `impact` only, **no** `fall` |
| Sit still 30 s | **Zero** events |

- **[VERIFIED]** `tot` = 1.00–1.02 g at rest confirms correct scaling.
- If left/right or forward/back are swapped, fix `IMU_SWAP_TILT_AXES` /
  `IMU_INVERT_TILT_*` in config — not in the detection code.

---

## 5. State machine

`pio run -e statetest -t upload -t monitor` (built with `FAST_TIMEOUTS`:
drowsy 18 s, sleep 30 s, panel off +15 s).

**[VERIFIED]** all four sequences:

```
boot:            BOOT -> WAKING -> IDLE
sleep command:   IDLE -> SLEEP_ENTERING -> SLEEP
notify asleep:   SLEEP -> WAKING -> NOTIFICATION -> SLEEP_ENTERING -> SLEEP
left alone:      IDLE -> INTERACTION(getting_sleepy) -> IDLE
                      -> SLEEP_ENTERING -> SLEEP
```

The third is the important one: the robot returns to **sleep**, not to idle.

Still needs a human:

- **[VISUAL]** Sleep looks gradual — sleepy, slow blink, eyes close, dim. Not a cut.
- **[VISUAL]** **Wake starts on a lit screen.** Sleep, wait past the deep-sleep
  timeout so the panel goes dark, then long-press GPIO1. The eyes must be visible
  opening. If the first half happens in the dark, the ordering is broken.
- **[VISUAL]** Priority: send `notify`, and tilt the robot *during* the reaction.
  The tilt must be ignored.
- **[VISUAL]** A short press while asleep does nothing; a long press wakes.

---

## 6. Network

Set your credentials in `src/config/RobotConfig.h` first. **2.4 GHz only.**

- **[VERIFIED]** Connects, logs IP and RSSI.
- **[VERIFIED]** `desktop-robot.local` resolves and pings from Windows without
  Bonjour installed.
- **[VERIFIED]** TCP listening; greeting `robot_info` sent on connect.

```bash
nc desktop-robot.local 8080
{"type":"command","command":"ping"}
{"type":"command","command":"animation","value":"celebration"}
```

**[VERIFIED]** protocol robustness:

| Test | Expected |
|------|----------|
| Malformed JSON | `invalid_json`, connection survives |
| Unknown command | `unsupported_command` |
| `{"protocol":9,...}` | `unsupported_protocol` |
| `set_brightness` 900 | `value_out_of_range` |
| Half a message, pause, rest | Parsed correctly; nothing fires early |
| Three messages in one write | Three separate acks |
| 2 KB line | `message_too_long`, **connection still usable afterwards** |
| Second client | `server_busy`; first client unaffected |

**[VERIFIED]** §34, by polling `get_status` while an animation runs:

```
   0ms  state=INTERACTION  anim=shake_reaction   emotion=angry
1103ms  state=INTERACTION  anim=shake_reaction   emotion=angry
1654ms  state=IDLE         anim=none             emotion=angry
```

`shake_reaction` really played, and `emotion` stayed `angry` from an earlier `face`
command — proof that `EMOTION_KEEP` restores the previous mood.

**Recovery:** power off the access point. The robot must keep breathing, blinking
and responding to touch. Power it back on; it reconnects within ~15 s.

---

## 7. Web dashboard

`http://desktop-robot.local/`

**[VERIFIED]**

| Test | Result |
|------|--------|
| `GET /` | 200, 8472 bytes, **zero external references** |
| `GET /status` | Full state + IMU + touch + network |
| `GET /api/catalog` | 60 animations, 19 emotions |
| Bad command | 400 + typed error |
| `GET /nope` | 404 `not_found` |
| 30 rapid polls | 0.94 s total, 31 ms avg |
| **FPS under HTTP load** | **48–50** |
| Heap across 30 requests | no leak |
| Dashboard + TCP client together | both fully responsive |

**[VISUAL]** In a browser: buttons change the face; the animation dropdown lists
all 60 and Play works; the brightness slider takes effect; touch bars respond to
your finger; IMU values change as you move the robot.

**§37:** stop using the dashboard entirely — the robot must behave identically.

---

## 8. Full integration

Flash the real firmware:

```bash
pio run -t upload -t monitor
```

Leave it running for an extended period and confirm:

- Boot sequence completes; peripheral failures are reported but not fatal.
- Idle behaviour feels alive but calm.
- Touch, IMU, TCP and dashboard all work **simultaneously**.
- **Free heap is stable** over time. `min_free_heap` in `/status` is the number to
  watch — it should settle, not keep falling.
- Frame rate holds ≥ 30 fps with a client connected.
- Unplug and replug Wi-Fi; the robot recovers on its own.
