#ifndef DISPLAY_MANAGER_H
#define DISPLAY_MANAGER_H

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1351.h>
#include <SPI.h>

#include "../config/RobotConfig.h"

class DisplayManager {
public:
    DisplayManager();
    ~DisplayManager();

    bool init();
    bool ok() const { return initialized; }

    Adafruit_SSD1351* getDisplay() { return display; }

    void clear();

    // 0-255, mapped onto the SSD1351 master-contrast register (0-15).
    void setBrightness(uint8_t level);
    uint8_t getBrightness() const { return brightness; }

    // Panel on/off. Kept separate from brightness so the wake sequence can turn
    // the panel back on *before* it starts drawing.
    void setPanelOn(bool on);
    bool isPanelOn() const { return panelOn; }

private:
    Adafruit_SSD1351* display;
    bool initialized;
    bool panelOn;
    uint8_t brightness;
};

#endif // DISPLAY_MANAGER_H
