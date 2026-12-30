#ifndef IMU_MANAGER_H
#define IMU_MANAGER_H

#include <Arduino.h>
#include <Wire.h>

#include "MpuDriver.h"
#include "../robot/EventSystem.h"

// Turns raw accelerometer samples into a small number of trustworthy events.
//
// The core idea is separating the two things the accelerometer measures at
// once: a low-pass filter estimates GRAVITY (which tells you orientation), and
// subtracting it leaves LINEAR acceleration (which tells you motion). Tilt is
// decided from the first, movement/shake/impact from the second. Mixing them
// is why the previous version reported a "shake" whenever the robot was simply
// picked up and held at an angle.
class IMUManager {
public:
    enum class Tilt : uint8_t { CENTER, LEFT, RIGHT, FORWARD, BACKWARD };

    struct Reading {
        float ax, ay, az;        // raw acceleration, g
        float gravityX, gravityY, gravityZ;
        float linearMag;         // |acceleration - gravity|, g
        float totalMag;          // |acceleration|, g
        Tilt  tilt;
        bool  valid;
    };

    explicit IMUManager(EventSystem* events);

    bool init();
    void update();

    // Captures the CURRENT orientation as "upright". Tilt is measured as
    // deviation from this reference, not from absolute gravity, because the
    // board is rarely mounted perfectly flat -- without it, a robot whose IMU
    // sits on a slope is permanently near the tilt threshold.
    // Called automatically at init(); call again if the robot is remounted.
    void calibrateLevel();
    void levelReference(float& x, float& y) const { x = refX; y = refY; }

    bool ok() const { return initialized; }
    const char* chipName() const { return mpu.variantName(); }
    uint8_t chipId() const { return mpu.whoAmI(); }
    Reading reading() const { return last; }
    Tilt tiltState() const { return tilt; }
    const char* tiltName() const;

private:
    EventSystem* events;
    MpuDriver mpu;
    bool initialized;
    bool primed;              // gravity estimate has converged

    uint32_t lastSampleMs;
    Reading  last;

    // Gravity estimate (low-pass of raw acceleration), in g.
    float gx, gy, gz;

    // Resting orientation, subtracted before tilt is evaluated.
    float refX, refY;

    // Tilt hysteresis. An event fires on the CENTER->TILTED crossing only, so
    // holding the robot at an angle does not spam.
    Tilt     tilt;
    Tilt     candidate;
    uint32_t candidateSinceMs;

    // Shake: a real shake oscillates, so we count direction reversals rather
    // than trusting a single spike.
    int8_t   shakeSign;
    uint8_t  shakeReversals;
    uint32_t shakeWindowStartMs;
    float    shakePeak;
    uint32_t lastShakeMs;

    // Fall = free-fall FOLLOWED BY impact, inside a window.
    bool     inFreeFall;
    bool     freeFallReported;
    uint32_t freeFallStartMs;
    uint32_t fallArmedUntilMs;
    uint32_t lastImpactMs;

    uint32_t lastMovementMs;

    // Reads WHO_AM_I (0x75) directly, bypassing the driver. Returns 0xFF if the
    // address does not respond at all.
    uint8_t readWhoAmI(uint8_t addr);
    // Distinguishes "nothing on the bus" from "something is there but is not an
    // MPU6050", which need completely different fixes.
    void reportProbeFailure();

    void detectTilt(uint32_t now);
    void detectShake(uint32_t now, float linMag, float dominantSigned);
    void detectFall(uint32_t now, float totalMag);
    void detectMovement(uint32_t now, float linMag);
};

#endif // IMU_MANAGER_H
