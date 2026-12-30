#include "FaceRenderer.h"

#include <math.h>
#include <new>
#include <string.h>

#include "../config/RobotConfig.h"
#include "../core/Easing.h"
#include "../diagnostics/DiagnosticsManager.h"

using Ease::lerp;

namespace {

// How far the edge of a rounded corner pulls inward at normalised position |u|.
// r is the corner radius in px, halfW the eye half-width in px.
inline float cornerDrop(float absU, float r, float halfW) {
    if (r <= 0.5f || halfW <= 0.5f) return 0.0f;
    float ru = r / halfW;
    if (ru > 1.0f) ru = 1.0f;
    float edge = 1.0f - ru;
    if (absU <= edge) return 0.0f;
    float t = (absU - edge) / ru;      // 0 at where the curve starts, 1 at the tip
    if (t > 1.0f) t = 1.0f;
    return r * (1.0f - sqrtf(1.0f - t * t));
}

// Never let a feature collapse to nothing: an eye squeezed shut should read as
// a lid line, not as a hole in the face.
const float MIN_BAND = 2.4f;

} // namespace

FaceRenderer::FaceRenderer(Adafruit_SSD1351* disp)
    : display(disp), canvas(nullptr), showFps(false), measuredFps(0.0f), lastPushUs(0) {
    overlay[0] = '\0';
}

FaceRenderer::~FaceRenderer() {
    delete canvas;
}

bool FaceRenderer::init() {
    if (canvas) return true;
    // 128 * 96 * 2 = 24576 bytes.
    canvas = new (std::nothrow) GFXcanvas16(Config::DISP_WIDTH, Config::DISP_HEIGHT);
    if (!canvas || !canvas->getBuffer()) {
        delete canvas;
        canvas = nullptr;
        LOG_ERROR("DISPLAY", "Failed to allocate face canvas (24 KB)");
        return false;
    }
    canvas->fillScreen(0x0000);
    lastPushUs = micros();
    return true;
}

void FaceRenderer::setOverlay(const char* text) {
    if (!text) { overlay[0] = '\0'; return; }
    strncpy(overlay, text, sizeof(overlay) - 1);
    overlay[sizeof(overlay) - 1] = '\0';
}

void FaceRenderer::vline(int x, float top, float bottom, uint16_t color) {
    if (x < 0 || x >= Config::DISP_WIDTH) return;
    int y0 = (int)floorf(top + 0.5f);
    int y1 = (int)floorf(bottom + 0.5f);
    if (y1 <= y0) return;
    if (y0 < 0) y0 = 0;
    if (y1 > Config::DISP_HEIGHT) y1 = Config::DISP_HEIGHT;
    if (y1 <= y0) return;
    canvas->drawFastVLine(x, y0, y1 - y0, color);
}

void FaceRenderer::drawEye(const EyeParams& e, float cx, float cy, float scale,
                           float blink, float gazeX, float gazeY, float innerSign,
                           uint16_t eyeColor, uint16_t pupilColor) {
    float w = e.w * scale;
    float h = e.h * scale;
    if (w < 1.0f || h < 1.0f) return;

    float halfW = w * 0.5f;
    float halfH = h * 0.5f;

    // The eye body follows the gaze slightly; the pupil follows it fully. That
    // difference is what makes it read as "looking" instead of "sliding".
    cx += gazeX * 0.22f;
    cy += gazeY * 0.22f;

    float rTop    = e.radiusTop * scale;
    float rBot    = e.radiusBottom * scale;
    float topArc  = e.topArc * scale;
    float botArc  = e.bottomArc * scale;
    float tilt    = e.lidTilt * scale;

    float lidTop = cy - halfH + e.upperLid * h;
    float lidBot = cy + halfH - e.lowerLid * h;

    float pr = e.pupilR * scale;
    float px = cx + (e.pupilX * scale) + gazeX;
    float py = cy + (e.pupilY * scale) + gazeY;

    float hr = e.highlightR * scale;
    float hx = cx + (e.highlightX * scale) + gazeX * 0.6f;
    float hy = cy + (e.highlightY * scale) + gazeY * 0.6f;

    int xStart = (int)floorf(cx - halfW);
    int xEnd   = (int)ceilf(cx + halfW);

    for (int x = xStart; x <= xEnd; x++) {
        if (x < 0 || x >= Config::DISP_WIDTH) continue;

        float u = (x + 0.5f - cx) / halfW;
        if (u < -1.0f || u > 1.0f) continue;
        float absU = fabsf(u);
        float bow = 1.0f - u * u;

        float shapeTop = cy - halfH + cornerDrop(absU, rTop, halfW)
                         - topArc * bow + tilt * (u * innerSign);
        float shapeBot = cy + halfH - cornerDrop(absU, rBot, halfW)
                         - botArc * bow;

        if (shapeBot <= shapeTop) continue;   // column outside the eye body

        float top = shapeTop > lidTop ? shapeTop : lidTop;
        float bot = shapeBot < lidBot ? shapeBot : lidBot;

        // Blink collapses the column toward the midline of the *shape*, so a
        // blinking happy eye closes along its arc instead of going flat.
        if (blink > 0.001f) {
            float mid = (shapeTop + shapeBot) * 0.5f;
            float k = blink * 0.94f;
            top = lerp(top, mid, k);
            bot = lerp(bot, mid, k);
        }

        if (bot - top < MIN_BAND) {
            float mid = (top + bot) * 0.5f;
            top = mid - MIN_BAND * 0.5f;
            bot = mid + MIN_BAND * 0.5f;
        }

        vline(x, top, bot, eyeColor);

        // Pupil and highlight are clipped to this column's visible band, which
        // is what makes them disappear correctly behind a lowering eyelid.
        if (pr > 0.5f) {
            float dx = x + 0.5f - px;
            if (fabsf(dx) < pr) {
                float dy = sqrtf(pr * pr - dx * dx);
                float pt = py - dy, pb = py + dy;
                if (pt < top) pt = top;
                if (pb > bot) pb = bot;
                vline(x, pt, pb, pupilColor);
            }
        }
        if (hr > 0.5f) {
            float dx = x + 0.5f - hx;
            if (fabsf(dx) < hr) {
                float dy = sqrtf(hr * hr - dx * dx);
                float ht = hy - dy, hb = hy + dy;
                if (ht < top) ht = top;
                if (hb > bot) hb = bot;
                vline(x, ht, hb, 0xFFFF);
            }
        }
    }
}

void FaceRenderer::drawBrow(const BrowParams& b, const EyeParams& e, float cx, float cy,
                            float scale, float innerSign, uint16_t color) {
    float th = b.thickness * b.visible * scale;
    if (th < 0.9f) return;

    float bw = e.w * b.length * scale;
    if (bw < 2.0f) return;
    float halfW = bw * 0.5f;

    float browY = cy - (e.h * 0.5f * scale) - (b.offsetY * scale);
    float arc   = b.arc * scale;
    float angle = b.angle * scale;

    int xStart = (int)floorf(cx - halfW);
    int xEnd   = (int)ceilf(cx + halfW);

    for (int x = xStart; x <= xEnd; x++) {
        float u = (x + 0.5f - cx) / halfW;
        if (u < -1.0f || u > 1.0f) continue;
        float bow = 1.0f - u * u;
        float yc = browY - arc * bow + angle * (u * innerSign);
        // Taper the ends so the brow reads as a stroke, not a bar.
        float t = th * (0.5f + 0.5f * sqrtf(bow));
        if (t < 1.0f) t = 1.0f;
        vline(x, yc - t * 0.5f, yc + t * 0.5f, color);
    }
}

void FaceRenderer::drawMouth(const MouthParams& m, float centerX, float scale,
                             float offsetY, uint16_t color) {
    float th = m.thickness * m.visible * scale;
    float openH = m.openH * m.visible * scale;
    if (th < 0.9f && openH < 1.0f) return;

    float mw = m.w * scale;
    if (mw < 2.0f) return;
    float halfW = mw * 0.5f;
    // Scale about the vertical centre of the panel so the mouth stays put
    // relative to the eyes when the whole face scales.
    const float midY = Config::DISP_HEIGHT * 0.5f;
    float my = midY + (m.y - midY) * scale + offsetY;
    float curve = m.curve * scale;

    int xStart = (int)floorf(centerX - halfW);
    int xEnd   = (int)ceilf(centerX + halfW);

    for (int x = xStart; x <= xEnd; x++) {
        float u = (x + 0.5f - centerX) / halfW;
        if (u < -1.0f || u > 1.0f) continue;
        float bow = 1.0f - u * u;
        float yc = my + curve * bow;                    // curve > 0 => smile
        float half = (openH * 0.5f) * sqrtf(bow);
        float minHalf = th * 0.5f * (0.45f + 0.55f * sqrtf(bow));
        if (half < minHalf) half = minHalf;
        vline(x, yc - half, yc + half, color);
    }
}

void FaceRenderer::render(const FaceParams& f) {
    if (!ready()) return;

    canvas->fillScreen(f.bgColor);

    float scale   = f.scale <= 0.05f ? 0.05f : f.scale;
    float centerX = (Config::DISP_WIDTH * 0.5f) + f.offsetX;
    float baseY   = f.baseY + f.offsetY;
    float spacing = f.spacing * scale;

    float lcx = centerX - spacing + f.left.offsetX * scale;
    float lcy = baseY + f.left.offsetY * scale;
    float rcx = centerX + spacing + f.right.offsetX * scale;
    float rcy = baseY + f.right.offsetY * scale;

    // innerSign: +1 where the inner corner is at +u, -1 where it is at -u.
    drawBrow(f.browLeft,  f.left,  lcx, lcy, scale, +1.0f, f.eyeColor);
    drawBrow(f.browRight, f.right, rcx, rcy, scale, -1.0f, f.eyeColor);

    drawEye(f.left,  lcx, lcy, scale, f.blink, f.gazeX, f.gazeY, +1.0f,
            f.eyeColor, f.pupilColor);
    drawEye(f.right, rcx, rcy, scale, f.blink, f.gazeX, f.gazeY, -1.0f,
            f.eyeColor, f.pupilColor);

    drawMouth(f.mouth, centerX, scale, f.offsetY, f.eyeColor);

    if (overlay[0] || showFps) {
        canvas->setTextSize(1);
        canvas->setTextColor(0x8410);   // dim grey
        canvas->setCursor(1, 1);
        if (overlay[0]) canvas->print(overlay);
        if (showFps) {
            canvas->setCursor(1, Config::DISP_HEIGHT - 9);
            canvas->printf("%.0ffps", measuredFps);
        }
    }

    display->drawRGBBitmap(0, 0, canvas->getBuffer(),
                           Config::DISP_WIDTH, Config::DISP_HEIGHT);

    uint32_t now = micros();
    uint32_t dt = now - lastPushUs;
    lastPushUs = now;
    if (dt > 0) {
        float inst = 1000000.0f / (float)dt;
        // Light smoothing so the readout is stable enough to read off the OLED.
        measuredFps = measuredFps <= 0.0f ? inst : (measuredFps * 0.9f + inst * 0.1f);
    }
}
