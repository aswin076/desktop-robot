#ifndef EVENT_SYSTEM_H
#define EVENT_SYSTEM_H

#include <Arduino.h>
#include <functional>

enum class EventType : uint8_t {
    NONE = 0,

    // Input
    TOUCH_1_SHORT,   // PET
    TOUCH_1_LONG,    // WAKE
    TOUCH_2_SHORT,   // NEXT_TASK
    TOUCH_2_LONG,    // TASK_ACTION

    // IMU
    IMU_MOVEMENT,
    IMU_TILT_LEFT,
    IMU_TILT_RIGHT,
    IMU_TILT_FORWARD,
    IMU_TILT_BACKWARD,
    IMU_TILT_RELEASE,
    IMU_SHAKE,
    IMU_STRONG_SHAKE,
    IMU_FREE_FALL,
    IMU_IMPACT,
    IMU_FALL,

    // From the PC / dashboard
    NET_NOTIFICATION,
    NET_SLEEP_COMMAND,
    NET_WAKE_COMMAND,
    NET_NEXT_TASK,
    NET_TASK_ACTION,
    NET_CLIENT_CONNECTED,
    NET_CLIENT_DISCONNECTED,

    // Internal
    SYS_IDLE_TIMEOUT,
    SYS_DROWSY_TIMEOUT,
    SYS_ERROR,

    _COUNT
};

enum class EventPriority : uint8_t {
    PRIO_LOW      = 0,   // tilt, idle
    PRIO_MEDIUM   = 1,   // pet, shake, task
    PRIO_HIGH     = 2,   // wake, notification
    PRIO_CRITICAL = 3    // fall, error
};

struct RobotEvent {
    EventType     type;
    EventPriority priority;
    uint32_t      timestamp;
    float         floatPayload;
    int32_t       intPayload;
};

const char* eventName(EventType t);

// Bounded priority queue. Highest priority first, FIFO within a priority.
//
// Deliberately a plain array rather than a ring buffer: removing from the
// middle (which priority ordering requires) is trivial and obviously correct
// at this size, whereas doing it in a ring buffer is how the previous version
// corrupted its own indices.
class EventSystem {
public:
    using EventCallback = std::function<void(const RobotEvent&)>;

    EventSystem();

    void push(EventType type,
              EventPriority priority = EventPriority::PRIO_MEDIUM,
              float fPayload = 0.0f,
              int32_t iPayload = 0);

    bool pop(RobotEvent& out);

    bool empty() const { return count == 0; }
    uint8_t size() const { return count; }
    void clear() { count = 0; }

    uint32_t droppedCount() const { return dropped; }

    // Observer for anything that wants to watch events go by (the TCP server
    // forwards them to the PC). Called on push, so it must not block.
    void setObserver(EventCallback cb) { observer = cb; }

private:
    static constexpr uint8_t MAX_EVENTS = 24;

    RobotEvent    queue[MAX_EVENTS];
    uint8_t       count;
    uint32_t      dropped;
    EventCallback observer;
};

#endif // EVENT_SYSTEM_H
