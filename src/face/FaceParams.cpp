#include "FaceParams.h"
#include "../core/Easing.h"

using Ease::lerp;

uint16_t lerpColor(uint16_t a, uint16_t b, float t) {
    if (a == b) return a;
    int ar = (a >> 11) & 0x1F, ag = (a >> 5) & 0x3F, ab = a & 0x1F;
    int br = (b >> 11) & 0x1F, bg = (b >> 5) & 0x3F, bb = b & 0x1F;
    int r = (int)lroundf(lerp((float)ar, (float)br, t));
    int g = (int)lroundf(lerp((float)ag, (float)bg, t));
    int bl = (int)lroundf(lerp((float)ab, (float)bb, t));
    return (uint16_t)((r << 11) | (g << 5) | bl);
}

EyeParams lerpEye(const EyeParams& a, const EyeParams& b, float t) {
    EyeParams o;
    o.w            = lerp(a.w, b.w, t);
    o.h            = lerp(a.h, b.h, t);
    o.radiusTop    = lerp(a.radiusTop, b.radiusTop, t);
    o.radiusBottom = lerp(a.radiusBottom, b.radiusBottom, t);
    o.topArc       = lerp(a.topArc, b.topArc, t);
    o.bottomArc    = lerp(a.bottomArc, b.bottomArc, t);
    o.lidTilt      = lerp(a.lidTilt, b.lidTilt, t);
    o.upperLid     = lerp(a.upperLid, b.upperLid, t);
    o.lowerLid     = lerp(a.lowerLid, b.lowerLid, t);
    o.offsetX      = lerp(a.offsetX, b.offsetX, t);
    o.offsetY      = lerp(a.offsetY, b.offsetY, t);
    o.pupilR       = lerp(a.pupilR, b.pupilR, t);
    o.pupilX       = lerp(a.pupilX, b.pupilX, t);
    o.pupilY       = lerp(a.pupilY, b.pupilY, t);
    o.highlightR   = lerp(a.highlightR, b.highlightR, t);
    o.highlightX   = lerp(a.highlightX, b.highlightX, t);
    o.highlightY   = lerp(a.highlightY, b.highlightY, t);
    return o;
}

BrowParams lerpBrow(const BrowParams& a, const BrowParams& b, float t) {
    BrowParams o;
    o.visible   = lerp(a.visible, b.visible, t);
    o.offsetY   = lerp(a.offsetY, b.offsetY, t);
    o.angle     = lerp(a.angle, b.angle, t);
    o.thickness = lerp(a.thickness, b.thickness, t);
    o.length    = lerp(a.length, b.length, t);
    o.arc       = lerp(a.arc, b.arc, t);
    return o;
}

MouthParams lerpMouth(const MouthParams& a, const MouthParams& b, float t) {
    MouthParams o;
    o.visible   = lerp(a.visible, b.visible, t);
    o.y         = lerp(a.y, b.y, t);
    o.w         = lerp(a.w, b.w, t);
    o.openH     = lerp(a.openH, b.openH, t);
    o.curve     = lerp(a.curve, b.curve, t);
    o.thickness = lerp(a.thickness, b.thickness, t);
    return o;
}

FaceParams lerpFace(const FaceParams& a, const FaceParams& b, float t) {
    if (t <= 0.0f) return a;
    if (t >= 1.0f) return b;

    FaceParams o;
    o.left       = lerpEye(a.left, b.left, t);
    o.right      = lerpEye(a.right, b.right, t);
    o.browLeft   = lerpBrow(a.browLeft, b.browLeft, t);
    o.browRight  = lerpBrow(a.browRight, b.browRight, t);
    o.mouth      = lerpMouth(a.mouth, b.mouth, t);
    o.spacing    = lerp(a.spacing, b.spacing, t);
    o.baseY      = lerp(a.baseY, b.baseY, t);
    o.scale      = lerp(a.scale, b.scale, t);
    o.gazeX      = lerp(a.gazeX, b.gazeX, t);
    o.gazeY      = lerp(a.gazeY, b.gazeY, t);
    o.offsetX    = lerp(a.offsetX, b.offsetX, t);
    o.offsetY    = lerp(a.offsetY, b.offsetY, t);
    o.blink      = lerp(a.blink, b.blink, t);
    o.eyeColor   = lerpColor(a.eyeColor, b.eyeColor, t);
    o.pupilColor = lerpColor(a.pupilColor, b.pupilColor, t);
    o.bgColor    = lerpColor(a.bgColor, b.bgColor, t);
    return o;
}
