// ===========================================================================
// STAGE 3 VERIFICATION BUILD -- touch input + event queue + buzzer.
//
//   pio run -e touchtest -t upload -t monitor
//
// Face + animation + touch + buzzer. Still no IMU, no network, no state
// machine. Includes the buzzer specifically so you can confirm GPIO43 is
// SILENT at rest and only sounds when asked.
//
// Expected behaviour:
//   GPIO1 short  -> PET         -> pet_reaction  + pet sound
//   GPIO1 long   -> WAKE        -> wake_up       + wake sound
//   GPIO8 short  -> NEXT_TASK   -> task_reaction + task sound, index advances
//   GPIO8 long   -> TASK_ACTION -> task_success  + success sound
//
// The top line of the OLED shows live raw/baseline/deviation for both pads.
//
// Serial commands:
//   cal      re-learn the untouched baselines (hands off the pads!)
//   raw      dump raw readings continuously for 5 s
//   quiet    toggle the buzzer
//   beep     play a test sound
// ===========================================================================

#include <Arduino.h>

#include "../../src/animation/AnimationEngine.h"
#include "../../src/audio/BuzzerManager.h"
#include "../../src/config/RobotConfig.h"
#include "../../src/diagnostics/DiagnosticsManager.h"
#include "../../src/display/DisplayManager.h"
#include "../../src/face/FaceRenderer.h"
#include "../../src/input/TouchManager.h"
#include "../../src/robot/EventSystem.h"

static DisplayManager   gDisplay;
static FaceRenderer*    gFace = nullptr;
static AnimationEngine* gAnim = nullptr;
static EventSystem      gEvents;
static TouchManager     gTouch(&gEvents);
static BuzzerManager    gBuzzer;

static uint8_t  gTaskIndex = 0;
static uint32_t gRawUntil = 0;
static uint32_t gLastStatus = 0;
static String   gLine;

static void handleEvent(const RobotEvent& ev) {
    Serial.printf("[EVENT] %s (held %ld ms)\n", eventName(ev.type), (long)ev.intPayload);

    switch (ev.type) {
        case EventType::TOUCH_1_SHORT:            // PET
            gAnim->play(AnimId::PET_REACTION);
            break;
        case EventType::TOUCH_1_LONG:             // WAKE
            gAnim->play(AnimId::WAKE_UP);
            break;
        case EventType::TOUCH_2_SHORT:            // NEXT_TASK
            gTaskIndex = (uint8_t)((gTaskIndex + 1) % Config::TASK_COUNT);
            Serial.printf("        task index -> %u/%u\n", gTaskIndex, Config::TASK_COUNT);
            gAnim->play(AnimId::TASK_REACTION);
            break;
        case EventType::TOUCH_2_LONG:             // TASK_ACTION
            Serial.printf("        task action on index %u\n", gTaskIndex);
            gAnim->play(AnimId::TASK_SUCCESS);
            break;
        default:
            break;
    }
}

static void handleLine(String s) {
    s.trim();
    if (s.equalsIgnoreCase("cal")) {
        Serial.println(F("Recalibrating - do not touch the pads..."));
        gTouch.recalibrate();
        Serial.println(F("done"));
    } else if (s.equalsIgnoreCase("raw")) {
        gRawUntil = millis() + 5000;
    } else if (s.equalsIgnoreCase("quiet")) {
        gBuzzer.setEnabled(!gBuzzer.isEnabled());
        Serial.printf("buzzer %s\n", gBuzzer.isEnabled() ? "on" : "off");
    } else if (s.equalsIgnoreCase("beep")) {
        gBuzzer.play(SoundId::NOTIFICATION);
    } else if (s.length()) {
        Serial.println(F("commands: cal | raw | quiet | beep"));
    }
}

void setup() {
    // FIRST. GPIO43 is U0TXD and idles high out of reset; until this runs the
    // buzzer is being driven by the UART line.
    BuzzerManager::silenceEarly();

    DiagnosticsManager::init();
    LOG_INFO("BOOT", "=== STAGE 3: TOUCH + EVENTS + BUZZER ===");

    gBuzzer.init();

    if (!gDisplay.init()) { LOG_ERROR("BOOT", "Display failed"); return; }
    gFace = new FaceRenderer(gDisplay.getDisplay());
    if (!gFace->init()) { LOG_ERROR("BOOT", "Canvas failed"); return; }

    randomSeed(esp_random());
    gAnim = new AnimationEngine(gFace);
    gAnim->init(Emotion::NEUTRAL);

    Serial.println(F("Calibrating touch baselines - hands off the pads..."));
    gTouch.init();

    gEvents.setObserver([](const RobotEvent&) { /* Stage 6 forwards these to the PC */ });

    gAnim->play(AnimId::STARTUP);
    Serial.println(F("Ready. Touch GPIO1 / GPIO8. Commands: cal | raw | quiet | beep"));
}

void loop() {
    if (!gAnim) { delay(500); return; }

    while (Serial.available()) {
        char c = (char)Serial.read();
        if (c == '\n') { handleLine(gLine); gLine = ""; }
        else if (c != '\r' && gLine.length() < 32) gLine += c;
    }

    gTouch.update();

    RobotEvent ev;
    while (gEvents.pop(ev)) handleEvent(ev);

    gAnim->update();

    SoundId snd = gAnim->consumePendingSound();
    if (snd != SoundId::NONE) gBuzzer.play(snd);
    gBuzzer.update();

    uint32_t now = millis();

    TouchManager::ChannelDebug a = gTouch.debug(0);
    TouchManager::ChannelDebug b = gTouch.debug(1);

    if (now < gRawUntil && now - gLastStatus >= 200) {
        gLastStatus = now;
        Serial.printf("G1 raw=%-7lu base=%-9.1f dev=%.3f %s | G8 raw=%-7lu base=%-9.1f dev=%.3f %s\n",
                      (unsigned long)a.raw, a.baseline, a.deviation, a.pressed ? "DOWN" : "up  ",
                      (unsigned long)b.raw, b.baseline, b.deviation, b.pressed ? "DOWN" : "up  ");
    }

    // Live touch readout on the face, so the pads can be tuned without a PC.
    static char overlay[24];
    snprintf(overlay, sizeof(overlay), "%c%.2f %c%.2f",
             a.pressed ? '*' : '.', a.deviation,
             b.pressed ? '*' : '.', b.deviation);
    gFace->setOverlay(overlay);
}
