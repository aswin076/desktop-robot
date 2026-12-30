// ===========================================================================
// STAGE 2 VERIFICATION BUILD -- animation engine + animation library.
//
//   pio run -e animtest -t upload -t monitor
//
// Face engine plus animation engine only: still no sensors, no network, no
// state machine. Anything wrong here is an animation bug.
//
// Two modes, toggled by typing `auto` / `manual` into the serial monitor:
//
//   AUTO   (default) walks the whole 60-animation library in order, announcing
//          each one, so you can confirm all 60 are real and distinguishable.
//
//   MANUAL sits idle -- breathing, blinking, spontaneous glances -- so you can
//          judge whether the robot feels alive when nothing is happening.
//
// Serial commands (newline terminated):
//   <animation_name>   play that animation, e.g.  pet_reaction
//   m <animation_name> play it mirrored
//   e <emotion_name>   set the resting emotion,  e.g.  e sad
//   auto | manual      switch mode
//   idle on | idle off toggle the idle scheduler
//   list               print every animation and emotion name
// ===========================================================================

#include <Arduino.h>

#include "../../src/animation/AnimationEngine.h"
#include "../../src/config/RobotConfig.h"
#include "../../src/diagnostics/DiagnosticsManager.h"
#include "../../src/display/DisplayManager.h"
#include "../../src/face/FaceRenderer.h"

static DisplayManager  gDisplay;
static FaceRenderer*   gFace = nullptr;
static AnimationEngine* gAnim = nullptr;

static bool     gAutoMode = true;
static uint8_t  gAutoIndex = 0;
static uint32_t gAutoNext = 0;

static String   gLine;
static uint32_t gLastReport = 0;

static void printList() {
    Serial.println(F("--- animations ---"));
    for (uint8_t i = 0; i < AnimLib::count(); i++) {
        Serial.printf("%2u %-24s", i + 1, AnimLib::name((AnimId)i));
        if ((i % 3) == 2) Serial.println();
    }
    Serial.println();
    Serial.println(F("--- emotions ---"));
    for (uint8_t i = 0; i < (uint8_t)Emotion::_COUNT; i++) {
        Serial.printf("%-14s", Emotions::name((Emotion)i));
        if ((i % 5) == 4) Serial.println();
    }
    Serial.println();
}

static void handleLine(String s) {
    s.trim();
    if (s.length() == 0) return;

    if (s.equalsIgnoreCase("auto")) {
        gAutoMode = true;
        gAutoIndex = 0;
        gAutoNext = 0;
        Serial.println(F("[MODE] auto"));
        return;
    }
    if (s.equalsIgnoreCase("manual")) {
        gAutoMode = false;
        Serial.println(F("[MODE] manual - watching idle behaviour"));
        return;
    }
    if (s.equalsIgnoreCase("list")) { printList(); return; }
    if (s.equalsIgnoreCase("idle on"))  { gAnim->setIdleEnabled(true);  Serial.println(F("[IDLE] on"));  return; }
    if (s.equalsIgnoreCase("idle off")) { gAnim->setIdleEnabled(false); Serial.println(F("[IDLE] off")); return; }

    if (s.startsWith("e ")) {
        Emotion e;
        String n = s.substring(2);
        n.trim();
        if (Emotions::fromName(n.c_str(), e)) {
            gAnim->setEmotion(e, 500);
            Serial.printf("[EMOTION] %s\n", Emotions::name(e));
        } else {
            Serial.printf("[ERR] unknown emotion '%s'\n", n.c_str());
        }
        return;
    }

    bool mirrored = false;
    if (s.startsWith("m ")) {
        mirrored = true;
        s = s.substring(2);
        s.trim();
    }

    gAutoMode = false;
    if (gAnim->playByName(s.c_str(), mirrored)) {
        Serial.printf("[PLAY] %s%s\n", s.c_str(), mirrored ? " (mirrored)" : "");
    } else {
        Serial.printf("[ERR] unknown or refused animation '%s'\n", s.c_str());
    }
}

void setup() {
    DiagnosticsManager::init();
    LOG_INFO("BOOT", "=== STAGE 2: ANIMATION ENGINE TEST ===");

    if (!gDisplay.init()) {
        LOG_ERROR("BOOT", "Display init failed - halting");
        return;
    }

    gFace = new FaceRenderer(gDisplay.getDisplay());
    if (!gFace->init()) {
        LOG_ERROR("BOOT", "Face canvas alloc failed - halting");
        return;
    }
    gFace->setShowFps(true);

    randomSeed(esp_random());

    gAnim = new AnimationEngine(gFace);
    gAnim->init(Emotion::NEUTRAL);
    gAnim->play(AnimId::STARTUP);

    Serial.println(F("Type 'list' for names, 'manual' to watch idle behaviour."));
    LOG_INFO("BOOT", String("Free heap: ") + ESP.getFreeHeap());
}

void loop() {
    if (!gAnim) { delay(500); return; }

    while (Serial.available()) {
        char c = (char)Serial.read();
        if (c == '\n') {
            handleLine(gLine);
            gLine = "";
        } else if (c != '\r') {
            if (gLine.length() < 64) gLine += c;
        }
    }

    uint32_t now = millis();

    // Walk the library, waiting for each animation to actually finish rather
    // than cutting it off on a fixed timer.
    if (gAutoMode && !gAnim->isPlaying() && now >= gAutoNext) {
        AnimId id = (AnimId)gAutoIndex;
        Serial.printf("[%2u/%u] %s\n", gAutoIndex + 1, AnimLib::count(), AnimLib::name(id));
        gAnim->play(id);

        // The looping ones never end on their own; give them a fixed slice.
        if (AnimLib::get(id).loop) gAutoNext = now + 6000;
        else gAutoNext = now + 400;

        gAutoIndex = (uint8_t)((gAutoIndex + 1) % AnimLib::count());
    }
    if (gAutoMode && AnimLib::get((AnimId)((gAutoIndex + AnimLib::count() - 1) % AnimLib::count())).loop
        && now >= gAutoNext && gAnim->isPlaying()) {
        gAnim->stop();
    }

    gAnim->update();

    // The engine hands sounds off rather than driving the buzzer itself; the
    // real runtime plays them. Here we just show that they fire.
    SoundId snd = gAnim->consumePendingSound();
    if (snd != SoundId::NONE) Serial.printf("      sound: %s\n", soundName(snd));

    if (now - gLastReport >= 5000) {
        gLastReport = now;
        LOG_INFO("FPS", String(gAnim->getFps(), 1) + " fps, heap " + ESP.getFreeHeap()
                        + ", emotion " + Emotions::name(gAnim->getEmotion()));
    }
}
