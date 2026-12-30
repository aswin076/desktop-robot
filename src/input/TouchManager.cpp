#include "TouchManager.h"

#include <math.h>

#include "../diagnostics/DiagnosticsManager.h"

TouchManager::TouchManager(EventSystem* e) : events(e), calibrated(false) {
    ch[0].pin = Config::PIN_TOUCH_1;
    ch[0].touchChannel = 1;                       // GPIO1 == TOUCH1
    ch[0].shortEvent = EventType::TOUCH_1_SHORT;  // PET
    ch[0].longEvent = EventType::TOUCH_1_LONG;    // WAKE
    ch[0].shortPriority = EventPriority::PRIO_MEDIUM;
    ch[0].longPriority = EventPriority::PRIO_HIGH;

    ch[1].pin = Config::PIN_TOUCH_2;
    ch[1].touchChannel = 8;                       // GPIO8 == TOUCH8
    ch[1].shortEvent = EventType::TOUCH_2_SHORT;  // NEXT_TASK
    ch[1].longEvent = EventType::TOUCH_2_LONG;    // TASK_ACTION
    ch[1].shortPriority = EventPriority::PRIO_MEDIUM;
    ch[1].longPriority = EventPriority::PRIO_MEDIUM;

    for (Channel& c : ch) {
        c.baseline = 0.0f;
        c.raw = 0;
        c.deviation = 0.0f;
        c.rawState = false;
        c.stableState = false;
        c.lastEdgeMs = 0;
        c.pressStartMs = 0;
        c.longFired = false;
        c.lastEventMs = 0;
    }
}

uint32_t TouchManager::readRaw(const Channel& c) const {
    switch (Config::TOUCH_MODE) {
        case Config::TouchMode::NATIVE_CAPACITIVE:
            return (uint32_t)touchRead(c.pin);
        case Config::TouchMode::DIGITAL_ACTIVE_LOW:
        case Config::TouchMode::DIGITAL_ACTIVE_HIGH:
            return digitalRead(c.pin) ? 1u : 0u;
    }
    return 0;
}

bool TouchManager::init() {
    if (Config::TOUCH_MODE == Config::TouchMode::DIGITAL_ACTIVE_LOW) {
        pinMode(ch[0].pin, INPUT_PULLUP);
        pinMode(ch[1].pin, INPUT_PULLUP);
    } else if (Config::TOUCH_MODE == Config::TouchMode::DIGITAL_ACTIVE_HIGH) {
        pinMode(ch[0].pin, INPUT_PULLDOWN);
        pinMode(ch[1].pin, INPUT_PULLDOWN);
    }

    recalibrate();
    LOG_INFO("TOUCH", String("Touch ready (mode ") + (int)Config::TOUCH_MODE +
                      ", baselines " + (uint32_t)ch[0].baseline + " / " +
                      (uint32_t)ch[1].baseline + ")");
    return true;
}

void TouchManager::recalibrate() {
    if (Config::TOUCH_MODE != Config::TouchMode::NATIVE_CAPACITIVE) {
        calibrated = true;
        return;
    }

    // Average the untouched reading over a short window. Blocking is fine here:
    // this only runs at boot, before the robot is doing anything.
    for (Channel& c : ch) {
        double sum = 0.0;
        uint32_t n = 0;
        uint32_t start = millis();
        while (millis() - start < Config::TOUCH_BASELINE_MS) {
            sum += (double)touchRead(c.pin);
            n++;
            delay(2);
        }
        c.baseline = n ? (float)(sum / n) : 1.0f;
        if (c.baseline < 1.0f) c.baseline = 1.0f;
        c.rawState = false;
        c.stableState = false;
        c.longFired = false;
    }
    calibrated = true;
}

bool TouchManager::rawPressed(const Channel& c) const {
    switch (Config::TOUCH_MODE) {
        case Config::TouchMode::DIGITAL_ACTIVE_LOW:
            return c.raw == 0;
        case Config::TouchMode::DIGITAL_ACTIVE_HIGH:
            return c.raw != 0;
        case Config::TouchMode::NATIVE_CAPACITIVE:
        default:
            // Hysteresis: it takes more deviation to register a press than to
            // keep one, so a finger resting near the threshold does not chatter.
            // Absolute deviation, because touch raises the reading on the S3 and
            // lowers it on older parts.
            return c.stableState ? (c.deviation > Config::TOUCH_RELEASE_RATIO)
                                 : (c.deviation > Config::TOUCH_TRIGGER_RATIO);
    }
}

void TouchManager::updateChannel(Channel& c, uint32_t now) {
    c.raw = readRaw(c);

    if (Config::TOUCH_MODE == Config::TouchMode::NATIVE_CAPACITIVE) {
        if (c.raw == 0) return; // ignore spurious 0 readings (hardware noise)

        if (c.baseline < 1.0f) c.baseline = 1.0f;
        c.deviation = fabsf((float)c.raw - c.baseline) / c.baseline;

        // Track slow drift, but only while released -- otherwise a long press
        // would calibrate itself away.
        if (!c.stableState) {
            c.baseline += ((float)c.raw - c.baseline) * Config::TOUCH_BASELINE_DECAY;
        }
    }

    bool raw = rawPressed(c);
    if (raw != c.rawState) {
        c.rawState = raw;
        c.lastEdgeMs = now;          // restart the debounce window
    }

    // Stuck-input guard: a pad held "pressed" implausibly long is almost
    // certainly drift, so drop it and relearn.
    if (c.stableState && (now - c.pressStartMs) > Config::TOUCH_MAX_PRESS_MS) {
        LOG_WARN("TOUCH", String("GPIO") + c.pin + " stuck; recalibrating");
        c.stableState = false;
        c.longFired = false;
        c.baseline = (float)c.raw;
        return;
    }

    if ((now - c.lastEdgeMs) < Config::TOUCH_DEBOUNCE_MS) return;
    if (raw == c.stableState) {
        // Steady state. Long press fires while still held, not on release, so
        // it feels immediate.
        if (c.stableState && !c.longFired &&
            (now - c.pressStartMs) >= Config::TOUCH_LONG_PRESS_MIN_MS) {
            c.longFired = true;
            if (now - c.lastEventMs >= Config::TOUCH_EVENT_COOLDOWN_MS) {
                c.lastEventMs = now;
                events->push(c.longEvent, c.longPriority, 0.0f,
                             (int32_t)(now - c.pressStartMs));
                LOG_DEBUG("TOUCH", String("GPIO") + c.pin + " LONG");
            }
        }
        return;
    }

    // Debounced edge.
    c.stableState = raw;

    if (raw) {
        c.pressStartMs = now;
        c.longFired = false;
        return;
    }

    // Release. A long press already fired its event, so swallow this one --
    // that is what stops one physical press producing two events.
    uint32_t held = now - c.pressStartMs;
    if (c.longFired) return;
    if (held < Config::TOUCH_SHORT_PRESS_MIN_MS) return;
    if (now - c.lastEventMs < Config::TOUCH_EVENT_COOLDOWN_MS) return;

    c.lastEventMs = now;
    events->push(c.shortEvent, c.shortPriority, 0.0f, (int32_t)held);
    LOG_DEBUG("TOUCH", String("GPIO") + c.pin + " SHORT (" + held + " ms)");
}

void TouchManager::update() {
    if (!calibrated) return;
    uint32_t now = millis();
    updateChannel(ch[0], now);
    updateChannel(ch[1], now);
}

bool TouchManager::isPressed(uint8_t index) const {
    return index < 2 && ch[index].stableState;
}

TouchManager::ChannelDebug TouchManager::debug(uint8_t index) const {
    ChannelDebug d{0, 0.0f, 0.0f, false, 0};
    if (index >= 2) return d;
    const Channel& c = ch[index];
    d.raw = c.raw;
    d.baseline = c.baseline;
    d.deviation = c.deviation;
    d.pressed = c.stableState;
    d.pressMs = c.stableState ? (millis() - c.pressStartMs) : 0;
    return d;
}
