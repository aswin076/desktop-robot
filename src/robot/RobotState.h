#ifndef ROBOT_STATE_H
#define ROBOT_STATE_H

#include <Arduino.h>

#include "EventSystem.h"

enum class RobotState : uint8_t {
    BOOT = 0,
    WAKING,           // eyes opening; display is already on before this starts
    IDLE,             // the resting state: breathing, blinking, glancing
    INTERACTION,      // pet / shake / tilt reaction in progress
    NOTIFICATION,     // reacting to something the PC sent
    TASK,             // task browsing or task action
    SLEEP_ENTERING,   // animated wind-down, NOT an instant blackout
    SLEEP,            // asleep; panel dimmed, then off
    ERROR,
    _COUNT
};

const char* stateName(RobotState s);

// The minimum event priority a state will accept. This is what stops a tilt
// (LOW) from cancelling a notification (HIGH), and is checked before any event
// is acted on.
EventPriority minPriorityFor(RobotState s);

#endif // ROBOT_STATE_H
