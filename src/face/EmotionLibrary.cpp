#include "EmotionLibrary.h"

#include <string.h>
#include <strings.h>

#include "../config/RobotConfig.h"

namespace {

const uint16_t COL_CYAN   = rgb565(0, 225, 255);
const uint16_t COL_WHITE  = rgb565(210, 250, 255);
const uint16_t COL_DIM    = rgb565(0, 110, 135);
const uint16_t COL_DEEP   = rgb565(0, 60, 85);
const uint16_t COL_RED    = rgb565(255, 70, 50);
const uint16_t COL_PINK   = rgb565(255, 95, 150);
const uint16_t COL_WARM   = rgb565(255, 140, 120);
const uint16_t COL_PALE   = rgb565(150, 200, 255);
const uint16_t COL_AMBER  = rgb565(255, 190, 60);
const uint16_t COL_BLACK  = 0x0000;

EyeParams baseEye() {
    EyeParams e;
    e.w = 36.0f;
    e.h = 42.0f;
    e.radiusTop = 13.0f;
    e.radiusBottom = 13.0f;
    e.topArc = 0.0f;
    e.bottomArc = 0.0f;
    e.lidTilt = 0.0f;
    e.upperLid = 0.0f;
    e.lowerLid = 0.0f;
    e.offsetX = 0.0f;
    e.offsetY = 0.0f;
    e.pupilR = 0.0f;
    e.pupilX = 0.0f;
    e.pupilY = 0.0f;
    e.highlightR = 4.0f;
    e.highlightX = -8.0f;
    e.highlightY = -11.0f;
    return e;
}

BrowParams baseBrow() {
    BrowParams b;
    b.visible = 0.0f;      // most emotions read better with no brows at all
    b.offsetY = 6.0f;
    b.angle = 0.0f;
    b.thickness = 4.0f;
    b.length = 1.0f;
    b.arc = 1.0f;
    return b;
}

MouthParams baseMouth() {
    MouthParams m;
    m.visible = 0.0f;
    m.y = 80.0f;
    m.w = 24.0f;
    m.openH = 0.0f;
    m.curve = 0.0f;
    m.thickness = 3.0f;
    return m;
}

// Applies the same value to both eyes / both brows, so emotion definitions stay
// short and only spell out the asymmetries that matter.
#define BOTH_EYES(field, value)  do { f.left.field = (value); f.right.field = (value); } while (0)
#define BOTH_BROWS(field, value) do { f.browLeft.field = (value); f.browRight.field = (value); } while (0)

const char* const kNames[] = {
    "neutral", "happy", "sad", "angry", "sleepy", "surprised", "curious",
    "confused", "excited", "scared", "shy", "proud", "thinking", "focused",
    "love", "bored", "tired", "embarrassed", "asleep"
};
static_assert(sizeof(kNames) / sizeof(kNames[0]) == (size_t)Emotion::_COUNT,
              "Emotion name table is out of sync with the Emotion enum");

} // namespace

FaceParams Emotions::neutral() {
    FaceParams f;
    f.left = baseEye();
    f.right = baseEye();
    f.browLeft = baseBrow();
    f.browRight = baseBrow();
    f.mouth = baseMouth();
    f.spacing = 32.0f;
    f.baseY = 46.0f;
    f.scale = 1.0f;
    f.gazeX = 0.0f;
    f.gazeY = 0.0f;
    f.offsetX = 0.0f;
    f.offsetY = 0.0f;
    f.blink = 0.0f;
    f.eyeColor = COL_CYAN;
    f.pupilColor = COL_BLACK;
    f.bgColor = COL_BLACK;
    return f;
}

FaceParams Emotions::get(Emotion e) {
    FaceParams f = neutral();

    switch (e) {
        case Emotion::NEUTRAL:
            break;

        case Emotion::HAPPY:
            // Thick arc curving upward: the classic "happy eye".
            BOTH_EYES(h, 30.0f);
            BOTH_EYES(topArc, 6.0f);
            BOTH_EYES(bottomArc, 14.0f);
            BOTH_EYES(lowerLid, 0.20f);
            BOTH_EYES(radiusTop, 15.0f);
            BOTH_EYES(radiusBottom, 15.0f);
            BOTH_EYES(highlightR, 5.0f);
            BOTH_EYES(highlightY, -6.0f);
            f.baseY -= 2.0f;
            f.mouth.visible = 1.0f;
            f.mouth.w = 34.0f;
            f.mouth.curve = 6.0f;
            f.mouth.thickness = 4.0f;
            break;

        case Emotion::SAD:
            // Outer corners of the lids drop, bottom edge droops, gaze falls.
            BOTH_EYES(h, 40.0f);
            BOTH_EYES(upperLid, 0.30f);
            BOTH_EYES(lidTilt, -7.0f);
            BOTH_EYES(bottomArc, -3.0f);
            BOTH_EYES(highlightY, -4.0f);
            BOTH_BROWS(visible, 1.0f);
            BOTH_BROWS(angle, -6.0f);   // inner ends raised
            BOTH_BROWS(offsetY, 5.0f);
            BOTH_BROWS(arc, 0.0f);
            f.gazeY = 5.0f;
            f.baseY += 4.0f;
            f.eyeColor = COL_PALE;
            f.mouth.visible = 0.9f;
            f.mouth.w = 22.0f;
            f.mouth.curve = -5.0f;
            break;

        case Emotion::ANGRY:
            // Inner lid corners drive down hard; square-off the top corners.
            BOTH_EYES(h, 36.0f);
            BOTH_EYES(upperLid, 0.26f);
            BOTH_EYES(lidTilt, 11.0f);
            BOTH_EYES(radiusTop, 5.0f);
            BOTH_EYES(bottomArc, 2.0f);
            BOTH_EYES(highlightR, 0.0f);
            BOTH_BROWS(visible, 1.0f);
            BOTH_BROWS(angle, 9.0f);    // inner ends driven down
            BOTH_BROWS(thickness, 5.0f);
            BOTH_BROWS(offsetY, 3.0f);
            BOTH_BROWS(arc, 0.0f);
            f.eyeColor = COL_RED;
            f.mouth.visible = 1.0f;
            f.mouth.w = 24.0f;
            f.mouth.curve = -4.0f;
            f.mouth.thickness = 4.0f;
            break;

        case Emotion::SLEEPY:
            BOTH_EYES(h, 42.0f);
            BOTH_EYES(upperLid, 0.62f);
            BOTH_EYES(lowerLid, 0.05f);
            BOTH_EYES(lidTilt, -3.0f);
            BOTH_EYES(radiusTop, 8.0f);
            BOTH_EYES(highlightR, 0.0f);
            f.gazeY = 3.0f;
            f.baseY += 3.0f;
            f.eyeColor = COL_DIM;
            break;

        case Emotion::SURPRISED:
            // Everything opens: bigger, rounder, pupils contract.
            BOTH_EYES(w, 40.0f);
            BOTH_EYES(h, 48.0f);
            BOTH_EYES(radiusTop, 20.0f);
            BOTH_EYES(radiusBottom, 20.0f);
            BOTH_EYES(pupilR, 7.0f);
            BOTH_EYES(highlightR, 4.0f);
            BOTH_EYES(highlightX, -10.0f);
            BOTH_EYES(highlightY, -13.0f);
            BOTH_BROWS(visible, 1.0f);
            BOTH_BROWS(offsetY, 10.0f);
            BOTH_BROWS(arc, 4.0f);
            BOTH_BROWS(angle, -2.0f);
            f.scale = 1.08f;
            f.mouth.visible = 1.0f;
            f.mouth.w = 16.0f;
            f.mouth.openH = 12.0f;
            break;

        case Emotion::CURIOUS:
            // Deliberately asymmetric: one eye open wide, one brow up, gaze off
            // to the side.
            f.left.h = 46.0f;
            f.left.offsetY = -3.0f;
            f.right.h = 36.0f;
            f.right.upperLid = 0.18f;
            f.right.offsetY = 3.0f;
            BOTH_EYES(pupilR, 6.0f);
            f.browRight.visible = 1.0f;
            f.browRight.offsetY = 9.0f;
            f.browRight.arc = 3.0f;
            f.gazeX = 7.0f;
            break;

        case Emotion::CONFUSED:
            f.left.upperLid = 0.35f;
            f.left.lidTilt = 5.0f;
            f.right.h = 44.0f;
            f.right.upperLid = 0.05f;
            f.right.lidTilt = -4.0f;
            BOTH_EYES(pupilR, 5.0f);
            f.browLeft.visible = 1.0f;
            f.browLeft.angle = 5.0f;
            f.browLeft.offsetY = 4.0f;
            f.browRight.visible = 1.0f;
            f.browRight.offsetY = 11.0f;
            f.browRight.arc = 5.0f;
            f.browRight.angle = -3.0f;
            f.gazeX = -5.0f;
            f.gazeY = -3.0f;
            break;

        case Emotion::EXCITED:
            BOTH_EYES(w, 38.0f);
            BOTH_EYES(h, 46.0f);
            BOTH_EYES(radiusTop, 19.0f);
            BOTH_EYES(radiusBottom, 19.0f);
            BOTH_EYES(bottomArc, 4.0f);
            BOTH_EYES(highlightR, 6.0f);
            BOTH_EYES(highlightX, -9.0f);
            BOTH_EYES(highlightY, -11.0f);
            f.scale = 1.10f;
            f.baseY -= 3.0f;
            f.eyeColor = COL_WHITE;
            f.mouth.visible = 1.0f;
            f.mouth.w = 24.0f;
            f.mouth.openH = 10.0f;
            f.mouth.curve = 4.0f;
            break;

        case Emotion::SCARED:
            // Wide and tall with tiny pupils -- the "whites of the eyes" look.
            BOTH_EYES(w, 38.0f);
            BOTH_EYES(h, 50.0f);
            BOTH_EYES(radiusTop, 18.0f);
            BOTH_EYES(radiusBottom, 18.0f);
            BOTH_EYES(pupilR, 4.0f);
            BOTH_EYES(highlightR, 3.0f);
            BOTH_BROWS(visible, 1.0f);
            BOTH_BROWS(angle, -8.0f);
            BOTH_BROWS(offsetY, 9.0f);
            f.gazeY = -4.0f;
            f.baseY -= 2.0f;
            f.eyeColor = COL_PALE;
            f.mouth.visible = 1.0f;
            f.mouth.w = 14.0f;
            f.mouth.openH = 8.0f;
            f.mouth.curve = -3.0f;
            break;

        case Emotion::SHY:
            BOTH_EYES(w, 32.0f);
            BOTH_EYES(h, 30.0f);
            BOTH_EYES(upperLid, 0.15f);
            BOTH_EYES(lowerLid, 0.30f);
            BOTH_EYES(bottomArc, 8.0f);
            BOTH_EYES(highlightR, 3.0f);
            f.gazeX = -8.0f;
            f.gazeY = 4.0f;
            f.baseY += 3.0f;
            f.eyeColor = COL_PINK;
            f.mouth.visible = 0.8f;
            f.mouth.w = 14.0f;
            f.mouth.curve = 2.0f;
            break;

        case Emotion::PROUD:
            // Smug thin arcs, chin up, brows lifted.
            BOTH_EYES(h, 24.0f);
            BOTH_EYES(topArc, 10.0f);
            BOTH_EYES(bottomArc, 10.0f);
            BOTH_EYES(upperLid, 0.10f);
            BOTH_EYES(radiusTop, 12.0f);
            BOTH_EYES(radiusBottom, 12.0f);
            BOTH_EYES(highlightR, 0.0f);
            BOTH_BROWS(visible, 1.0f);
            BOTH_BROWS(offsetY, 9.0f);
            BOTH_BROWS(arc, 2.0f);
            BOTH_BROWS(angle, -2.0f);
            f.baseY -= 4.0f;
            f.eyeColor = COL_AMBER;
            f.mouth.visible = 1.0f;
            f.mouth.w = 22.0f;
            f.mouth.curve = 5.0f;
            f.mouth.thickness = 4.0f;
            break;

        case Emotion::THINKING:
            // Gaze parked up and to one side, one brow cocked.
            BOTH_EYES(upperLid, 0.25f);
            BOTH_EYES(pupilR, 6.0f);
            f.left.upperLid = 0.32f;
            f.browLeft.visible = 1.0f;
            f.browLeft.offsetY = 4.0f;
            f.browLeft.angle = 3.0f;
            f.browRight.visible = 1.0f;
            f.browRight.offsetY = 11.0f;
            f.browRight.arc = 4.0f;
            f.gazeX = -9.0f;
            f.gazeY = -7.0f;
            f.mouth.visible = 0.7f;
            f.mouth.w = 12.0f;
            break;

        case Emotion::FOCUSED:
            // Narrow, square, symmetrical, locked forward.
            BOTH_EYES(h, 30.0f);
            BOTH_EYES(upperLid, 0.22f);
            BOTH_EYES(lowerLid, 0.10f);
            BOTH_EYES(radiusTop, 5.0f);
            BOTH_EYES(radiusBottom, 5.0f);
            BOTH_EYES(pupilR, 5.0f);
            BOTH_EYES(highlightR, 0.0f);
            BOTH_BROWS(visible, 1.0f);
            BOTH_BROWS(angle, 2.0f);
            BOTH_BROWS(offsetY, 3.0f);
            BOTH_BROWS(arc, 0.0f);
            f.eyeColor = COL_WHITE;
            break;

        case Emotion::LOVE:
            BOTH_EYES(h, 32.0f);
            BOTH_EYES(topArc, 11.0f);
            BOTH_EYES(bottomArc, 11.0f);
            BOTH_EYES(radiusTop, 16.0f);
            BOTH_EYES(radiusBottom, 16.0f);
            BOTH_EYES(highlightR, 6.0f);
            BOTH_EYES(highlightX, -7.0f);
            BOTH_EYES(highlightY, -3.0f);
            f.scale = 1.05f;
            f.eyeColor = COL_PINK;
            f.mouth.visible = 1.0f;
            f.mouth.w = 30.0f;
            f.mouth.curve = 6.0f;
            f.mouth.thickness = 4.0f;
            break;

        case Emotion::BORED:
            // Flat-topped deadpan slits, staring off to the side.
            BOTH_EYES(h, 34.0f);
            BOTH_EYES(upperLid, 0.45f);
            BOTH_EYES(lowerLid, 0.05f);
            BOTH_EYES(radiusTop, 3.0f);
            BOTH_EYES(radiusBottom, 3.0f);
            BOTH_EYES(highlightR, 0.0f);
            f.gazeX = 8.0f;
            f.eyeColor = COL_DIM;
            f.mouth.visible = 0.8f;
            f.mouth.w = 18.0f;
            f.mouth.curve = -1.0f;
            break;

        case Emotion::TIRED:
            BOTH_EYES(h, 40.0f);
            BOTH_EYES(upperLid, 0.55f);
            BOTH_EYES(lowerLid, 0.15f);
            BOTH_EYES(lidTilt, -4.0f);
            BOTH_EYES(highlightR, 0.0f);
            BOTH_BROWS(visible, 1.0f);
            BOTH_BROWS(angle, -5.0f);
            BOTH_BROWS(offsetY, 4.0f);
            BOTH_BROWS(thickness, 3.0f);
            BOTH_BROWS(arc, 0.0f);
            f.gazeY = 3.0f;
            f.baseY += 4.0f;
            f.eyeColor = COL_DIM;
            f.mouth.visible = 0.8f;
            f.mouth.w = 16.0f;
            f.mouth.curve = -3.0f;
            break;

        case Emotion::EMBARRASSED:
            BOTH_EYES(h, 34.0f);
            BOTH_EYES(upperLid, 0.35f);
            BOTH_EYES(lowerLid, 0.25f);
            BOTH_EYES(bottomArc, 5.0f);
            BOTH_EYES(highlightR, 3.0f);
            BOTH_BROWS(visible, 1.0f);
            BOTH_BROWS(angle, -6.0f);
            BOTH_BROWS(offsetY, 5.0f);
            BOTH_BROWS(arc, 0.0f);
            f.gazeX = -6.0f;
            f.gazeY = 5.0f;
            f.baseY += 2.0f;
            f.eyeColor = COL_WARM;
            f.mouth.visible = 0.9f;
            f.mouth.w = 16.0f;
            f.mouth.curve = -2.0f;
            break;

        case Emotion::ASLEEP:
            // Lids meet, but the residual arc keeps them gently curved rather
            // than a dead straight line.
            BOTH_EYES(h, 40.0f);
            BOTH_EYES(upperLid, 0.46f);
            BOTH_EYES(lowerLid, 0.46f);
            BOTH_EYES(topArc, 5.0f);
            BOTH_EYES(bottomArc, 5.0f);
            BOTH_EYES(highlightR, 0.0f);
            f.baseY += 3.0f;
            f.eyeColor = COL_DEEP;
            break;

        case Emotion::_COUNT:
            break;
    }

    return f;
}

const char* Emotions::name(Emotion e) {
    uint8_t i = (uint8_t)e;
    if (i >= (uint8_t)Emotion::_COUNT) return "neutral";
    return kNames[i];
}

bool Emotions::fromName(const char* s, Emotion& out) {
    if (!s || !*s) return false;
    for (uint8_t i = 0; i < (uint8_t)Emotion::_COUNT; i++) {
        if (strcasecmp(s, kNames[i]) == 0) {
            out = (Emotion)i;
            return true;
        }
    }
    return false;
}

Emotions::EmotionDynamics Emotions::dynamics(Emotion e) {
    EmotionDynamics d{1.0f, 1.0f, 1.0f, 1.2f, 3800.0f};

    switch (e) {
        case Emotion::HAPPY:
            d = {0.85f, 0.85f, 0.9f, 1.8f, 3000.0f};
            break;
        case Emotion::EXCITED:
            d = {0.6f, 0.7f, 0.5f, 3.0f, 1500.0f};
            break;
        case Emotion::LOVE:
            d = {0.9f, 1.0f, 1.1f, 2.4f, 2600.0f};
            break;
        case Emotion::SAD:
        case Emotion::TIRED:
            d = {1.6f, 1.9f, 2.0f, 0.8f, 5200.0f};
            break;
        case Emotion::SLEEPY:
            d = {1.2f, 2.6f, 2.4f, 0.6f, 6000.0f};
            break;
        case Emotion::ASLEEP:
            d = {6.0f, 3.0f, 6.0f, 1.0f, 6500.0f};
            break;
        case Emotion::ANGRY:
            d = {1.5f, 0.6f, 1.6f, 1.0f, 2200.0f};
            break;
        case Emotion::FOCUSED:
            d = {2.0f, 0.8f, 2.6f, 0.7f, 4200.0f};
            break;
        case Emotion::SURPRISED:
        case Emotion::SCARED:
            d = {2.2f, 0.5f, 1.4f, 1.4f, 1400.0f};
            break;
        case Emotion::CURIOUS:
        case Emotion::CONFUSED:
        case Emotion::THINKING:
            d = {0.8f, 1.0f, 0.55f, 1.2f, 3400.0f};
            break;
        case Emotion::BORED:
            d = {1.4f, 1.5f, 0.7f, 0.9f, 5000.0f};
            break;
        case Emotion::SHY:
        case Emotion::EMBARRASSED:
            d = {0.7f, 1.1f, 0.8f, 1.6f, 2800.0f};
            break;
        default:
            break;
    }
    return d;
}
