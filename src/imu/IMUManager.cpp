#include "IMUManager.h"

#include <initializer_list>
#include <math.h>

#include "../config/RobotConfig.h"
#include "../diagnostics/DiagnosticsManager.h"

IMUManager::IMUManager(EventSystem* e)
    : events(e), initialized(false), primed(false), lastSampleMs(0),
      gx(0.0f), gy(0.0f), gz(1.0f), refX(0.0f), refY(0.0f),
      tilt(Tilt::CENTER), candidate(Tilt::CENTER), candidateSinceMs(0),
      shakeSign(0), shakeReversals(0), shakeWindowStartMs(0), shakePeak(0.0f),
      lastShakeMs(0),
      inFreeFall(false), freeFallReported(false), freeFallStartMs(0),
      fallArmedUntilMs(0), lastImpactMs(0), lastMovementMs(0) {
    last = Reading{0, 0, 0, 0, 0, 1.0f, 0, 1.0f, Tilt::CENTER, false};
}

uint8_t IMUManager::readWhoAmI(uint8_t addr) {
    Wire.beginTransmission(addr);
    Wire.write(0x75);                       // MPU6050_WHO_AM_I
    if (Wire.endTransmission(false) != 0) return 0xFF;
    if (Wire.requestFrom((int)addr, 1) != 1) return 0xFF;
    return (uint8_t)Wire.read();
}

void IMUManager::reportProbeFailure() {
    LOG_ERROR("IMU", "MPU6050 did not initialise - diagnosing bus...");

    uint8_t responders = 0;
    for (uint8_t a = 1; a < 127; a++) {
        Wire.beginTransmission(a);
        if (Wire.endTransmission() == 0) {
            responders++;
            LOG_ERROR("IMU", String("  ACK at 0x") + String(a, HEX));
        }
    }

    if (responders == 0) {
        LOG_ERROR("IMU", "  bus is SILENT - no device acknowledged any address.");
        LOG_ERROR("IMU", "  check SDA=GPIO5, SCL=GPIO6 (not swapped), 3V3, GND,");
        LOG_ERROR("IMU", "  and that SDA/SCL have pull-up resistors (~4.7k).");
        return;
    }

    // Something answered. The usual cause is a clone: Adafruit's driver rejects
    // any part whose WHO_AM_I is not exactly 0x68, and cheap "MPU6050" modules
    // are frequently MPU6500/MPU9250 dies reporting 0x70/0x71/0x73.
    for (uint8_t a : {(uint8_t)0x68, (uint8_t)0x69}) {
        uint8_t id = readWhoAmI(a);
        if (id == 0xFF) continue;
        LOG_ERROR("IMU", String("  0x") + String(a, HEX) + " WHO_AM_I = 0x" + String(id, HEX));
        if (id != 0x68) {
            LOG_ERROR("IMU", "  -> device present but NOT a genuine MPU6050.");
            LOG_ERROR("IMU", "     0x70=MPU6500/6880  0x71=MPU9250  0x73=MPU9255");
            LOG_ERROR("IMU", "     Report this ID and I will add a compatible driver path.");
        }
    }
}

bool IMUManager::init() {
    Wire.begin(Config::PIN_IMU_SDA, Config::PIN_IMU_SCL);

    // Detect at 100 kHz, ALWAYS. Jumper wires and weak/absent SDA-SCL pull-ups
    // are often fine at 100 kHz and fail to ACK at 400 kHz, which looks
    // identical to "no IMU connected". The bus is only sped up once the part
    // has answered, and is verified afterwards.
    Wire.setClock(100000);

    if (!mpu.begin(&Wire, Config::IMU_I2C_ADDRESS)) {
        reportProbeFailure();
        initialized = false;
        return false;
    }

    // Now try the fast clock, and prove it works rather than assuming.
    if (Config::IMU_I2C_HZ > 100000) {
        Wire.setClock(Config::IMU_I2C_HZ);
        if (readWhoAmI(mpu.address()) == mpu.whoAmI()) {
            LOG_INFO("IMU", String("bus raised to ") + (Config::IMU_I2C_HZ / 1000) + " kHz");
        } else {
            Wire.setClock(100000);
            LOG_WARN("IMU", "readback failed at high speed - staying at 100 kHz "
                            "(fit ~4.7k pull-ups on SDA/SCL to go faster)");
        }
    }

    // Seed the gravity estimate from the current orientation so the filter does
    // not spend its first second converging and firing bogus events.
    float ax = 0.0f, ay = 0.0f, az = 1.0f;
    if (mpu.readAccel(ax, ay, az)) {
        gx = ax; gy = ay; gz = az;
    }

    initialized = true;
    primed = true;

    calibrateLevel();
    return true;
}

void IMUManager::calibrateLevel() {
    if (!initialized) return;

    // Average briefly so a hand-wobble at boot does not become the reference.
    float sx = 0.0f, sy = 0.0f, sz = 0.0f;
    float minX = 99.0f, maxX = -99.0f, minY = 99.0f, maxY = -99.0f;
    uint16_t n = 0;
    for (uint16_t i = 0; i < 40; i++) {
        float ax, ay, az;
        if (mpu.readAccel(ax, ay, az)) {
            sx += ax; sy += ay; sz += az; n++;
            if (ax < minX) minX = ax;
            if (ax > maxX) maxX = ax;
            if (ay < minY) minY = ay;
            if (ay > maxY) maxY = ay;
        }
        delay(5);
    }
    if (n == 0) return;

    // A reference captured while the robot was moving is worse than none at
    // all, so say so rather than silently baking in a bad zero.
    float spread = (maxX - minX) + (maxY - minY);
    if (spread > 0.10f) {
        LOG_WARN("IMU", String("level captured while MOVING (spread ") +
                        String(spread, 2) + " g) - reference may be wrong; "
                        "set the robot down and recalibrate");
    }

    refX = sx / n;
    refY = sy / n;
    gx = refX; gy = refY; gz = sz / n;

    LOG_INFO("IMU", String("level reference x=") + String(refX, 2) +
                    " y=" + String(refY, 2) +
                    (fabsf(refX) > 0.25f || fabsf(refY) > 0.25f
                         ? "  (board is mounted on a slope)" : ""));
}

const char* IMUManager::tiltName() const {
    switch (tilt) {
        case Tilt::LEFT:     return "left";
        case Tilt::RIGHT:    return "right";
        case Tilt::FORWARD:  return "forward";
        case Tilt::BACKWARD: return "backward";
        case Tilt::CENTER:
        default:             return "center";
    }
}

void IMUManager::detectTilt(uint32_t now) {
    // Orientation comes from the gravity estimate, never from raw samples --
    // otherwise every bump would look like a tilt.
    // Deviation from the resting orientation, so a sloped mounting does not sit
    // permanently on the threshold.
    float tx = gx - refX, ty = gy - refY;
    if (Config::IMU_SWAP_TILT_AXES) { float s = tx; tx = ty; ty = s; }
    if (Config::IMU_INVERT_TILT_X) tx = -tx;
    if (Config::IMU_INVERT_TILT_Y) ty = -ty;

    float enter = Config::IMU_TILT_ENTER;
    float exit_ = Config::IMU_TILT_EXIT;

    Tilt want = Tilt::CENTER;
    // Whichever axis leans further wins, so a diagonal lean picks one direction
    // instead of oscillating between two.
    if (fabsf(tx) >= fabsf(ty)) {
        if (tx >= enter) want = Tilt::RIGHT;
        else if (tx <= -enter) want = Tilt::LEFT;
    } else {
        if (ty >= enter) want = Tilt::BACKWARD;
        else if (ty <= -enter) want = Tilt::FORWARD;
    }

    // Already tilted: only return to centre once BOTH axes fall under the
    // lower exit threshold. That gap is the hysteresis.
    if (want == Tilt::CENTER && tilt != Tilt::CENTER) {
        if (fabsf(tx) > exit_ || fabsf(ty) > exit_) want = tilt;
    }

    if (want != candidate) {
        candidate = want;
        candidateSinceMs = now;
        return;
    }
    if (want == tilt) return;
    if (now - candidateSinceMs < Config::IMU_TILT_HOLD_MS) return;   // must persist

    Tilt previous = tilt;
    tilt = want;

    if (tilt == Tilt::CENTER) {
        events->push(EventType::IMU_TILT_RELEASE, EventPriority::PRIO_LOW);
        LOG_DEBUG("IMU", "tilt released");
        return;
    }

    // Moving straight from one tilt to another still counts as a release first,
    // so consumers always see balanced enter/release pairs.
    if (previous != Tilt::CENTER) {
        events->push(EventType::IMU_TILT_RELEASE, EventPriority::PRIO_LOW);
    }

    EventType ev = EventType::IMU_TILT_LEFT;
    switch (tilt) {
        case Tilt::LEFT:     ev = EventType::IMU_TILT_LEFT; break;
        case Tilt::RIGHT:    ev = EventType::IMU_TILT_RIGHT; break;
        case Tilt::FORWARD:  ev = EventType::IMU_TILT_FORWARD; break;
        case Tilt::BACKWARD: ev = EventType::IMU_TILT_BACKWARD; break;
        default: break;
    }
    events->push(ev, EventPriority::PRIO_LOW);
    LOG_DEBUG("IMU", String("tilt ") + tiltName());
}

void IMUManager::detectShake(uint32_t now, float linMag, float dominantSigned) {
    if (now - lastShakeMs < Config::IMU_SHAKE_COOLDOWN_MS) return;

    // Expire a half-finished shake.
    if (shakeReversals > 0 && (now - shakeWindowStartMs) > Config::IMU_SHAKE_WINDOW_MS) {
        shakeReversals = 0;
        shakeSign = 0;
        shakePeak = 0.0f;
    }

    if (linMag < Config::IMU_SHAKE_THRESHOLD) return;

    int8_t sign = dominantSigned >= 0.0f ? 1 : -1;

    if (shakeReversals == 0) {
        shakeWindowStartMs = now;
        shakeSign = sign;
        shakeReversals = 1;
        shakePeak = linMag;
        return;
    }

    if (linMag > shakePeak) shakePeak = linMag;

    // Only a direction REVERSAL counts. One hard knock never accumulates.
    if (sign == shakeSign) return;

    shakeSign = sign;
    shakeReversals++;

    if (shakeReversals < Config::IMU_SHAKE_MIN_REVERSALS) return;

    bool strong = shakePeak >= Config::IMU_STRONG_SHAKE_THRESHOLD;
    events->push(strong ? EventType::IMU_STRONG_SHAKE : EventType::IMU_SHAKE,
                 strong ? EventPriority::PRIO_HIGH : EventPriority::PRIO_MEDIUM,
                 shakePeak);
    LOG_INFO("IMU", String(strong ? "strong shake" : "shake") +
                    " (peak " + String(shakePeak, 2) + " g)");

    lastShakeMs = now;
    shakeReversals = 0;
    shakeSign = 0;
    shakePeak = 0.0f;
}

void IMUManager::detectFall(uint32_t now, float totalMag) {
    // Free fall: the whole vector collapses, gravity included.
    if (totalMag < Config::IMU_FREE_FALL_THRESHOLD) {
        if (!inFreeFall) {
            inFreeFall = true;
            freeFallReported = false;
            freeFallStartMs = now;
        } else if (!freeFallReported &&
                   (now - freeFallStartMs) >= Config::IMU_FREE_FALL_MIN_MS) {
            // Must persist -- a brief dip is just a jolt.
            freeFallReported = true;
            events->push(EventType::IMU_FREE_FALL, EventPriority::PRIO_HIGH);
            fallArmedUntilMs = now + Config::IMU_FALL_IMPACT_WINDOW_MS;
            LOG_WARN("IMU", "free fall");
        }
        return;
    }

    inFreeFall = false;

    if (totalMag < Config::IMU_IMPACT_THRESHOLD) return;
    if (now - lastImpactMs < Config::IMU_SHAKE_COOLDOWN_MS) return;
    lastImpactMs = now;

    events->push(EventType::IMU_IMPACT, EventPriority::PRIO_HIGH, totalMag);
    LOG_WARN("IMU", String("impact ") + String(totalMag, 2) + " g");

    // A spike on its own is an impact. Only a spike that FOLLOWED free fall,
    // within the window, is a fall.
    if (now <= fallArmedUntilMs) {
        fallArmedUntilMs = 0;
        events->push(EventType::IMU_FALL, EventPriority::PRIO_CRITICAL, totalMag);
        LOG_ERROR("IMU", "FALL confirmed (free fall -> impact)");
    }
}

void IMUManager::detectMovement(uint32_t now, float linMag) {
    if (linMag < Config::IMU_MOVEMENT_THRESHOLD) return;
    if (now - lastMovementMs < Config::IMU_MOVEMENT_COOLDOWN_MS) return;
    lastMovementMs = now;
    // Magnitude rides along so the runtime can apply a higher bar for waking.
    events->push(EventType::IMU_MOVEMENT, EventPriority::PRIO_LOW, linMag);
}

void IMUManager::update() {
    if (!initialized) return;

    uint32_t now = millis();
    if (now - lastSampleMs < Config::IMU_SAMPLE_INTERVAL_MS) return;
    lastSampleMs = now;

    // The driver already reports g, so there is no unit conversion to get wrong.
    float ax, ay, az;
    if (!mpu.readAccel(ax, ay, az)) {
        last.valid = false;
        return;   // a dropped transfer must not be treated as zero acceleration
    }

    // Low-pass -> gravity / orientation.
    const float alpha = Config::IMU_LP_ALPHA;
    gx += (ax - gx) * alpha;
    gy += (ay - gy) * alpha;
    gz += (az - gz) * alpha;

    // Remainder -> linear acceleration, i.e. actual motion.
    float lx = ax - gx;
    float ly = ay - gy;
    float lz = az - gz;
    float linMag = sqrtf(lx * lx + ly * ly + lz * lz);
    float totalMag = sqrtf(ax * ax + ay * ay + az * az);

    // Signed value on the axis moving most, used for shake reversal counting.
    float dominant = lx;
    if (fabsf(ly) > fabsf(dominant)) dominant = ly;
    if (fabsf(lz) > fabsf(dominant)) dominant = lz;

    last.ax = ax; last.ay = ay; last.az = az;
    last.gravityX = gx; last.gravityY = gy; last.gravityZ = gz;
    last.linearMag = linMag;
    last.totalMag = totalMag;
    last.valid = true;

    detectFall(now, totalMag);
    detectTilt(now);
    detectShake(now, linMag, dominant);
    detectMovement(now, linMag);

    last.tilt = tilt;
}
