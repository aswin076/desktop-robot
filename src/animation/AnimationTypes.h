#ifndef ANIMATION_TYPES_H
#define ANIMATION_TYPES_H

#include <Arduino.h>

#include "../audio/SoundId.h"
#include "../core/Easing.h"
#include "../face/EmotionLibrary.h"
#include "../face/FaceParams.h"

// Sentinel meaning "this step does not change the underlying emotion; modify
// whatever the robot is already feeling". Lets one animation (e.g. a blink or a
// glance) be reused on top of any expression.
constexpr Emotion EMOTION_KEEP = Emotion::_COUNT;

// A sparse delta applied on top of an emotion's face. Only what an animation
// actually needs to move is listed; everything else keeps the emotion's value.
struct FaceMod {
    float gazeX   = 0.0f;
    float gazeY   = 0.0f;
    float offsetX = 0.0f;
    float offsetY = 0.0f;
    float scale   = 1.0f;   // multiplier
    float blink   = 0.0f;   // 0..1, combined with the automatic blink by max()
    float lLid    = 0.0f;   // added to left  upperLid
    float rLid    = 0.0f;   // added to right upperLid
    float squint  = 0.0f;   // added to both  lowerLid
    float tilt    = 0.0f;   // added to both  lidTilt
    float lEyeY   = 0.0f;   // per-eye vertical offset (head-cock, asymmetry)
    float rEyeY   = 0.0f;
    float spacing = 0.0f;   // added to eye spacing
    float mouthOpen = 0.0f; // added to mouth openH (yawn, laugh, gasp)
    float mouthShow = 0.0f; // raises mouth visibility toward this value
};

// One keyframe: ease from wherever the face currently is to this target over
// durationMs, then sit on it for holdMs.
struct AnimStep {
    Emotion  emotion;
    FaceMod  mod;
    uint16_t durationMs;
    uint16_t holdMs;
    Easing   easing;
};

// Behaviour priority. A running animation can only be interrupted by one of
// equal or higher priority, which is what stops an idle glance from stomping on
// a fall reaction.
// NOTE: the PRIO_ prefix is not decoration -- Arduino.h #defines LOW and HIGH,
// which would expand inside the enumerator list and fail to compile.
enum class AnimPriority : uint8_t {
    PRIO_IDLE     = 0,   // ambient; yields to everything
    PRIO_LOW      = 1,   // tilt
    PRIO_MEDIUM   = 2,   // pet, shake, task
    PRIO_HIGH     = 3,   // wake, notification
    PRIO_CRITICAL = 4    // fall, error
};

struct Animation {
    const char*     name;
    const AnimStep* steps;
    uint8_t         stepCount;
    AnimPriority    priority;

    // Emotion the robot is left in afterwards. EMOTION_KEEP restores whatever
    // it was feeling before the animation ran.
    Emotion  resultEmotion;

    uint16_t returnMs;      // blend back to the resting face
    SoundId  sound;         // fired once when the animation starts
    bool     suppressBlink; // hold off automatic blinking while this plays
    bool     loop;
};

// The 60-animation library. Order matches the numbering in the README.
enum class AnimId : uint8_t {
    // --- Idle ---------------------------------------------------------- 1-12
    IDLE_BREATHING = 0,
    BLINK_SINGLE,
    BLINK_DOUBLE,
    BLINK_SLOW,
    LOOK_LEFT,
    LOOK_RIGHT,
    LOOK_UP,
    LOOK_DOWN,
    LOOK_AROUND,
    CURIOUS_GLANCE,
    SLEEPY_GLANCE,
    MICRO_EXPRESSION,

    // --- Happy -------------------------------------------------------- 13-20
    HAPPY,
    VERY_HAPPY,
    EXCITED,
    CHEERFUL_BOUNCE,
    LAUGH,
    PROUD,
    AFFECTION,
    HAPPY_BLINK,

    // --- Sad ---------------------------------------------------------- 21-24
    SAD,
    DISAPPOINTED,
    SAD_LOOK_DOWN,
    SAD_BLINK,

    // --- Surprise ----------------------------------------------------- 25-27
    SURPRISED,
    SHOCKED,
    STARTLED,

    // --- Thinking ----------------------------------------------------- 28-31
    THINKING,
    CONFUSED,
    CURIOUS,
    FOCUSED,

    // --- Negative ----------------------------------------------------- 32-38
    ANGRY,
    ANNOYED,
    SCARED,
    EMBARRASSED,
    SHY,
    BORED,
    TIRED,

    // --- Sleep -------------------------------------------------------- 39-45
    GETTING_SLEEPY,
    YAWN,
    SLEEP_TRANSITION,
    SLEEPING,
    DEEP_SLEEP,
    SLEEP_BLINK,
    WAKE_UP,

    // --- Interaction -------------------------------------------------- 46-60
    PET_REACTION,
    SHAKE_REACTION,
    TILT_REACTION,
    FALL_REACTION,
    NOTIFICATION,
    TASK_REACTION,
    TASK_SUCCESS,
    TASK_ERROR,
    CONNECTION_ESTABLISHED,
    CONNECTION_LOST,
    STARTUP,
    ERROR,
    RECOVERY,
    CELEBRATION,
    RETURN_TO_IDLE,

    _COUNT
};

#endif // ANIMATION_TYPES_H
