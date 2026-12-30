// ===========================================================================
// STAGE 1 VERIFICATION BUILD -- face engine only.
//
//   pio run -e facetest -t upload -t monitor
//
// Nothing else is compiled in: no runtime, no network, no sensors. If the face
// looks wrong here, the problem is in the renderer or the emotion table and
// nowhere else.
//
// What it does:
//   * Cycles through every emotion, holding each for HOLD_MS.
//   * Interpolates between them so you can judge transition smoothness.
//   * Blinks on a randomised schedule.
//   * Prints and displays a MEASURED frame rate.
//   * Names the current emotion in the corner.
// ===========================================================================

#include <Arduino.h>

#include "../../src/config/RobotConfig.h"
#include "../../src/core/Easing.h"
#include "../../src/diagnostics/DiagnosticsManager.h"
#include "../../src/display/DisplayManager.h"
#include "../../src/face/EmotionLibrary.h"
#include "../../src/face/FaceRenderer.h"

static DisplayManager gDisplay;
static FaceRenderer* gFace = nullptr;

static const uint32_t HOLD_MS       = 2600;
static const uint32_t TRANSITION_MS = 550;

static FaceParams gFrom;
static FaceParams gTo;
static Emotion    gCurrent = Emotion::NEUTRAL;
static uint8_t    gIndex   = 0;
static uint32_t   gPhaseStart = 0;
static bool       gTransitioning = true;

static bool     gBlinking = false;
static uint32_t gBlinkStart = 0;
static uint32_t gNextBlink = 0;

static uint32_t gLastFrame = 0;
static uint32_t gFrameCount = 0;
static uint32_t gLastReport = 0;

void setup() {
    DiagnosticsManager::init();
    LOG_INFO("BOOT", "=== STAGE 1: FACE ENGINE TEST ===");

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

    gFrom = Emotions::get(Emotion::NEUTRAL);
    gTo   = gFrom;
    gPhaseStart = millis();
    gNextBlink  = millis() + 1500;

    LOG_INFO("BOOT", String("Free heap after face alloc: ") + ESP.getFreeHeap());
}

void loop() {
    uint32_t now = millis();

    if (!gFace || !gFace->ready()) {
        delay(500);
        return;
    }

    // Frame pacing.
    if (now - gLastFrame < Config::FRAME_INTERVAL_MS) return;
    gLastFrame = now;
    gFrameCount++;

    // ---- emotion cycling -------------------------------------------------
    uint32_t phase = now - gPhaseStart;
    float mix = 1.0f;

    if (gTransitioning) {
        if (phase >= TRANSITION_MS) {
            gTransitioning = false;
            gPhaseStart = now;
            mix = 1.0f;
        } else {
            mix = Ease::apply(Easing::EASE_IN_OUT, (float)phase / TRANSITION_MS);
        }
    } else if (phase >= HOLD_MS) {
        gFrom = lerpFace(gFrom, gTo, 1.0f);
        gIndex = (uint8_t)((gIndex + 1) % (uint8_t)Emotion::_COUNT);
        gCurrent = (Emotion)gIndex;
        gTo = Emotions::get(gCurrent);
        gTransitioning = true;
        gPhaseStart = now;
        mix = 0.0f;
        LOG_INFO("FACE", String("-> ") + Emotions::name(gCurrent));
    }

    FaceParams face = lerpFace(gFrom, gTo, mix);

    // ---- breathing -------------------------------------------------------
    Emotions::EmotionDynamics dyn = Emotions::dynamics(gCurrent);
    float breath = sinf((float)now * 2.0f * PI / dyn.breathPeriodMs);
    face.offsetY += breath * dyn.breathAmplitude;

    // ---- blinking --------------------------------------------------------
    if (gBlinking) {
        uint32_t bt = now - gBlinkStart;
        uint32_t closeMs = (uint32_t)(Config::BLINK_CLOSE_MS * dyn.blinkSpeedScale);
        uint32_t openMs  = (uint32_t)(Config::BLINK_OPEN_MS * dyn.blinkSpeedScale);
        if (bt < closeMs) {
            face.blink = Ease::apply(Easing::EASE_IN, (float)bt / closeMs);
        } else if (bt < closeMs + openMs) {
            face.blink = 1.0f - Ease::apply(Easing::EASE_OUT, (float)(bt - closeMs) / openMs);
        } else {
            gBlinking = false;
            gNextBlink = now + (uint32_t)(random(Config::BLINK_MIN_INTERVAL_MS,
                                                Config::BLINK_MAX_INTERVAL_MS)
                                          * dyn.blinkIntervalScale);
        }
    } else if (now >= gNextBlink) {
        gBlinking = true;
        gBlinkStart = now;
    }

    gFace->setOverlay(Emotions::name(gCurrent));
    gFace->render(face);

    // ---- measured frame rate --------------------------------------------
    if (now - gLastReport >= 2000) {
        float fps = gFrameCount * 1000.0f / (now - gLastReport);
        LOG_INFO("FPS", String("measured ") + String(fps, 1) + " fps, heap " + ESP.getFreeHeap());
        gFrameCount = 0;
        gLastReport = now;
    }
}
