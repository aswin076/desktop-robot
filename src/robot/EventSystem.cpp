#include "EventSystem.h"

#include "../diagnostics/DiagnosticsManager.h"

namespace {
const char* const kEventNames[] = {
    "none",
    "touch1_short", "touch1_long", "touch2_short", "touch2_long",
    "movement", "tilt_left", "tilt_right", "tilt_forward", "tilt_backward",
    "tilt_release", "shake", "strong_shake", "free_fall", "impact", "fall",
    "net_notification", "net_sleep", "net_wake", "net_next_task",
    "net_task_action", "client_connected", "client_disconnected",
    "idle_timeout", "drowsy_timeout", "system_error"
};
static_assert(sizeof(kEventNames) / sizeof(kEventNames[0]) == (size_t)EventType::_COUNT,
              "Event name table is out of sync with the EventType enum");
} // namespace

const char* eventName(EventType t) {
    uint8_t i = (uint8_t)t;
    if (i >= (uint8_t)EventType::_COUNT) return "none";
    return kEventNames[i];
}

EventSystem::EventSystem() : count(0), dropped(0) {}

void EventSystem::push(EventType type, EventPriority priority,
                       float fPayload, int32_t iPayload) {
    if (count >= MAX_EVENTS) {
        // Full. Rather than drop the newest blindly, evict the oldest event of
        // the lowest priority -- losing a stale tilt is far better than losing
        // a fall.
        uint8_t victim = 0;
        for (uint8_t i = 1; i < count; i++) {
            if (queue[i].priority < queue[victim].priority) victim = i;
        }
        if (queue[victim].priority > priority) {
            dropped++;
            LOG_WARN("EVENT", String("queue full, dropped ") + eventName(type));
            return;   // everything queued outranks the newcomer
        }
        LOG_WARN("EVENT", String("queue full, evicted ") + eventName(queue[victim].type));
        for (uint8_t i = victim; i + 1 < count; i++) queue[i] = queue[i + 1];
        count--;
        dropped++;
    }

    RobotEvent& e = queue[count++];
    e.type = type;
    e.priority = priority;
    e.timestamp = millis();
    e.floatPayload = fPayload;
    e.intPayload = iPayload;

    if (observer) observer(e);
}

bool EventSystem::pop(RobotEvent& out) {
    if (count == 0) return false;

    // Highest priority wins; ties go to whichever was pushed first, which is
    // simply the lowest index since we always append.
    uint8_t best = 0;
    for (uint8_t i = 1; i < count; i++) {
        if (queue[i].priority > queue[best].priority) best = i;
    }

    out = queue[best];
    for (uint8_t i = best; i + 1 < count; i++) queue[i] = queue[i + 1];
    count--;
    return true;
}
