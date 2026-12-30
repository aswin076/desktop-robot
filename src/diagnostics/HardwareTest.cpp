#include "HardwareTest.h"

#include <WiFi.h>
#include <Wire.h>

#include "DiagnosticsManager.h"
#include "../config/RobotConfig.h"

bool HardwareTest::requestedByTouch() {
    if (Config::TOUCH_MODE != Config::TouchMode::NATIVE_CAPACITIVE) {
        pinMode(Config::PIN_TOUCH_1, INPUT_PULLUP);
        pinMode(Config::PIN_TOUCH_2, INPUT_PULLUP);
        return digitalRead(Config::PIN_TOUCH_1) == LOW &&
               digitalRead(Config::PIN_TOUCH_2) == LOW;
    }

    // No baseline exists yet at this point in boot, so compare the two pads
    // against a coarse absolute expectation instead: a touched pad reads far
    // above an untouched one.
    uint32_t a = 0, b = 0;
    for (uint8_t i = 0; i < 8; i++) {
        a += touchRead(Config::PIN_TOUCH_1);
        b += touchRead(Config::PIN_TOUCH_2);
        delay(4);
    }
    a /= 8; b /= 8;
    // Typical untouched readings are ~20000; a finger pushes them well past
    // 30000. This only has to be right when someone is deliberately holding
    // both pads.
    return a > 30000 && b > 30000;
}

String HardwareTest::readLine(uint32_t ms) {
    String s;
    uint32_t t0 = millis();
    while (millis() - t0 < ms) {
        while (Serial.available()) {
            char c = (char)Serial.read();
            if (c == '\n') { s.trim(); return s; }
            if (c != '\r' && s.length() < 32) s += c;
        }
        delay(5);
    }
    s.trim();
    return s;
}

bool HardwareTest::interrupted() {
    while (Serial.available()) {
        if (Serial.read() == '\n') return true;
    }
    return false;
}

void HardwareTest::banner() {
    Serial.println();
    Serial.println(F("==============================================="));
    Serial.println(F("  DESKTOP ROBOT -- HARDWARE TEST MODE"));
    Serial.printf ("  %s  fw %s\n", Config::ROBOT_ID, Config::FIRMWARE_VERSION);
    Serial.println(F("==============================================="));
    Serial.printf("  display  %s\n", displayOk ? "OK" : "FAIL");
    Serial.printf("  imu      %s (%s)\n", imuOk ? "OK" : "FAIL", imu.chipName());
    Serial.printf("  heap     %lu bytes free\n", (unsigned long)ESP.getFreeHeap());
    Serial.println();
}

void HardwareTest::menu() {
    Serial.println(F("  1  display    colour, edges, geometry"));
    Serial.println(F("  2  touch      live readings, both pads"));
    Serial.println(F("  3  buzzer     every named sound"));
    Serial.println(F("  4  imu        live motion + event detection"));
    Serial.println(F("  5  wifi       scan and connect"));
    Serial.println(F("  6  network    TCP + HTTP reachability"));
    Serial.println(F("  7  all        run 1-6 in sequence"));
    Serial.println(F("  r  reboot     leave test mode"));
    Serial.print  (F("> "));
}

// ---------------------------------------------------------------- display

void HardwareTest::testDisplay() {
    Serial.println(F("\n[DISPLAY] SSD1351 128x96 RGB565"));
    if (!displayOk) {
        Serial.println(F("  FAIL: display did not initialise."));
        Serial.println(F("  check CS=2 DC=3 RST=4 SCK=7 MOSI=9 and 3V3/GND"));
        return;
    }

    Adafruit_SSD1351* d = display.getDisplay();

    struct { uint16_t c; const char* n; } fills[] = {
        {0xF800, "RED"}, {0x07E0, "GREEN"}, {0x001F, "BLUE"},
        {0xFFFF, "WHITE"}, {0x0000, "BLACK"}
    };
    for (auto& f : fills) {
        Serial.printf("  fill %s\n", f.n);
        d->fillScreen(f.c);
        delay(500);
    }

    // A 1px border proves no rows or columns are being clipped or offset.
    Serial.println(F("  1px border - all four edges must be fully visible"));
    d->fillScreen(0x0000);
    d->drawRect(0, 0, Config::DISP_WIDTH, Config::DISP_HEIGHT, 0xFFFF);
    d->drawLine(0, 0, Config::DISP_WIDTH - 1, Config::DISP_HEIGHT - 1, 0x07FF);
    d->drawLine(Config::DISP_WIDTH - 1, 0, 0, Config::DISP_HEIGHT - 1, 0x07FF);
    delay(2500);

    Serial.println(F("  brightness sweep"));
    d->fillScreen(0xFFFF);
    for (int b = 255; b >= 0; b -= 32) { display.setBrightness((uint8_t)b); delay(150); }
    for (int b = 0; b <= 255; b += 32) { display.setBrightness((uint8_t)b); delay(150); }
    display.setBrightness(Config::DEFAULT_BRIGHTNESS);

    Serial.println(F("  panel off/on"));
    display.setPanelOn(false); delay(800);
    display.setPanelOn(true);

    if (anim) {
        Serial.println(F("  face render + measured frame rate (3 s)"));
        uint32_t t0 = millis(); uint32_t frames = 0;
        anim->play(AnimId::STARTUP);
        while (millis() - t0 < 3000) { anim->update(); frames++; delay(1); }
        Serial.printf("  face OK, ~%lu fps measured\n",
                      (unsigned long)(frames * 1000 / 3000));
    }
    Serial.println(F("[DISPLAY] done"));
}

// ------------------------------------------------------------------ touch

void HardwareTest::testTouch() {
    Serial.println(F("\n[TOUCH] GPIO1 and GPIO8 - press each pad. ENTER to stop."));
    Serial.printf("  configured mode: %d (0=native, 1=digital low, 2=digital high)\n",
                  (int)Config::TOUCH_MODE);
    Serial.println(F("  showing all interpretations so a miswired pad is obvious:"));
    Serial.println(F("  native=touchRead  digital=digitalRead  dev=deviation from baseline"));

    touch.recalibrate();
    uint32_t lastPrint = 0;
    uint8_t shorts1 = 0, longs1 = 0, shorts2 = 0, longs2 = 0;

    while (!interrupted()) {
        touch.update();

        RobotEvent ev;
        while (events.pop(ev)) {
            switch (ev.type) {
                case EventType::TOUCH_1_SHORT: shorts1++; break;
                case EventType::TOUCH_1_LONG:  longs1++;  break;
                case EventType::TOUCH_2_SHORT: shorts2++; break;
                case EventType::TOUCH_2_LONG:  longs2++;  break;
                default: break;
            }
            Serial.printf("  >> EVENT %s (%ld ms)\n", eventName(ev.type), (long)ev.intPayload);
        }

        if (millis() - lastPrint >= 250) {
            lastPrint = millis();
            TouchManager::ChannelDebug a = touch.debug(0);
            TouchManager::ChannelDebug b = touch.debug(1);
            Serial.printf("  G1 native=%-6lu dig=%d dev=%.3f %s | "
                          "G8 native=%-6lu dig=%d dev=%.3f %s\n",
                          (unsigned long)a.raw, digitalRead(Config::PIN_TOUCH_1),
                          a.deviation, a.pressed ? "DOWN" : "up",
                          (unsigned long)b.raw, digitalRead(Config::PIN_TOUCH_2),
                          b.deviation, b.pressed ? "DOWN" : "up");
        }
        delay(5);
    }

    Serial.printf("[TOUCH] GPIO1: %u short, %u long | GPIO8: %u short, %u long\n",
                  shorts1, longs1, shorts2, longs2);
    Serial.println(F("  each physical press should have produced exactly ONE event."));
}

// ----------------------------------------------------------------- buzzer

void HardwareTest::testBuzzer() {
    Serial.println(F("\n[BUZZER] GPIO43 - every named pattern"));
    Serial.println(F("  NOTE: GPIO43 is also UART0 TX. It must be SILENT between sounds."));

    Serial.println(F("  silence check: 3 s, you should hear nothing"));
    buzzer.stop();
    delay(3000);

    for (uint8_t i = 1; i < (uint8_t)SoundId::_COUNT; i++) {
        SoundId id = (SoundId)i;
        Serial.printf("  %-14s", soundName(id));
        Serial.flush();
        buzzer.play(id);
        uint32_t t0 = millis();
        while (buzzer.isPlaying() && millis() - t0 < 4000) { buzzer.update(); delay(2); }
        Serial.println(F("done"));
        delay(250);
    }

    Serial.println(F("  volume sweep"));
    for (uint8_t v = 40; v <= 240; v += 50) {
        buzzer.setVolume(v);
        buzzer.play(SoundId::BLIP);
        uint32_t t0 = millis();
        while (buzzer.isPlaying() && millis() - t0 < 1000) { buzzer.update(); delay(2); }
        delay(200);
    }
    buzzer.setVolume(Config::BUZZER_VOLUME);
    Serial.println(F("[BUZZER] done"));
}

// -------------------------------------------------------------------- imu

void HardwareTest::testImu() {
    Serial.println(F("\n[IMU] MPU6050-family on I2C SDA=GPIO5 SCL=GPIO6"));

    Serial.println(F("  scanning bus..."));
    uint8_t found = 0;
    for (uint8_t a = 1; a < 127; a++) {
        Wire.beginTransmission(a);
        if (Wire.endTransmission() == 0) {
            Serial.printf("    device at 0x%02X\n", a);
            found++;
        }
    }
    if (!found) {
        Serial.println(F("    NOTHING on the bus."));
        Serial.println(F("    check SDA=5 SCL=6 (not swapped), 3V3, GND, and pull-ups"));
        return;
    }

    if (!imuOk) {
        Serial.println(F("  device present but driver did not initialise."));
        return;
    }

    Serial.printf("  chip: %s (WHO_AM_I 0x%02X)\n", imu.chipName(), imu.chipId());
    Serial.println(F("  tilt / shake / move it. ENTER to stop."));
    Serial.println(F("  a 1.00 total at rest means the scale factor is correct."));

    imu.calibrateLevel();
    uint32_t lastPrint = 0;
    uint16_t counts[(uint8_t)EventType::_COUNT] = {0};

    while (!interrupted()) {
        imu.update();

        RobotEvent ev;
        while (events.pop(ev)) {
            counts[(uint8_t)ev.type]++;
            Serial.printf("  >> EVENT %-14s %.2f\n", eventName(ev.type), ev.floatPayload);
        }

        if (millis() - lastPrint >= 200) {
            lastPrint = millis();
            IMUManager::Reading r = imu.reading();
            Serial.printf("  a=(%6.2f %6.2f %6.2f) lin=%.2f tot=%.2f tilt=%-9s\n",
                          r.ax, r.ay, r.az, r.linearMag, r.totalMag, imu.tiltName());
        }
        delay(2);
    }

    Serial.println(F("[IMU] event totals:"));
    for (uint8_t i = 0; i < (uint8_t)EventType::_COUNT; i++) {
        if (counts[i]) Serial.printf("    %-14s %u\n", eventName((EventType)i), counts[i]);
    }
}

// ------------------------------------------------------------------- wifi

void HardwareTest::testWiFi() {
    Serial.println(F("\n[WIFI] scanning..."));
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    delay(100);

    int n = WiFi.scanNetworks();
    if (n <= 0) {
        Serial.println(F("  no networks found - check antenna / band (2.4 GHz only)"));
    } else {
        for (int i = 0; i < n && i < 15; i++) {
            Serial.printf("  %-32s %4d dBm %s\n", WiFi.SSID(i).c_str(), WiFi.RSSI(i),
                          WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "open" : "secured");
        }
        Serial.printf("  %d network(s)\n", n);
    }
    WiFi.scanDelete();

    Serial.printf("  connecting to configured SSID \"%s\"...\n", Config::WIFI_SSID);
    WiFi.begin(Config::WIFI_SSID, Config::WIFI_PASSWORD);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < Config::WIFI_CONNECT_TIMEOUT_MS) {
        delay(250);
        Serial.print('.');
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("  CONNECTED  ip=%s  rssi=%d dBm  mac=%s\n",
                      WiFi.localIP().toString().c_str(), (int)WiFi.RSSI(),
                      WiFi.macAddress().c_str());
    } else {
        Serial.println(F("  FAILED. Check SSID/password in src/config/RobotConfig.h"));
        Serial.println(F("  (the ESP32-S3 is 2.4 GHz only - a 5 GHz SSID will never connect)"));
    }
}

void HardwareTest::testNetwork() {
    Serial.println(F("\n[NETWORK] reachability"));
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println(F("  not connected; run the wifi test first"));
        return;
    }
    String ip = WiFi.localIP().toString();
    Serial.printf("  from another machine on this network, try:\n");
    Serial.printf("    http://%s/                    (dashboard)\n", ip.c_str());
    Serial.printf("    http://%s/status              (JSON)\n", ip.c_str());
    Serial.printf("    http://%s.local/              (mDNS)\n", Config::MDNS_HOSTNAME);
    Serial.printf("    nc %s %u                      (TCP protocol)\n", ip.c_str(), Config::TCP_PORT);
    Serial.println(F("  then send: {\"type\":\"command\",\"command\":\"ping\"}"));
    Serial.println(F("  NOTE: servers only run in normal firmware, not in test mode."));
}

void HardwareTest::testAll() {
    testDisplay();
    testBuzzer();
    testImu();
    testTouch();
    testWiFi();
    testNetwork();
}

// -------------------------------------------------------------------- run

void HardwareTest::run() {
    BuzzerManager::silenceEarly();
    buzzer.init();

    displayOk = display.init();
    if (displayOk) {
        face = new FaceRenderer(display.getDisplay());
        if (face->init()) {
            anim = new AnimationEngine(face);
            anim->init(Emotion::NEUTRAL);
        }
    }

    touch.init();
    imuOk = imu.init();

    banner();

    for (;;) {
        menu();
        String c = readLine(600000);
        Serial.println(c);

        if      (c == "1") testDisplay();
        else if (c == "2") testTouch();
        else if (c == "3") testBuzzer();
        else if (c == "4") testImu();
        else if (c == "5") testWiFi();
        else if (c == "6") testNetwork();
        else if (c == "7") testAll();
        else if (c.equalsIgnoreCase("r")) {
            Serial.println(F("rebooting into normal firmware..."));
            Serial.flush();
            delay(200);
            ESP.restart();
        } else if (c.length()) {
            Serial.println(F("unknown option"));
        }
    }
}
