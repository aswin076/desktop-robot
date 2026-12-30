#ifndef HARDWARE_TEST_H
#define HARDWARE_TEST_H

#include <Arduino.h>

#include "../animation/AnimationEngine.h"
#include "../audio/BuzzerManager.h"
#include "../display/DisplayManager.h"
#include "../face/FaceRenderer.h"
#include "../imu/IMUManager.h"
#include "../input/TouchManager.h"
#include "../robot/EventSystem.h"

// Interactive peripheral diagnostics, driven over serial.
//
// Deliberately owns its own hardware objects rather than borrowing the
// runtime's: the point is to test each peripheral in isolation, so a fault in
// the runtime cannot mask or be mistaken for a fault in the hardware.
//
// Entered when Config::HARDWARE_TEST_MODE is true, or by holding BOTH touch
// pads while resetting the board.
class HardwareTest {
public:
    // Returns true if both pads are being held, i.e. the user is asking for
    // test mode. Call early in setup(), before the normal runtime starts.
    static bool requestedByTouch();

    void run();   // never returns; reboot to leave

private:
    DisplayManager  display;
    FaceRenderer*   face = nullptr;
    AnimationEngine* anim = nullptr;
    BuzzerManager   buzzer;
    EventSystem     events;
    TouchManager    touch{&events};
    IMUManager      imu{&events};

    bool displayOk = false;
    bool imuOk = false;

    void banner();
    void menu();

    void testDisplay();
    void testTouch();
    void testBuzzer();
    void testImu();
    void testWiFi();
    void testNetwork();
    void testAll();

    // Blocks until a line arrives or `ms` elapses; empty string on timeout.
    String readLine(uint32_t ms);
    bool   interrupted();
};

#endif // HARDWARE_TEST_H
