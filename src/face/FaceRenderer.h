#ifndef FACE_RENDERER_H
#define FACE_RENDERER_H

#include <Adafruit_GFX.h>
#include <Adafruit_SSD1351.h>
#include "FaceParams.h"

// Rasterises a FaceParams into an off-screen RGB565 canvas and pushes the whole
// frame in one SPI transaction (no tearing, no partial-draw flicker).
//
// Every feature is drawn with the same column-scan technique: for each x column
// of a feature, work out the top and bottom y of the ink and draw one vertical
// line. That makes arcs, corner rounding, eyelid angles and lid clipping all
// fall out of simple arithmetic instead of needing a separate draw routine per
// eye shape.
class FaceRenderer {
public:
    explicit FaceRenderer(Adafruit_SSD1351* disp);
    ~FaceRenderer();

    bool init();
    bool ready() const { return canvas != nullptr && display != nullptr; }

    void render(const FaceParams& face);

    // Optional one-line debug overlay drawn into the same frame.
    void setOverlay(const char* text);   // nullptr / "" disables
    void setShowFps(bool on) { showFps = on; }

    float getFps() const { return measuredFps; }
    GFXcanvas16* getCanvas() { return canvas; }

private:
    Adafruit_SSD1351* display;
    GFXcanvas16* canvas;

    char overlay[24];
    bool showFps;
    float measuredFps;
    uint32_t lastPushUs;

    void drawEye(const EyeParams& e, float cx, float cy, float scale,
                 float blink, float gazeX, float gazeY, float innerSign,
                 uint16_t eyeColor, uint16_t pupilColor);
    void drawBrow(const BrowParams& b, const EyeParams& e, float cx, float cy,
                  float scale, float innerSign, uint16_t color);
    void drawMouth(const MouthParams& m, float centerX, float scale, float offsetY,
                   uint16_t color);
    void vline(int x, float top, float bottom, uint16_t color);
};

#endif // FACE_RENDERER_H
