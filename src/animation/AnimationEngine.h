#ifndef ANIMATION_ENGINE_H
#define ANIMATION_ENGINE_H

#include "AnimationLibrary.h"
#include "AnimationTypes.h"
#include "../face/FaceRenderer.h"

// Owns everything that decides what the face looks like this frame:
//
//   resting expression  (the emotion the robot is "in")
//        + running animation, if any
//        + breathing
//        + automatic blinking
//        = rendered frame
//
// Nothing here blocks. update() is expected to be called every loop; it paces
// itself to the target frame interval and returns immediately in between.
class AnimationEngine {
public:
    explicit AnimationEngine(FaceRenderer* renderer);

    void init(Emotion startEmotion = Emotion::NEUTRAL);
    void update();

    // --- expression -------------------------------------------------------
    void setEmotion(Emotion e, uint32_t transitionMs = 400);
    Emotion getEmotion() const { return baseEmotion; }

    // --- animation --------------------------------------------------------
    // Refuses the request and returns false if something higher priority is
    // already running -- that is what keeps an idle glance from cancelling a
    // fall reaction.
    bool play(AnimId id, bool mirrored = false);
    bool playByName(const char* name, bool mirrored = false);
    void stop();

    bool isPlaying() const { return current != nullptr; }
    AnimId currentId() const { return currentAnimId; }
    const char* currentName() const { return current ? current->name : "none"; }
    AnimPriority currentPriority() const;

    // --- ambient behaviour ------------------------------------------------
    void setIdleEnabled(bool on);
    void setBlinkEnabled(bool on) { blinkEnabled = on; }
    // Nudges the idle scheduler out so a fresh interaction is not immediately
    // interrupted by the robot deciding to look at the ceiling.
    void deferIdle(uint32_t ms);

    // --- audio hand-off ---------------------------------------------------
    // The engine never touches the buzzer itself; the runtime drains this.
    SoundId consumePendingSound();

    // --- diagnostics ------------------------------------------------------
    float getFps() const { return renderer ? renderer->getFps() : 0.0f; }
    const FaceParams& lastFrame() const { return rendered; }

private:
    FaceRenderer* renderer;

    // Resting expression, and its own transition.
    Emotion    baseEmotion;
    FaceParams baseFrom;
    FaceParams baseTo;
    bool       baseTransitioning;
    uint32_t   baseStart;
    uint32_t   baseDuration;

    // Animation playback.
    const Animation* current;
    AnimId     currentAnimId;
    uint8_t    stepIndex;
    uint32_t   stepStart;
    bool       inHold;
    bool       returning;      // final blend back to the resting face
    bool       mirror;
    FaceParams stepFrom;
    FaceParams stepTarget;

    // Automatic blinking.
    bool     blinkEnabled;
    bool     blinking;
    uint32_t blinkStart;
    uint32_t nextBlink;
    float    blinkValue;

    // Idle scheduler.
    bool     idleEnabled;
    uint32_t nextIdle;

    SoundId    pendingSound;
    uint32_t   lastFrameMs;
    FaceParams rendered;

    FaceParams restingFace() const;
    FaceParams buildStepTarget(const AnimStep& step) const;
    void       beginStep(uint8_t index, uint32_t now);
    void       advance(uint32_t now);
    void       updateBlink(uint32_t now, const Emotions::EmotionDynamics& dyn);
    void       updateIdle(uint32_t now, const Emotions::EmotionDynamics& dyn);
    void       scheduleBlink(uint32_t now, const Emotions::EmotionDynamics& dyn);
    void       scheduleIdle(uint32_t now, const Emotions::EmotionDynamics& dyn);
};

#endif // ANIMATION_ENGINE_H
