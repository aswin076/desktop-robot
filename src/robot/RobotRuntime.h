#ifndef ROBOT_RUNTIME_H
#define ROBOT_RUNTIME_H

#include "EventSystem.h"
#include "RobotState.h"
#include "../animation/AnimationEngine.h"
#include "../audio/BuzzerManager.h"
#include "../display/DisplayManager.h"
#include "../face/FaceRenderer.h"
#include "../imu/IMUManager.h"
#include "../input/TouchManager.h"

// Owns the robot's behaviour. Hardware modules only report what happened; every
// decision about what the robot then DOES lives here.
//
// The central idea is `restState`: the state the robot settles back into when
// nothing is going on. It is IDLE while awake and SLEEP while asleep, so a
// transient reaction always returns somewhere sensible instead of unconditionally
// dumping the robot in IDLE. A notification that arrives during sleep therefore
// goes SLEEP -> WAKING -> NOTIFICATION -> SLEEP_ENTERING -> SLEEP on its own,
// with no special-case code for that path.
class RobotRuntime {
public:
    RobotRuntime();

    bool init();
    void update();

    // --- state ------------------------------------------------------------
    RobotState state() const { return current; }
    RobotState previous() const { return prior; }
    const char* stateNameStr() const { return stateName(current); }
    bool isAsleep() const { return current == RobotState::SLEEP; }

    // --- commands (network, dashboard, diagnostics) -----------------------
    // All return false if the request was not understood, so a caller can
    // answer with a proper error instead of silently doing nothing.
    bool requestEmotion(const char* name);
    bool requestAnimation(const char* name);
    bool requestSound(const char* name);
    void requestSleep();
    void requestWake();
    void requestNotification();
    void requestNextTask();
    void requestTaskAction();

    void setBrightness(uint8_t level);
    uint8_t brightness() const { return userBrightness; }

    uint8_t taskIndex() const { return task; }
    uint8_t taskCount() const;

    void reportError(const char* reason);

    // --- accessors --------------------------------------------------------
    EventSystem*     eventSystem() { return &events; }
    AnimationEngine* animation()   { return anim; }
    IMUManager*      imu()         { return &imuMgr; }
    TouchManager*    touch()       { return &touchMgr; }
    BuzzerManager*   buzzer()      { return &buzzerMgr; }
    DisplayManager*  display()     { return &displayMgr; }

    // Which peripherals came up. A failed peripheral is reported, not fatal.
    struct Health {
        bool display;
        bool imu;
        bool touch;
        bool buzzer;
    };
    Health health() const { return healthState; }

private:
    DisplayManager  displayMgr;
    FaceRenderer*   face;
    AnimationEngine* anim;
    BuzzerManager   buzzerMgr;
    EventSystem     events;
    TouchManager    touchMgr;
    IMUManager      imuMgr;

    RobotState current;
    RobotState prior;
    RobotState restState;      // IDLE while awake, SLEEP while asleep
    uint32_t   stateEnteredMs;

    uint8_t  task;
    uint8_t  userBrightness;
    uint32_t lastInteractionMs;
    bool     drowsyAnnounced;
    bool     sleepAnnounced;
    bool     pendingNotification;
    bool     panelOffForDeepSleep;
    Health   healthState;

    void changeState(RobotState next);
    void onEnter(RobotState s);
    void onExit(RobotState s);

    void processEvents();
    void handleWhileAsleep(const RobotEvent& ev);
    void handleAwake(const RobotEvent& ev);

    void beginWake(bool permanent);
    void beginSleep();
    void enterRest();               // go to whatever restState says
    void markInteraction();

    void updateStateMachine(uint32_t now);
    void updateIdleTimers(uint32_t now);

    bool animationFinished(uint32_t now) const;
    void playAndHold(AnimId id, RobotState s, bool mirrored = false);
};

#endif // ROBOT_RUNTIME_H
