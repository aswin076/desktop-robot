#ifndef EMOTION_LIBRARY_H
#define EMOTION_LIBRARY_H

#include "FaceParams.h"

enum class Emotion : uint8_t {
    NEUTRAL = 0,
    HAPPY,
    SAD,
    ANGRY,
    SLEEPY,
    SURPRISED,
    CURIOUS,
    CONFUSED,
    EXCITED,
    SCARED,
    SHY,
    PROUD,
    THINKING,
    FOCUSED,
    LOVE,
    BORED,
    TIRED,
    EMBARRASSED,
    ASLEEP,       // eyes shut; the resting face of the SLEEP state
    _COUNT
};

namespace Emotions {

// The baseline face every emotion is built from.
FaceParams neutral();

// A configuration of face parameters -- not a separate renderer.
FaceParams get(Emotion e);

const char* name(Emotion e);
bool fromName(const char* s, Emotion& out);

// How lively an emotion should feel. The animation engine uses these to scale
// blink rate, idle frequency and breathing depth so that e.g. SLEEPY blinks
// slowly and EXCITED fidgets, without hard-coding that per emotion elsewhere.
struct EmotionDynamics {
    float blinkIntervalScale;  // >1 = blinks less often
    float blinkSpeedScale;     // >1 = slower lid movement
    float idleIntervalScale;   // >1 = looks around less often
    float breathAmplitude;     // px of vertical breathing
    float breathPeriodMs;
};
EmotionDynamics dynamics(Emotion e);

} // namespace Emotions

#endif // EMOTION_LIBRARY_H
