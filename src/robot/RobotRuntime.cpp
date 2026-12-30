#include "RobotRuntime.h"

#include "../config/RobotConfig.h"
#include "../diagnostics/DiagnosticsManager.h"

RobotRuntime::RobotRuntime()
    : face(nullptr), anim(nullptr), touchMgr(&events), imuMgr(&events),
      current(RobotState::BOOT), prior(RobotState::BOOT),
      restState(RobotState::IDLE), stateEnteredMs(0),
      task(0), userBrightness(Config::DEFAULT_BRIGHTNESS),
      lastInteractionMs(0), drowsyAnnounced(false), sleepAnnounced(false),
      pendingNotification(false), panelOffForDeepSleep(false) {
    healthState = {false, false, false, false};
}

uint8_t RobotRuntime::taskCount() const { return Config::TASK_COUNT; }

// ---------------------------------------------------------------- boot

bool RobotRuntime::init() {
    // GPIO43 is U0TXD and idles high; claim it before anything else so the
    // buzzer is not driven by the UART line.
    BuzzerManager::silenceEarly();

    LOG_INFO("BOOT", String("Desktop Companion Robot ") + Config::FIRMWARE_VERSION
                     + " (" + Config::ROBOT_ID + ")");

    buzzerMgr.init();
    buzzerMgr.setEnabled(Config::BUZZER_ENABLED);
    healthState.buzzer = true;

    healthState.display = displayMgr.init();
    if (!healthState.display) {
        LOG_ERROR("BOOT", "Display init failed - robot cannot show a face");
    } else {
        face = new FaceRenderer(displayMgr.getDisplay());
        if (!face->init()) {
            LOG_ERROR("BOOT", "Face canvas allocation failed");
            healthState.display = false;
            delete face;
            face = nullptr;
        }
    }

    if (face) {
        face->setShowFps(Config::SHOW_FPS);
        anim = new AnimationEngine(face);
        anim->init(Emotion::NEUTRAL);
    }

    healthState.touch = touchMgr.init();
    healthState.imu = imuMgr.init();
    if (!healthState.imu) {
        LOG_WARN("BOOT", "Continuing without motion sensing");
    }

    displayMgr.setBrightness(userBrightness);

    lastInteractionMs = millis();
    changeState(RobotState::BOOT);

    // A missing display is the one failure that leaves nothing to run.
    if (!anim) {
        changeState(RobotState::ERROR);
        return false;
    }

    playAndHold(AnimId::STARTUP, RobotState::WAKING);
    return true;
}

// ------------------------------------------------------------- state core

void RobotRuntime::changeState(RobotState next) {
    if (next == current) return;
    onExit(current);
    prior = current;
    current = next;
    stateEnteredMs = millis();
    LOG_INFO("STATE", String(stateName(prior)) + " -> " + stateName(current));
    onEnter(current);
}

void RobotRuntime::onEnter(RobotState s) {
    if (!anim) return;
    switch (s) {
        case RobotState::IDLE:
            restState = RobotState::IDLE;
            anim->setIdleEnabled(true);
            anim->setBlinkEnabled(true);
            break;

        case RobotState::SLEEP:
            restState = RobotState::SLEEP;
            anim->setIdleEnabled(false);
            displayMgr.setBrightness(Config::SLEEP_BRIGHTNESS);
            panelOffForDeepSleep = false;
            anim->play(AnimId::SLEEPING);
            break;

        case RobotState::WAKING:
        case RobotState::SLEEP_ENTERING:
        case RobotState::INTERACTION:
        case RobotState::NOTIFICATION:
        case RobotState::TASK:
        case RobotState::ERROR:
            anim->setIdleEnabled(false);   // nothing ambient during a reaction
            break;

        default:
            break;
    }
}

void RobotRuntime::onExit(RobotState s) {
    if (s == RobotState::SLEEP) {
        // Leaving sleep: the panel and brightness must be restored BEFORE any
        // wake animation draws a frame, otherwise the first part of waking up
        // happens on a dark screen.
        displayMgr.setPanelOn(true);
        displayMgr.setBrightness(userBrightness);
        panelOffForDeepSleep = false;
    }
}

bool RobotRuntime::animationFinished(uint32_t now) const {
    if (now - stateEnteredMs < Config::STATE_MIN_DWELL_MS) return false;
    if (!anim) return true;
    return !anim->isPlaying();
}

void RobotRuntime::playAndHold(AnimId id, RobotState s, bool mirrored) {
    changeState(s);
    if (anim) anim->play(id, mirrored);
}

void RobotRuntime::enterRest() {
    if (restState == RobotState::SLEEP && current != RobotState::SLEEP) {
        beginSleep();          // wind back down rather than snapping to black
    } else {
        changeState(RobotState::IDLE);
    }
}

void RobotRuntime::markInteraction() {
    lastInteractionMs = millis();
    drowsyAnnounced = false;
    sleepAnnounced = false;
}

// ------------------------------------------------------------ sleep / wake

void RobotRuntime::beginSleep() {
    if (current == RobotState::SLEEP || current == RobotState::SLEEP_ENTERING) return;
    restState = RobotState::SLEEP;
    playAndHold(AnimId::SLEEP_TRANSITION, RobotState::SLEEP_ENTERING);
}

void RobotRuntime::beginWake(bool permanent) {
    // Panel first, animation second. onExit(SLEEP) also covers this, but doing
    // it explicitly here means the ordering is impossible to break by accident.
    displayMgr.setPanelOn(true);
    displayMgr.setBrightness(userBrightness);

    // A temporary wake (a notification arriving during sleep) leaves restState
    // as SLEEP, so the robot puts itself back to bed afterwards.
    if (permanent) {
        restState = RobotState::IDLE;
        markInteraction();
    }

    playAndHold(AnimId::WAKE_UP, RobotState::WAKING);
}

// ---------------------------------------------------------------- events

void RobotRuntime::handleWhileAsleep(const RobotEvent& ev) {
    switch (ev.type) {
        case EventType::TOUCH_1_LONG:
        case EventType::NET_WAKE_COMMAND:
            LOG_INFO("STATE", "waking (explicit request)");
            beginWake(true);
            break;

        case EventType::IMU_MOVEMENT:
            // Deliberately a higher bar than the plain movement threshold:
            // sensor noise and a passing truck must not wake the robot.
            if (ev.floatPayload >= Config::IMU_WAKE_THRESHOLD) {
                LOG_INFO("STATE", String("waking (movement ") +
                                  String(ev.floatPayload, 2) + " g)");
                beginWake(true);
            }
            break;

        case EventType::IMU_SHAKE:
        case EventType::IMU_STRONG_SHAKE:
            LOG_INFO("STATE", "waking (shaken)");
            beginWake(true);
            break;

        case EventType::IMU_FALL:
            beginWake(true);
            pendingNotification = false;
            playAndHold(AnimId::FALL_REACTION, RobotState::INTERACTION);
            break;

        case EventType::NET_NOTIFICATION:
            // Wake, react, then go back to sleep -- restState stays SLEEP.
            LOG_INFO("STATE", "waking for notification, will return to sleep");
            pendingNotification = true;
            beginWake(false);
            break;

        case EventType::SYS_ERROR:
            beginWake(true);
            reportError("system error while asleep");
            break;

        default:
            LOG_TRACE("EVENT", String("ignored while asleep: ") + eventName(ev.type));
            break;
    }
}

void RobotRuntime::handleAwake(const RobotEvent& ev) {
    switch (ev.type) {
        // --- touch --------------------------------------------------------
        case EventType::TOUCH_1_SHORT:                       // PET
            markInteraction();
            playAndHold(AnimId::PET_REACTION, RobotState::INTERACTION);
            break;

        case EventType::TOUCH_1_LONG:                        // WAKE (already awake)
            markInteraction();
            playAndHold(AnimId::VERY_HAPPY, RobotState::INTERACTION);
            break;

        case EventType::TOUCH_2_SHORT:                       // NEXT_TASK
        case EventType::NET_NEXT_TASK:
            requestNextTask();
            break;

        case EventType::TOUCH_2_LONG:                        // TASK_ACTION
        case EventType::NET_TASK_ACTION:
            requestTaskAction();
            break;

        // --- IMU ----------------------------------------------------------
        case EventType::IMU_TILT_LEFT:
            markInteraction();
            playAndHold(AnimId::TILT_REACTION, RobotState::INTERACTION, true);
            break;
        case EventType::IMU_TILT_RIGHT:
            markInteraction();
            playAndHold(AnimId::TILT_REACTION, RobotState::INTERACTION, false);
            break;
        case EventType::IMU_TILT_FORWARD:
            markInteraction();
            playAndHold(AnimId::LOOK_DOWN, RobotState::INTERACTION);
            break;
        case EventType::IMU_TILT_BACKWARD:
            markInteraction();
            playAndHold(AnimId::LOOK_UP, RobotState::INTERACTION);
            break;

        case EventType::IMU_TILT_RELEASE:
            // Returning to level is not itself a reaction; just settle.
            if (current == RobotState::INTERACTION) enterRest();
            break;

        case EventType::IMU_MOVEMENT:
            markInteraction();     // enough to postpone sleep, not to react
            break;

        case EventType::IMU_SHAKE:
            markInteraction();
            playAndHold(AnimId::SHAKE_REACTION, RobotState::INTERACTION);
            break;

        case EventType::IMU_STRONG_SHAKE:
            markInteraction();
            playAndHold(AnimId::SHOCKED, RobotState::INTERACTION);
            break;

        case EventType::IMU_FREE_FALL:
            playAndHold(AnimId::SCARED, RobotState::INTERACTION);
            break;

        case EventType::IMU_IMPACT:
            // An impact on its own is a bump, not a fall.
            playAndHold(AnimId::STARTLED, RobotState::INTERACTION);
            break;

        case EventType::IMU_FALL:
            markInteraction();
            playAndHold(AnimId::FALL_REACTION, RobotState::INTERACTION);
            break;

        // --- network ------------------------------------------------------
        case EventType::NET_NOTIFICATION:
            markInteraction();
            playAndHold(AnimId::NOTIFICATION, RobotState::NOTIFICATION);
            break;

        case EventType::NET_SLEEP_COMMAND:
            beginSleep();
            break;

        case EventType::NET_WAKE_COMMAND:
            markInteraction();
            break;   // already awake

        case EventType::NET_CLIENT_CONNECTED:
            playAndHold(AnimId::CONNECTION_ESTABLISHED, RobotState::INTERACTION);
            break;

        case EventType::NET_CLIENT_DISCONNECTED:
            playAndHold(AnimId::CONNECTION_LOST, RobotState::INTERACTION);
            break;

        // --- internal -----------------------------------------------------
        case EventType::SYS_DROWSY_TIMEOUT:
            playAndHold(AnimId::GETTING_SLEEPY, RobotState::INTERACTION);
            break;

        case EventType::SYS_IDLE_TIMEOUT:
            beginSleep();
            break;

        case EventType::SYS_ERROR:
            reportError("system error event");
            break;

        default:
            break;
    }
}

void RobotRuntime::processEvents() {
    RobotEvent ev;
    while (events.pop(ev)) {
        if (current == RobotState::SLEEP || current == RobotState::SLEEP_ENTERING) {
            handleWhileAsleep(ev);
            continue;
        }

        // Priority gate: a low-priority event cannot disturb a state that is
        // busy with something more important.
        if (ev.priority < minPriorityFor(current)) {
            LOG_TRACE("EVENT", String("deferred ") + eventName(ev.type) +
                               " in " + stateName(current));
            continue;
        }

        handleAwake(ev);
    }
}

// ------------------------------------------------------------ state update

void RobotRuntime::updateStateMachine(uint32_t now) {
    bool done = animationFinished(now);
    bool timedOut = (now - stateEnteredMs) > Config::STATE_SAFETY_TIMEOUT_MS;

    if (timedOut && current != RobotState::IDLE && current != RobotState::SLEEP) {
        LOG_WARN("STATE", String(stateName(current)) + " exceeded safety timeout");
        if (current == RobotState::SLEEP_ENTERING) {
            changeState(RobotState::SLEEP);
        } else {
            enterRest();
        }
        return;
    }

    switch (current) {
        case RobotState::BOOT:
            if (done) changeState(RobotState::IDLE);
            break;

        case RobotState::WAKING:
            if (!done) break;
            if (pendingNotification) {
                pendingNotification = false;
                playAndHold(AnimId::NOTIFICATION, RobotState::NOTIFICATION);
            } else {
                enterRest();
            }
            break;

        case RobotState::INTERACTION:
        case RobotState::NOTIFICATION:
        case RobotState::TASK:
            if (done) enterRest();
            break;

        case RobotState::SLEEP_ENTERING:
            if (done) changeState(RobotState::SLEEP);
            break;

        case RobotState::SLEEP:
            // Only now, well after the animated wind-down, does the panel go
            // dark. Sleep is never an instant blackout.
            if (!panelOffForDeepSleep &&
                (now - stateEnteredMs) > Config::DEEP_SLEEP_AFTER_MS) {
                panelOffForDeepSleep = true;
                if (anim) anim->play(AnimId::DEEP_SLEEP);
                displayMgr.setPanelOn(false);
                LOG_INFO("STATE", "deep sleep - panel off");
            }
            break;

        case RobotState::ERROR:
            if (done) playAndHold(AnimId::RECOVERY, RobotState::INTERACTION);
            break;

        case RobotState::IDLE:
        default:
            break;
    }
}

void RobotRuntime::updateIdleTimers(uint32_t now) {
    if (current != RobotState::IDLE) return;

    uint32_t idleFor = now - lastInteractionMs;

    if (!drowsyAnnounced && idleFor > Config::IDLE_DROWSY_TIMEOUT_MS) {
        drowsyAnnounced = true;
        events.push(EventType::SYS_DROWSY_TIMEOUT, EventPriority::PRIO_LOW);
        return;
    }

    if (!sleepAnnounced && idleFor > Config::IDLE_SLEEP_TIMEOUT_MS) {
        sleepAnnounced = true;
        events.push(EventType::SYS_IDLE_TIMEOUT, EventPriority::PRIO_MEDIUM);
    }
}

void RobotRuntime::update() {
    touchMgr.update();
    imuMgr.update();

    processEvents();

    // Read the clock AFTER event handling, not before. processEvents() can
    // enter a new state and stamp stateEnteredMs / lastInteractionMs with a
    // millis() value LATER than one sampled at the top of update(); the
    // unsigned subtractions below would then wrap to ~4e9 and trip every
    // timeout on the very tick the state was entered.
    uint32_t now = millis();

    if (anim) {
        anim->update();
        SoundId snd = anim->consumePendingSound();
        // A sleeping robot should not make noise at people.
        if (snd != SoundId::NONE && current != RobotState::SLEEP) {
            buzzerMgr.play(snd);
        }
    }
    buzzerMgr.update();

    updateStateMachine(now);
    updateIdleTimers(now);
}

// -------------------------------------------------------------- commands

bool RobotRuntime::requestEmotion(const char* name) {
    Emotion e;
    if (!anim || !Emotions::fromName(name, e)) return false;
    markInteraction();
    if (current == RobotState::SLEEP || current == RobotState::SLEEP_ENTERING) {
        beginWake(true);
    }
    anim->setEmotion(e, 450);
    return true;
}

bool RobotRuntime::requestAnimation(const char* name) {
    AnimId id;
    if (!anim || !AnimLib::fromName(name, id)) return false;
    markInteraction();

    if (current == RobotState::SLEEP || current == RobotState::SLEEP_ENTERING) {
        beginWake(true);
    }
    // Named animations are honoured as themselves. They are NOT collapsed into
    // an emotion -- "shake_reaction" plays shake_reaction, not "surprised".
    playAndHold(id, RobotState::INTERACTION);
    return true;
}

bool RobotRuntime::requestSound(const char* name) {
    SoundId id;
    if (!soundFromName(name, id) || id == SoundId::NONE) return false;
    buzzerMgr.play(id);
    return true;
}

void RobotRuntime::requestSleep() {
    events.push(EventType::NET_SLEEP_COMMAND, EventPriority::PRIO_HIGH);
}

void RobotRuntime::requestWake() {
    events.push(EventType::NET_WAKE_COMMAND, EventPriority::PRIO_HIGH);
}

void RobotRuntime::requestNotification() {
    events.push(EventType::NET_NOTIFICATION, EventPriority::PRIO_HIGH);
}

void RobotRuntime::requestNextTask() {
    task = (uint8_t)((task + 1) % Config::TASK_COUNT);
    markInteraction();
    LOG_INFO("TASK", String("next task -> ") + task + "/" + Config::TASK_COUNT);
    playAndHold(AnimId::TASK_REACTION, RobotState::TASK);
}

void RobotRuntime::requestTaskAction() {
    markInteraction();
    LOG_INFO("TASK", String("action on task ") + task);
    playAndHold(AnimId::TASK_SUCCESS, RobotState::TASK);
}

void RobotRuntime::setBrightness(uint8_t level) {
    userBrightness = level;
    // Do not fight the sleep dimming; it is restored on wake.
    if (current != RobotState::SLEEP) displayMgr.setBrightness(level);
}

void RobotRuntime::reportError(const char* reason) {
    LOG_ERROR("STATE", String("error: ") + (reason ? reason : "unknown"));
    if (anim) playAndHold(AnimId::ERROR, RobotState::ERROR);
}
