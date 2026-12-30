#ifndef ROBOT_CONFIG_H
#define ROBOT_CONFIG_H

#include <Arduino.h>

namespace Config {

// ===========================================================================
// Hardware pins -- FIXED BY THE BOARD, DO NOT REASSIGN
// ===========================================================================
constexpr uint8_t PIN_TOUCH_1 = 1;   // short = PET,       long = WAKE
constexpr uint8_t PIN_TOUCH_2 = 8;   // short = NEXT_TASK, long = TASK_ACTION

constexpr uint8_t PIN_DISP_CS   = 2;
constexpr uint8_t PIN_DISP_DC   = 3;
constexpr uint8_t PIN_DISP_RST  = 4;
constexpr uint8_t PIN_DISP_SCK  = 7;
constexpr uint8_t PIN_DISP_MOSI = 9;

constexpr uint8_t PIN_IMU_SDA = 5;
constexpr uint8_t PIN_IMU_SCL = 6;

constexpr uint8_t PIN_BUZZER = 43;

constexpr uint8_t PIN_UNUSED = 44;

// ===========================================================================
// Identity / network
// ===========================================================================
constexpr const char* ROBOT_ID         = "ROBOT_001";
constexpr const char* FIRMWARE_VERSION = "2.0.0";
constexpr uint8_t     PROTOCOL_VERSION = 1;

constexpr const char* WIFI_SSID     = "desktop";
constexpr const char* WIFI_PASSWORD = "12345678";

// Advertised as <MDNS_HOSTNAME>.local. Give each robot a unique ID+hostname.
constexpr const char* MDNS_HOSTNAME = "desktop-robot";

constexpr uint16_t TCP_PORT  = 8080;
constexpr uint16_t HTTP_PORT = 80;

constexpr uint32_t WIFI_CONNECT_TIMEOUT_MS = 20000;  // before declaring failure
constexpr uint32_t WIFI_RETRY_INTERVAL_MS  = 15000;  // between reconnect attempts
constexpr uint32_t TCP_IDLE_TIMEOUT_MS     = 120000; // drop a silent client
constexpr uint16_t TCP_MAX_LINE_BYTES      = 512;    // oversize lines are discarded

// ===========================================================================
// Display
// ===========================================================================
constexpr uint8_t  DISP_WIDTH  = 128;
constexpr uint8_t  DISP_HEIGHT = 96;
constexpr uint32_t DISP_SPI_HZ = 24000000;   // library default is only 8 MHz
constexpr uint8_t  DEFAULT_BRIGHTNESS = 200; // 0-255

constexpr uint32_t TARGET_FPS = 50;
constexpr uint32_t FRAME_INTERVAL_MS = 1000 / TARGET_FPS;

// ===========================================================================
// Audio
// ===========================================================================
// The buzzer shares GPIO43 with U0TXD. A UART TX line idles HIGH, so the pin
// must be claimed and parked low at the very top of setup() -- otherwise the
// buzzer squeals from reset and the bootloader banner comes out of it as tone.
// See BuzzerManager::silenceEarly(). This is also why CORE_DEBUG_LEVEL is 0:
// ESP-IDF's own logging goes to UART0, i.e. straight into the buzzer.
constexpr uint8_t BUZZER_VOLUME = 160;   // 0-255 PWM duty
constexpr bool    BUZZER_ENABLED = true;

// ===========================================================================
// Touch input
// ===========================================================================
// GPIO1 and GPIO8 are ESP32-S3 native touch channels (TOUCH1 / TOUCH8), but the
// same pins also work as plain digital inputs if you fitted breakout modules
// (TTP223) or buttons. Pick whichever matches your build; the hardware test
// mode prints raw values from both so you can tell.
enum class TouchMode : uint8_t {
    NATIVE_CAPACITIVE,  // ESP32-S3 internal touch peripheral
    DIGITAL_ACTIVE_LOW, // button to GND, internal pull-up
    DIGITAL_ACTIVE_HIGH // module drives the pin high when touched
};
constexpr TouchMode TOUCH_MODE = TouchMode::NATIVE_CAPACITIVE;

constexpr uint32_t TOUCH_DEBOUNCE_MS       = 40;   // electrical settling
constexpr uint32_t TOUCH_SHORT_PRESS_MIN_MS = 40;  // shorter than this = noise
constexpr uint32_t TOUCH_LONG_PRESS_MIN_MS = 700;
constexpr uint32_t TOUCH_EVENT_COOLDOWN_MS = 250;  // one press, one event
constexpr uint32_t TOUCH_MAX_PRESS_MS      = 30000; // stuck-pin guard

// Native-touch tuning. The baseline is learned at boot and slowly re-tracked,
// so drift from temperature/humidity does not turn into phantom presses.
constexpr float    TOUCH_TRIGGER_RATIO   = 0.20f; // 20% deviation from baseline
constexpr float    TOUCH_RELEASE_RATIO   = 0.12f; // hysteresis on the way out
constexpr uint32_t TOUCH_BASELINE_MS     = 400;   // calibration window at boot
constexpr float    TOUCH_BASELINE_DECAY  = 0.0008f;

// ===========================================================================
// IMU
// ===========================================================================
constexpr uint32_t IMU_SAMPLE_INTERVAL_MS = 10;      // 100 Hz
constexpr uint32_t IMU_I2C_HZ = 400000;              // 100 kHz is too slow at 100 Hz
constexpr uint8_t  IMU_I2C_ADDRESS = 0x68;

// Tilt direction depends on how the board is physically mounted. If left/right
// or forward/backward come out swapped or reversed, fix it here rather than in
// the detection code.
constexpr bool IMU_SWAP_TILT_AXES = false;
constexpr bool IMU_INVERT_TILT_X  = false;
constexpr bool IMU_INVERT_TILT_Y  = false;

// Thresholds are in g. Gravity is subtracted first, so these describe motion,
// not orientation.
constexpr float IMU_LP_ALPHA            = 0.15f; // gravity/orientation estimate
constexpr float IMU_MOVEMENT_THRESHOLD  = 0.18f;
constexpr float IMU_SHAKE_THRESHOLD     = 0.85f;
constexpr float IMU_STRONG_SHAKE_THRESHOLD = 1.8f;
constexpr float IMU_FREE_FALL_THRESHOLD = 0.35f; // total |a| drops below this
constexpr float IMU_IMPACT_THRESHOLD    = 2.2f;

// Tilt uses enter/exit thresholds so a robot left leaning does not spam events.
constexpr float IMU_TILT_ENTER = 0.45f;  // sin of tilt angle, ~27 deg
constexpr float IMU_TILT_EXIT  = 0.30f;  // ~17 deg
constexpr uint32_t IMU_TILT_HOLD_MS = 250; // must persist before it counts

constexpr uint32_t IMU_MOVEMENT_COOLDOWN_MS = 1500;
constexpr uint32_t IMU_SHAKE_COOLDOWN_MS    = 1200;
constexpr uint32_t IMU_SHAKE_MIN_REVERSALS  = 3;  // real shakes oscillate
constexpr uint32_t IMU_SHAKE_WINDOW_MS      = 700;

// A fall is free-fall FOLLOWED BY an impact, within this window. An isolated
// acceleration spike is not a fall.
constexpr uint32_t IMU_FREE_FALL_MIN_MS   = 90;
constexpr uint32_t IMU_FALL_IMPACT_WINDOW_MS = 1200;

// Movement must be clearly deliberate to wake the robot from sleep.
constexpr float    IMU_WAKE_THRESHOLD  = 0.45f;
constexpr uint32_t IMU_WAKE_COOLDOWN_MS = 3000;

// ===========================================================================
// Behaviour timing
// ===========================================================================
// -D FAST_TIMEOUTS shrinks the sleep timers so the sleep/wake path can be
// exercised in seconds instead of minutes. Used by the stage test rigs.
#ifdef FAST_TIMEOUTS
constexpr uint32_t IDLE_SLEEP_TIMEOUT_MS  = 30000;
constexpr uint32_t IDLE_DROWSY_TIMEOUT_MS = 18000;
#else
constexpr uint32_t IDLE_SLEEP_TIMEOUT_MS  = 300000;  // 5 min with no interaction
constexpr uint32_t IDLE_DROWSY_TIMEOUT_MS = 240000;  // gets visibly sleepy first
#endif

constexpr uint32_t BLINK_MIN_INTERVAL_MS = 2200;
constexpr uint32_t BLINK_MAX_INTERVAL_MS = 7000;
constexpr uint32_t BLINK_CLOSE_MS = 70;
constexpr uint32_t BLINK_OPEN_MS  = 110;

constexpr uint32_t IDLE_ACTION_MIN_MS = 3000;
constexpr uint32_t IDLE_ACTION_MAX_MS = 11000;

constexpr uint8_t  TASK_COUNT = 4;   // placeholder tasks until the PC client lands

// Sleep is a wind-down, not a blackout: the panel dims and keeps showing the
// sleeping face, and only switches off once the robot has been asleep a while.
// Waking always powers the panel back on BEFORE the wake animation starts.
constexpr uint8_t  SLEEP_BRIGHTNESS   = 40;
#ifdef FAST_TIMEOUTS
constexpr uint32_t DEEP_SLEEP_AFTER_MS = 15000;
#else
constexpr uint32_t DEEP_SLEEP_AFTER_MS = 60000;
#endif

// Safety net only. States normally end when their animation reports it has
// finished; this stops a wedged animation from stranding the state machine.
constexpr uint32_t STATE_SAFETY_TIMEOUT_MS = 15000;
// Minimum dwell before a state is allowed to self-complete, so a state entered
// without an animation cannot exit on the same tick it was entered.
constexpr uint32_t STATE_MIN_DWELL_MS = 120;

// ===========================================================================
// Diagnostics
// ===========================================================================
enum class LogLevel : uint8_t { TRACE, DEBUG, INFO, WARN, ERROR, NONE };
constexpr LogLevel CURRENT_LOG_LEVEL = LogLevel::DEBUG;

// Set to true to boot straight into the interactive hardware test menu
// instead of the robot runtime. Also reachable at runtime by holding BOTH
// touch inputs during the first two seconds after reset.
constexpr bool HARDWARE_TEST_MODE = false;

// Draws a measured (not assumed) FPS counter in the corner of the face.
constexpr bool SHOW_FPS = false;

constexpr uint32_t MEMORY_LOG_INTERVAL_MS = 30000;

} // namespace Config

#endif // ROBOT_CONFIG_H
