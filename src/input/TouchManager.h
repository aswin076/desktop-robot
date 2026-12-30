#ifndef TOUCH_MANAGER_H
#define TOUCH_MANAGER_H

#include <Arduino.h>

#include "../config/RobotConfig.h"
#include "../robot/EventSystem.h"

// Two touch inputs, each producing exactly one event per physical press:
//
//   press  -> [debounce] -> held -> release            => SHORT event
//   press  -> [debounce] -> held past LONG_MIN         => LONG event, and the
//                                                         release is swallowed
//
// Native capacitive channels are self-calibrating: the untouched baseline is
// learned at boot and slowly re-tracked afterwards, so thermal and humidity
// drift never turns into phantom presses.
class TouchManager {
public:
    struct ChannelDebug {
        uint32_t raw;
        float    baseline;
        float    deviation;   // fractional deviation from baseline
        bool     pressed;
        uint32_t pressMs;     // how long the current press has lasted
    };

    explicit TouchManager(EventSystem* events);

    bool init();
    void update();

    bool isPressed(uint8_t index) const;      // 0 = GPIO1, 1 = GPIO8
    ChannelDebug debug(uint8_t index) const;

    // Re-learns the untouched baseline. Only valid while nothing is touching.
    void recalibrate();

    bool ready() const { return calibrated; }

private:
    struct Channel {
        uint8_t   pin;
        uint8_t   touchChannel;
        EventType shortEvent;
        EventType longEvent;
        EventPriority shortPriority;
        EventPriority longPriority;

        float    baseline;
        uint32_t raw;
        float    deviation;

        bool     rawState;         // post-threshold, pre-debounce
        bool     stableState;      // post-debounce
        uint32_t lastEdgeMs;
        uint32_t pressStartMs;
        bool     longFired;
        uint32_t lastEventMs;
    };

    EventSystem* events;
    Channel      ch[2];
    bool         calibrated;

    uint32_t readRaw(const Channel& c) const;
    bool     rawPressed(const Channel& c) const;
    void     updateChannel(Channel& c, uint32_t now);
};

#endif // TOUCH_MANAGER_H
