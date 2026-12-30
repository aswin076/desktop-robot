#include "DisplayManager.h"

#include "../diagnostics/DiagnosticsManager.h"

DisplayManager::DisplayManager()
    : display(nullptr), initialized(false), panelOn(false),
      brightness(Config::DEFAULT_BRIGHTNESS) {}

DisplayManager::~DisplayManager() {
    delete display;
}

bool DisplayManager::init() {
    LOG_INFO("DISPLAY", "Initialising SSD1351...");

    SPI.begin(Config::PIN_DISP_SCK, -1, Config::PIN_DISP_MOSI, Config::PIN_DISP_CS);

    display = new Adafruit_SSD1351(Config::DISP_WIDTH, Config::DISP_HEIGHT, &SPI,
                                   Config::PIN_DISP_CS, Config::PIN_DISP_DC,
                                   Config::PIN_DISP_RST);
    if (!display) {
        LOG_ERROR("DISPLAY", "Allocation of SSD1351 driver failed");
        return false;
    }

    // The library's default is 8 MHz, which caps a full 128x96 RGB565 frame at
    // roughly 40 fps of pure transfer time. Pushing the clock up is what makes
    // the 30-60 fps target reachable at all.
    display->begin(Config::DISP_SPI_HZ);
    display->fillScreen(0x0000);

    panelOn = true;
    initialized = true;
    setBrightness(brightness);

    LOG_INFO("DISPLAY", String("SSD1351 ready @ ") + (Config::DISP_SPI_HZ / 1000000) + " MHz SPI");
    return true;
}

void DisplayManager::clear() {
    if (display) display->fillScreen(0x0000);
}

void DisplayManager::setBrightness(uint8_t level) {
    brightness = level;
    if (!display) return;
    uint8_t master = (uint8_t)(level >> 4);   // 0-255 -> 0-15
    if (master > 0x0F) master = 0x0F;
    uint8_t arg = 0xC0 | master;              // datasheet: 0xC7 takes 0xC0|level
    display->sendCommand(SSD1351_CMD_CONTRASTMASTER, &arg, 1);
}

void DisplayManager::setPanelOn(bool on) {
    if (!display || panelOn == on) return;
    panelOn = on;
    display->enableDisplay(on);
    LOG_DEBUG("DISPLAY", on ? "Panel on" : "Panel off");
}
