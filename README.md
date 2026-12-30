# 🤖 Desktop Companion Robot — Firmware V2

> **A expressive, sensor-driven desktop companion powered by a Seeed XIAO ESP32-S3, a 128×96 RGB565 OLED face engine, 60 keyframe animations, and zero-dependency local networking.**

![MCU](https://img.shields.io/badge/MCU-Seeed%20XIAO%20ESP32--S3-blue)
![Framework](https://img.shields.io/badge/Framework-Arduino%20%2F%20PlatformIO%20(C%2B%2B17)-orange)
![Display](https://img.shields.io/badge/Display-SSD1351%20128x96%20%40%2048--50%20FPS-brightgreen)
![Animations](https://img.shields.io/badge/Animations-60%20Keyframed-purple)
![Emotions](https://img.shields.io/badge/Emotions-19%20Parametric-ff69b4)

**The robot is a character, not a dashboard.**  
The OLED renders a living, breathing, blinking personality at ~50 FPS; the built-in web dashboard and TCP JSON protocol exist purely as remote controls and telemetry tools. Pull the Wi-Fi plug and it never skips a beat—it still reacts to pets, shakes, tilts, falls, and sleep cycles completely offline.

---

## ✨ Highlights

- **Fully Parametric Face Engine:** Zero sprite bitmaps and zero per-emotion drawing code. All **19 emotions** are pure floating-point configurations blended seamlessly in real time.
- **60 Sparse-Delta Animations:** Keyframes store only changed parameters (~21 KB in flash, 0 B dynamic RAM), allowing universal overlays like `blink_double` or `look_left` to play cleanly over any current mood.
- **Physics-Separated Motion Detection:** Separates gravity from linear acceleration at 100 Hz so picking the robot up gently doesn't falsely trigger a "shake", and distinguishes a desk knock (`impact`) from an actual drop (`free_fall` → `impact` = `fall`).
- **Dual-Mode Touch Sensing:** Supports ESP32-S3 native capacitive touch pads (`TOUCH1`/`TOUCH8`) with adaptive boot calibration and hysteresis—or digital buttons/TTP223 modules—via a single config enum.
- **Self-Contained Flash Web Dashboard & TCP API:** Resolves at `http://desktop-robot.local/` with zero external CDNs, fonts, or scripts, alongside a newline-delimited JSON TCP server on port `8080`.
- **Stage-Isolated Development & Built-in Diagnostics:** Built across 6 progressive PlatformIO verification rigs (`facetest` → `animtest` → `touchtest` → `imutest` → `statetest` → full firmware) plus a hardware test menu triggered by holding both touch pads at boot.

---

## 🧠 How It Works (Under the Hood)

### 1. System Architecture

```text
                        RobotRuntime
                             │
        ┌────────────────────┼────────────────────┐
        ▼                    ▼                    ▼
   InputEngine          EventSystem          NetworkEngine
 (Touch + 100Hz IMU)  (24-slot Prio Queue)  (WiFi/TCP/HTTP/mDNS)
        │                    │                    │
        └────────────────────┼────────────────────┘
                             ▼
                        StateMachine
                    (minPriorityFor gating)
                             │
                      AnimationEngine
                   (60 Keyframe Sequences)
                             │
                       EmotionLibrary
                    (19 Parametric Moods)
                             │
                       FaceRenderer
                (24 KB RGB565 Column Rasteriser)
                             │
              ┌──────────────┼──────────────┐
              ▼              ▼              ▼
           SSD1351        Buzzer        TCP / HTTP
          (24 MHz SPI)   (LEDC PWM)    (JSON Events)
```

A strict separation of concerns governs every module: **hardware drivers only emit raw facts; `RobotRuntime` owns all behaviour.**  
`TouchManager` does not know what "petting" means—it emits `TOUCH_1_SHORT`. `IMUManager` does not know what "fear" looks like—it emits `IMU_FALL`.

---

### 2. Parametric Column-Scan Face Engine

Traditional microcontroller robot faces swap static bitmap frames or rely on `switch (emotion)` shape functions that snap abruptly when moods change. This firmware takes a mathematical approach in [`FaceParams`](src/face/FaceParams.h) and [`FaceRenderer`](src/face/FaceRenderer.cpp):

- **Every visual trait is a `float`:** Eye width/height, top/bottom corner radii, edge curvature (`topArc` / `bottomArc`), eyelid tilt, upper/lower lid occlusion, pupil radius/offset, specular highlight, eyebrows, and mouth curve/openness.
- **Smooth anywhere-to-anywhere morphing:** Because nothing is discrete, `lerpFace(a, b, t)` produces a valid intermediate face between *any* two expressions using 8 easing curves (`LINEAR`, `EASE_IN`, `EASE_OUT`, `EASE_IN_OUT`, `SMOOTH_STEP`, `EASE_OUT_BACK`, `EASE_IN_BACK`, `EASE_OUT_ELASTIC`).
- **Single column-scan rasteriser:** Writing into a single **24 KB `GFXcanvas16`** (`128 × 96 × 2` bytes), each vertical `x` column computes exact `top` and `bottom` bounds analytically and draws one `drawFastVLine()`. Rounded corners, curved happy eyes, angry brow cuts, and lid clipping all fall out of arithmetic.
- **Shape-aware blinking:** Blinking collapses each column toward *that specific eye's* curved midline rather than a flat horizontal line, so a happy `^` squint closes naturally along its arc.
- **Gaze parallax:** `gazeX`/`gazeY` shifts pupils 100%, highlights 60%, and eye bodies 22%—creating authentic eye tracking instead of sliding the whole face sideways.
- **Emotion-scaled dynamics:** `EmotionDynamics` tunes blink interval, blink speed, idle glance rate, and breathing amplitude per emotion (`EXCITED` fidgets; `SLEEPY` blinks slowly).

**All 19 Emotions:**  
`neutral` · `happy` · `sad` · `angry` · `sleepy` · `surprised` · `curious` · `confused` · `excited` · `scared` · `shy` · `proud` · `thinking` · `focused` · `love` · `bored` · `tired` · `embarrassed` · `asleep`

---

### 3. Sparse-Delta Keyframe Animation System

[`AnimationLibrary`](src/animation/AnimationLibrary.cpp) defines **60 multi-step animations** stored as `const` arrays in flash (~21 KB total, zero runtime heap allocation):

- **Relative overlays with `EMOTION_KEEP`:** Each keyframe specifies either a target mood or `EMOTION_KEEP` plus only the few parameters it modifies. One `blink_double` or `look_left` definition works seamlessly over *all 19 emotions*, and reactions automatically blend back to whatever mood the robot was in beforehand.
- **Symmetric mirroring:** `play(id, mirrored)` negates horizontal offsets and swaps left/right per-eye asymmetries so `tilt_reaction` leans left or right from a single definition.
- **Priority-gated interruption:** Active animations can only be preempted by an animation of equal or higher priority.

> 📖 Full catalog of all 60 animations: [`docs/ANIMATIONS.md`](docs/ANIMATIONS.md)

---

### 4. Physics-Separated IMU & Adaptive Touch

- **Gravity vs. Linear Acceleration ([`IMUManager`](src/imu/IMUManager.cpp)):** Sampled at **100 Hz** over 400 kHz I²C. A low-pass filter (`alpha = 0.15`) estimates the gravity vector for orientation/tilt (`IMU_TILT_LEFT/RIGHT/FORWARD/BACKWARD` with `~27°` enter / `~17°` exit hysteresis), while subtracting gravity yields pure linear acceleration for motion events.
- **Oscillation-verified shake vs. impact:** A genuine shake requires **≥ 3 direction reversals within 700 ms** (`IMU_SHAKE`), preventing a single desk tap from triggering `shake_reaction` instead of `impact`.
- **Two-stage fall detection:** Only a sustained free-fall (`|a| < 0.35 g` for `≥ 90 ms`) followed by an impact spike (`> 2.2 g` within `1200 ms`) emits `IMU_FALL` (`CRITICAL` priority).
- **Adaptive capacitive touch ([`TouchManager`](src/input/TouchManager.cpp)):** Learns resting capacitance during a 400 ms boot calibration, tracks slow ambient temperature/humidity drift (`TOUCH_BASELINE_DECAY`), applies `20%` trigger / `12%` release hysteresis, and swallows the release after a long press so `TOUCH_1_LONG` never double-fires a trailing `TOUCH_1_SHORT`.

---

### 5. Priority-Gated State Machine & `restState`

```text
  BOOT ──▶ WAKING ──▶ IDLE ⇄ INTERACTION / NOTIFICATION / TASK
                       │  ▲
                       ▼  │
                SLEEP_ENTERING ──▶ SLEEP (dimmed loop ──▶ panel off after 60s)
```

- **Priority Queue (`EventSystem`):** Uses a bounded 24-element sorted array (avoiding middle-removal ring-buffer bugs) with four priority tiers:
  - `CRITICAL`: `fall`, `system_error`
  - `HIGH`: `wake`, `notification`, `strong_shake`
  - `MEDIUM`: `pet`, `shake`, `task`, `client_connect/disconnect`
  - `LOW`: `tilt`, `movement`, `idle`
- **`minPriorityFor(state)` gating:** Prevents low-priority noise (e.g., an accidental tilt) from interrupting a `HIGH` notification or `CRITICAL` fall reaction.
- **The `restState` trick:** `RobotRuntime` tracks a single `restState` (`IDLE` when awake, `SLEEP` when asleep). If a notification arrives while sleeping, the state machine naturally traverses `SLEEP → WAKING → NOTIFICATION → SLEEP_ENTERING → SLEEP` with zero special-case code—and always powers the OLED on and restores brightness *before* drawing the first wake frame.

---

## 🛠️ Hardware Gotchas Solved During Development

Building on real ESP32-S3 hardware surfaced two classic pitfalls that shaped the firmware:

1. **The `GPIO43` (`U0TXD`) Buzzer Trap:**  
   On the XIAO ESP32-S3, `GPIO43` is wired to UART0 TX, which idles `HIGH` out of reset—causing a connected piezo buzzer to squeal continuously and play the ROM bootloader serial logs as audible square waves.  
   **Fix:** `BuzzerManager::silenceEarly()` is the very first call in `setup()` (resetting `GPIO43` out of the IO mux and parking it `LOW`), and `CORE_DEBUG_LEVEL` is locked to `0` in [`platformio.ini`](platformio.ini) so ESP-IDF logs never leak onto the buzzer pin.

2. **The Clone "MPU6050" `WHO_AM_I` Rejection Trap:**  
   Many off-the-shelf "MPU6050" breakout boards actually carry MPU6500 / MPU6880 / MPU9250 dies reporting `WHO_AM_I = 0x70`, `0x71`, or `0x73` instead of `0x68`. `Adafruit_MPU6050` is marked `final` and hard-rejects them.  
   **Fix:** Built custom [`MpuDriver`](src/imu/MpuDriver.h) to probe `0x68`/`0x69` and initialize the entire register-compatible family cleanly.

---

## 🔌 Hardware & Pinout

| GPIO | Peripheral | Role |
|------|------------|------|
| `GPIO1` | Touch 1 (`TOUCH1`) | Short = `PET`, Long (≥ 700 ms) = `WAKE` |
| `GPIO8` | Touch 2 (`TOUCH8`) | Short = `NEXT_TASK`, Long = `TASK_ACTION` |
| `GPIO2` | SSD1351 `CS` | Display Chip Select |
| `GPIO3` | SSD1351 `DC` | Display Data / Command |
| `GPIO4` | SSD1351 `RESET` | Display Hardware Reset |
| `GPIO7` | SSD1351 `SCK` | SPI Clock (**24 MHz**) |
| `GPIO9` | SSD1351 `MOSI` | SPI Data |
| `GPIO5` | MPU6050/6500 `SDA` | I²C Data (**400 kHz**) |
| `GPIO6` | MPU6050/6500 `SCL` | I²C Clock |
| `GPIO43` | Passive Buzzer | LEDC PWM audio (14 melodies) |

- **Board:** Seeed Studio XIAO ESP32-S3
- **Display:** Waveshare/generic SSD1351 128×96 RGB565 OLED (SPI overclocked to 24 MHz vs. 8 MHz default)
- **IMU:** MPU6050 / MPU6500 / MPU6880 / MPU9250 / MPU9255

---

## 🧪 How It Was Developed (6-Stage Isolation Strategy)

Instead of writing everything at once and debugging integration chaos, the firmware was developed and verified incrementally across **6 isolated PlatformIO environments** in [`platformio.ini`](platformio.ini). Each stage compiles *only* the layers up to that milestone:

| Stage | PlatformIO Env | Source Rig | What Was Verified |
|-------|----------------|------------|-------------------|
| **Stage 1** | `facetest` | [`tests/test_face/face_demo.cpp`](tests/test_face/face_demo.cpp) | Parametric renderer, all 19 emotions, smooth interpolation, 48–50 FPS |
| **Stage 2** | `animtest` | [`tests/test_anim/anim_demo.cpp`](tests/test_anim/anim_demo.cpp) | Animation engine, all 60 animations (`auto`), calm idle scheduler (`manual`), mirroring |
| **Stage 3** | `touchtest` | [`tests/test_touch/touch_demo.cpp`](tests/test_touch/touch_demo.cpp) | Capacitive touch calibration, debounce/hysteresis, event queue, buzzer `GPIO43` silence |
| **Stage 4** | `imutest` | [`tests/test_imu/imu_demo.cpp`](tests/test_imu/imu_demo.cpp) | `MpuDriver` multi-chip probe, tilt/shake/impact/free-fall separation |
| **Stage 5** | `statetest` | [`tests/test_state/state_demo.cpp`](tests/test_state/state_demo.cpp) | Full `RobotRuntime` state machine + `FAST_TIMEOUTS` (sleep/wake over serial) |
| **Stage 6** | `seeed_xiao_esp32s3` | [`src/main.cpp`](src/main.cpp) | Full firmware with non-blocking Wi-Fi, mDNS, TCP server, and HTTP dashboard |

### Built-In Hardware Test Mode
Hold **both touch pads** during the first 2 seconds after reset (or set `Config::HARDWARE_TEST_MODE = true`) to boot into an interactive serial hardware diagnostic suite covering display fills/1px border check, live touch telemetry, buzzer silence + 14-sound sweep, I²C bus scan + live IMU vectors, and Wi-Fi scanning.

> 📖 Full hardware & protocol verification checklist: [`docs/TESTING.md`](docs/TESTING.md)

---

## 🌐 Network Protocol & Self-Contained Web Dashboard

### Web Dashboard (`http://desktop-robot.local/`)
Served directly from flash (`8,472` bytes, zero external scripts or fonts):
- Live state, active emotion, animation, task counter, Wi-Fi RSSI, free heap, and **measured FPS**
- Interactive emotion/animation triggers, brightness slider, and buzzer tester
- Live IMU acceleration/tilt vector readout and touch pad deviation bars

### TCP JSON Line Protocol (`port 8080`) & HTTP API
Discovered via mDNS (`_desktop-robot._tcp`). Handles split packets, pipelined lines, 512-byte line guards, and streams unsolicited robot events (`touch1_short`, `fall`, `shake`, etc.) in real time. Both TCP and HTTP `/api/cmd` route through the exact same `ProtocolManager::handleLine()` parser.

```bash
# TCP session example
nc desktop-robot.local 8080
{"type":"command","command":"animation","value":"celebration"}

# HTTP API examples
curl "http://desktop-robot.local/api/cmd?c=face&v=curious"
curl "http://desktop-robot.local/status"
```

> 📖 Complete command, response, error code, and event schema: [`docs/PROTOCOL.md`](docs/PROTOCOL.md)

---

## 📊 Measured Performance

Benchmarked on physical Seeed XIAO ESP32-S3 hardware:

| Metric | Measured Result |
|--------|-----------------|
| Frame Rate (idle & under HTTP polling) | **48–50 FPS** |
| RAM Usage | **49 KB / 328 KB (15.1%)** |
| Flash Usage | **860 KB / 3.3 MB (25.7%)** |
| Free Heap at Runtime | **~276 KB** |
| HTTP `/status` Latency | **31 ms average** |
| Memory Leak Across 30 Rapid Polls | **None** |

---

## 🚀 Getting Started

### 1. Configure Wi-Fi (Optional — works offline too)
Edit [`src/config/RobotConfig.h`](src/config/RobotConfig.h) (ESP32-S3 supports **2.4 GHz Wi-Fi only**):

```cpp
constexpr const char* WIFI_SSID     = "your-2.4ghz-ssid";
constexpr const char* WIFI_PASSWORD = "your-password";
constexpr const char* ROBOT_ID      = "ROBOT_001";
constexpr const char* MDNS_HOSTNAME = "desktop-robot";
```

### 2. Build & Flash with PlatformIO
```bash
# Build & flash full robot firmware
pio run -e seeed_xiao_esp32s3 -t upload -t monitor

# Or run an isolated stage test rig
pio run -e facetest -t upload -t monitor
pio run -e animtest -t upload -t monitor
pio run -e touchtest -t upload -t monitor
pio run -e imutest -t upload -t monitor
pio run -e statetest -t upload -t monitor
```

---

## 📁 Repository Structure

```text
├── docs/
│   ├── ANIMATIONS.md          # Full 60-animation reference table
│   ├── PROTOCOL.md            # TCP JSON & HTTP API specification
│   └── TESTING.md             # Stage-by-stage hardware verification guide
├── src/
│   ├── animation/             # Keyframe engine + 60-animation flash library
│   ├── audio/                 # Non-blocking LEDC PWM buzzer + 14 sound patterns
│   ├── config/                # Pins, thresholds, timings, and network config
│   ├── core/                  # 8 easing curves & interpolation helpers
│   ├── diagnostics/           # Logger + touch-triggered HardwareTest suite
│   ├── display/               # SSD1351 SPI wrapper & panel power control
│   ├── face/                  # Parametric FaceParams, 19 Emotions, column rasteriser
│   ├── imu/                   # Custom multi-chip MpuDriver + gravity/motion classifier
│   ├── input/                 # Adaptive capacitive/digital touch detector
│   ├── network/               # Wi-Fi, mDNS, TCP line server, ProtocolManager, WebDashboard
│   ├── robot/                 # EventSystem priority queue, RobotState, RobotRuntime
│   └── main.cpp               # Deterministic non-blocking boot & main loop
├── tests/
│   ├── test_face/             # Stage 1 test rig
│   ├── test_anim/             # Stage 2 test rig
│   ├── test_touch/            # Stage 3 test rig
│   ├── test_imu/              # Stage 4 test rig
│   └── test_state/            # Stage 5 test rig
└── platformio.ini             # All 6 build environments
```

---

## 🗺️ Current Scope & Roadmap

- **Implemented:** Complete standalone ESP32-S3 personality firmware, 19 parametric moods, 60 animations, 14 sounds, touch & 100 Hz IMU physics detection, local flash web dashboard, and TCP/HTTP JSON APIs.
- **Future Client Integration:** Desktop companion app (Windows/Linux/Python) connecting over TCP `8080` to drive real task lists (`task_count` placeholder), desktop notifications, Pomodoro/focus states, and calendar reminders.
