#ifndef FACE_PARAMS_H
#define FACE_PARAMS_H

#include <Arduino.h>

// ---------------------------------------------------------------------------
// Composable expression model.
//
// There are NO per-emotion drawing functions and no shape enums. Every visual
// property of the face is a float, so ANY two faces can be interpolated
// component-wise and the result is always a valid face. An "emotion" is just a
// named set of these numbers (see EmotionLibrary).
//
// Coordinate space is display pixels. The renderer mirrors the right eye, so
// signed params (lidTilt, browAngle) are always expressed as
// "positive = toward the INNER corner", regardless of which eye.
// ---------------------------------------------------------------------------

inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

struct EyeParams {
    // Box geometry
    float w;             // full width in px
    float h;             // full height in px
    float radiusTop;     // top corner radius in px
    float radiusBottom;  // bottom corner radius in px

    // Edge curvature. Positive bows that edge UPWARD at the eye's centre.
    // topArc == bottomArc gives a banana/arc eye; bottomArc alone gives the
    // classic "^" happy squint.
    float topArc;
    float bottomArc;

    // Upper-lid angle in px of vertical drop, measured at the inner corner.
    // Positive = inner corner lower  -> angry / determined
    // Negative = outer corner lower  -> sad / worried
    float lidTilt;

    // Lids, as a fraction of h eaten from the top / bottom. 0 = wide open.
    float upperLid;
    float lowerLid;

    // Per-eye offset from its base centre (asymmetry, curious head-cock, etc.)
    float offsetX;
    float offsetY;

    // Pupil. pupilR <= 0 disables it entirely (solid eye).
    float pupilR;
    float pupilX;
    float pupilY;

    // Specular highlight ("sparkle"). highlightR <= 0 disables.
    float highlightR;
    float highlightX;
    float highlightY;
};

struct BrowParams {
    // Rendered only when (thickness * visible) is large enough to see.
    float visible;    // 0..1, interpolatable fade in/out
    float offsetY;    // px above the eye's top edge
    float angle;      // px of drop at the inner end. + = angry, - = sad/worried
    float thickness;  // px
    float length;     // fraction of eye width, 0..1.4
    float arc;        // px, positive bows the brow upward at its centre
};

struct MouthParams {
    float visible;    // 0..1
    float y;          // absolute y centre in px
    float w;          // px
    float openH;      // px; 0 = a line/arc, >0 = an open ellipse
    float curve;      // px; + = smile, - = frown
    float thickness;  // px, used when openH == 0
};

struct FaceParams {
    EyeParams  left;
    EyeParams  right;
    BrowParams browLeft;
    BrowParams browRight;
    MouthParams mouth;

    float spacing;   // px from face centre to each eye centre
    float baseY;     // px, vertical centre of both eyes
    float scale;     // uniform scale about the face centre

    // Gaze shifts the pupils a lot and the eye bodies a little, which reads as
    // "looking" rather than "the whole face slid sideways".
    float gazeX;
    float gazeY;

    // Whole-face translation (breathing, bounce, recoil).
    float offsetX;
    float offsetY;

    // Blink is a separate overlay so it can ride on top of any expression
    // without destroying it. 0 = open, 1 = shut.
    float blink;

    uint16_t eyeColor;
    uint16_t pupilColor;
    uint16_t bgColor;
};

// Component-wise interpolation. Because nothing is discrete, this is always
// well defined -- there is no "swap the shape at 50%" discontinuity.
EyeParams   lerpEye(const EyeParams& a, const EyeParams& b, float t);
BrowParams  lerpBrow(const BrowParams& a, const BrowParams& b, float t);
MouthParams lerpMouth(const MouthParams& a, const MouthParams& b, float t);
FaceParams  lerpFace(const FaceParams& a, const FaceParams& b, float t);

// Interpolates in RGB565 channel space.
uint16_t lerpColor(uint16_t a, uint16_t b, float t);

#endif // FACE_PARAMS_H
