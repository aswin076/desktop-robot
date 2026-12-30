#include "RobotState.h"

namespace {
const char* const kStateNames[] = {
    "BOOT", "WAKING", "IDLE", "INTERACTION", "NOTIFICATION",
    "TASK", "SLEEP_ENTERING", "SLEEP", "ERROR"
};
static_assert(sizeof(kStateNames) / sizeof(kStateNames[0]) == (size_t)RobotState::_COUNT,
              "State name table is out of sync with the RobotState enum");
} // namespace

const char* stateName(RobotState s) {
    uint8_t i = (uint8_t)s;
    if (i >= (uint8_t)RobotState::_COUNT) return "BOOT";
    return kStateNames[i];
}

EventPriority minPriorityFor(RobotState s) {
    switch (s) {
        case RobotState::IDLE:
            return EventPriority::PRIO_LOW;        // accepts everything

        case RobotState::INTERACTION:
        case RobotState::TASK:
        case RobotState::SLEEP:
            return EventPriority::PRIO_MEDIUM;     // a tilt cannot interrupt

        case RobotState::NOTIFICATION:
        case RobotState::WAKING:
        case RobotState::SLEEP_ENTERING:
            return EventPriority::PRIO_HIGH;

        case RobotState::BOOT:
        case RobotState::ERROR:
        default:
            return EventPriority::PRIO_CRITICAL;   // only a fall or an error
    }
}
