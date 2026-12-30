// ===========================================================================
// STAGE 4 VERIFICATION BUILD -- MPU6050 event detection.
//
//   pio run -e imutest -t upload -t monitor
//
// Face + animation + touch + buzzer + IMU. Still no network, no state machine.
// Each IMU event gets a distinct face and sound so it can be identified without
// looking at the serial log.
//
//   movement      -> curious glance
//   tilt_*        -> tilt_reaction, leaning the right way
//   tilt_release  -> return to idle
//   shake         -> shake_reaction
//   strong_shake  -> shocked
//   free_fall     -> scared
//   impact        -> startled
//   fall          -> fall_reaction  (CRITICAL)
//
// Serial commands:
//   raw       stream acceleration / gravity / tilt for 10 s
//   thresh    print the configured thresholds
//   quiet     toggle the buzzer
// ===========================================================================

#include <Arduino.h>

#include "../../src/animation/AnimationEngine.h"
#include "../../src/audio/BuzzerManager.h"
#include "../../src/config/RobotConfig.h"
#include "../../src/diagnostics/DiagnosticsManager.h"
#include "../../src/display/DisplayManager.h"
#include "../../src/face/FaceRenderer.h"
#include "../../src/imu/IMUManager.h"
#include "../../src/input/TouchManager.h"
#include "../../src/robot/EventSystem.h"

static DisplayManager   gDisplay;
static FaceRenderer*    gFace = nullptr;
static AnimationEngine* gAnim = nullptr;
static EventSystem      gEvents;
static TouchManager     gTouch(&gEvents);
static IMUManager       gImu(&gEvents);
static BuzzerManager    gBuzzer;

static uint32_t gRawUntil = 0;
static uint32_t gLastRaw = 0;
static uint32_t gEventCounts[(uint8_t)EventType::_COUNT] = {0};
static String   gLine;

static void handleEvent(const RobotEvent& ev) {
    gEventCounts[(uint8_t)ev.type]++;
    Serial.printf("[EVENT] %-14s  mag=%.2f  (#%lu)\n", eventName(ev.type),
                  ev.floatPayload, (unsigned long)gEventCounts[(uint8_t)ev.type]);

    switch (ev.type) {
        case EventType::IMU_MOVEMENT:      gAnim->play(AnimId::CURIOUS_GLANCE); break;
        case EventType::IMU_TILT_LEFT:     gAnim->play(AnimId::TILT_REACTION, true);  break;
        case EventType::IMU_TILT_RIGHT:    gAnim->play(AnimId::TILT_REACTION, false); break;
        case EventType::IMU_TILT_FORWARD:  gAnim->play(AnimId::LOOK_DOWN); break;
        case EventType::IMU_TILT_BACKWARD: gAnim->play(AnimId::LOOK_UP);   break;
        case EventType::IMU_TILT_RELEASE:  gAnim->play(AnimId::RETURN_TO_IDLE); break;
        case EventType::IMU_SHAKE:         gAnim->play(AnimId::SHAKE_REACTION); break;
        case EventType::IMU_STRONG_SHAKE:  gAnim->play(AnimId::SHOCKED); break;
        case EventType::IMU_FREE_FALL:     gAnim->play(AnimId::SCARED); break;
        case EventType::IMU_IMPACT:        gAnim->play(AnimId::STARTLED); break;
        case EventType::IMU_FALL:          gAnim->play(AnimId::FALL_REACTION); break;

        case EventType::TOUCH_1_SHORT:     gAnim->play(AnimId::PET_REACTION); break;
        case EventType::TOUCH_1_LONG:      gAnim->play(AnimId::WAKE_UP); break;
        case EventType::TOUCH_2_SHORT:     gAnim->play(AnimId::TASK_REACTION); break;
        case EventType::TOUCH_2_LONG:      gAnim->play(AnimId::TASK_SUCCESS); break;
        default: break;
    }
}

static void handleLine(String s) {
    s.trim();
    if (s.equalsIgnoreCase("raw")) {
        gRawUntil = millis() + 10000;
    } else if (s.equalsIgnoreCase("thresh")) {
        Serial.printf("movement   %.2f g\nshake      %.2f g (x%u reversals in %lu ms)\n"
                      "strong     %.2f g\nfree fall  %.2f g for %lu ms\n"
                      "impact     %.2f g within %lu ms of free fall\n"
                      "tilt       enter %.2f / exit %.2f, hold %lu ms\n",
                      Config::IMU_MOVEMENT_THRESHOLD,
                      Config::IMU_SHAKE_THRESHOLD,
                      (unsigned)Config::IMU_SHAKE_MIN_REVERSALS,
                      (unsigned long)Config::IMU_SHAKE_WINDOW_MS,
                      Config::IMU_STRONG_SHAKE_THRESHOLD,
                      Config::IMU_FREE_FALL_THRESHOLD,
                      (unsigned long)Config::IMU_FREE_FALL_MIN_MS,
                      Config::IMU_IMPACT_THRESHOLD,
                      (unsigned long)Config::IMU_FALL_IMPACT_WINDOW_MS,
                      Config::IMU_TILT_ENTER, Config::IMU_TILT_EXIT,
                      (unsigned long)Config::IMU_TILT_HOLD_MS);
    } else if (s.equalsIgnoreCase("level")) {
        Serial.println(F("Capturing level reference - keep the robot still..."));
        gImu.calibrateLevel();
        float rx, ry; gImu.levelReference(rx, ry);
        Serial.printf("level reference x=%.2f y=%.2f\n", rx, ry);
    } else if (s.equalsIgnoreCase("quiet")) {
        gBuzzer.setEnabled(!gBuzzer.isEnabled());
        Serial.printf("buzzer %s\n", gBuzzer.isEnabled() ? "on" : "off");
    } else if (s.length()) {
        Serial.println(F("commands: raw | thresh | level | quiet"));
    }
}

void setup() {
    BuzzerManager::silenceEarly();   // GPIO43 == U0TXD, must be claimed first

    DiagnosticsManager::init();
    LOG_INFO("BOOT", "=== STAGE 4: IMU EVENT DETECTION ===");

    gBuzzer.init();

    if (!gDisplay.init()) { LOG_ERROR("BOOT", "Display failed"); return; }
    gFace = new FaceRenderer(gDisplay.getDisplay());
    if (!gFace->init()) { LOG_ERROR("BOOT", "Canvas failed"); return; }

    randomSeed(esp_random());
    gAnim = new AnimationEngine(gFace);
    gAnim->init(Emotion::NEUTRAL);

    Serial.println(F("Touch calibration - hands off the pads..."));
    gTouch.init();

    // A missing IMU must not stop the robot working.
    if (!gImu.init()) {
        Serial.println(F("!! MPU6050 not detected - check SDA=GPIO5 SCL=GPIO6 and wiring"));
    }

    gAnim->play(AnimId::STARTUP);
    Serial.println(F("Ready. Tilt / shake / drop it. Commands: raw | thresh | level | quiet"));
}

void loop() {
    if (!gAnim) { delay(500); return; }

    while (Serial.available()) {
        char c = (char)Serial.read();
        if (c == '\n') { handleLine(gLine); gLine = ""; }
        else if (c != '\r' && gLine.length() < 32) gLine += c;
    }

    gTouch.update();
    gImu.update();

    RobotEvent ev;
    while (gEvents.pop(ev)) handleEvent(ev);

    gAnim->update();

    SoundId snd = gAnim->consumePendingSound();
    if (snd != SoundId::NONE) gBuzzer.play(snd);
    gBuzzer.update();

    uint32_t now = millis();
    IMUManager::Reading r = gImu.reading();

    if (now < gRawUntil && now - gLastRaw >= 100) {
        gLastRaw = now;
        Serial.printf("a=(%6.2f %6.2f %6.2f) g=(%6.2f %6.2f %6.2f) lin=%.2f tot=%.2f tilt=%s\n",
                      r.ax, r.ay, r.az, r.gravityX, r.gravityY, r.gravityZ,
                      r.linearMag, r.totalMag, gImu.tiltName());
    }

    static char overlay[24];
    if (gImu.ok()) {
        snprintf(overlay, sizeof(overlay), "%.2fg %s", r.linearMag, gImu.tiltName());
    } else {
        snprintf(overlay, sizeof(overlay), "NO IMU");
    }
    gFace->setOverlay(overlay);
}
