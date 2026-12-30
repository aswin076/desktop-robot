#include "AnimationEngine.h"

#include <math.h>

#include "../config/RobotConfig.h"
#include "../diagnostics/DiagnosticsManager.h"

namespace {

// Applies an animation's sparse delta on top of an emotion's face.
FaceParams applyMod(FaceParams f, const FaceMod& m, bool mirror) {
    float dirX = mirror ? -1.0f : 1.0f;

    f.gazeX   += m.gazeX * dirX;
    f.gazeY   += m.gazeY;
    f.offsetX += m.offsetX * dirX;
    f.offsetY += m.offsetY;
    f.scale   *= m.scale;
    f.spacing += m.spacing;
    f.blink    = m.blink;

    // Under mirroring the per-eye asymmetries swap sides, so a tilt reaction
    // leans the correct way for either direction from one definition.
    float lLid = mirror ? m.rLid  : m.lLid;
    float rLid = mirror ? m.lLid  : m.rLid;
    float lEyeY = mirror ? m.rEyeY : m.lEyeY;
    float rEyeY = mirror ? m.lEyeY : m.rEyeY;

    f.left.upperLid  += lLid;
    f.right.upperLid += rLid;
    f.left.lowerLid  += m.squint;
    f.right.lowerLid += m.squint;
    f.left.lidTilt   += m.tilt;
    f.right.lidTilt  += m.tilt;
    f.left.offsetY   += lEyeY;
    f.right.offsetY  += rEyeY;

    if (m.mouthOpen != 0.0f) f.mouth.openH += m.mouthOpen;
    if (m.mouthShow > f.mouth.visible) f.mouth.visible = m.mouthShow;

    // Lids are fractions of eye height; letting them run past the ends makes
    // the renderer's min-band clamp fight the shape.
    float* lids[] = { &f.left.upperLid, &f.right.upperLid,
                      &f.left.lowerLid, &f.right.lowerLid };
    for (float* p : lids) {
        if (*p < 0.0f) *p = 0.0f;
        if (*p > 1.0f) *p = 1.0f;
    }
    if (f.scale < 0.1f) f.scale = 0.1f;

    return f;
}

} // namespace

AnimationEngine::AnimationEngine(FaceRenderer* r)
    : renderer(r),
      baseEmotion(Emotion::NEUTRAL),
      baseTransitioning(false), baseStart(0), baseDuration(0),
      current(nullptr), currentAnimId(AnimId::IDLE_BREATHING),
      stepIndex(0), stepStart(0), inHold(false), returning(false), mirror(false),
      blinkEnabled(true), blinking(false), blinkStart(0), nextBlink(0), blinkValue(0.0f),
      idleEnabled(true), nextIdle(0),
      pendingSound(SoundId::NONE), lastFrameMs(0) {}

void AnimationEngine::init(Emotion startEmotion) {
    baseEmotion = startEmotion;
    baseTo = Emotions::get(startEmotion);
    baseFrom = baseTo;
    baseTransitioning = false;
    rendered = baseTo;

    uint32_t now = millis();
    lastFrameMs = now;
    Emotions::EmotionDynamics dyn = Emotions::dynamics(baseEmotion);
    scheduleBlink(now, dyn);
    scheduleIdle(now, dyn);
}

// ---------------------------------------------------------------- expression

void AnimationEngine::setEmotion(Emotion e, uint32_t transitionMs) {
    if (e == baseEmotion && !baseTransitioning) return;

    baseFrom = restingFace();
    baseTo = Emotions::get(e);
    baseEmotion = e;

    if (transitionMs == 0) {
        baseTransitioning = false;
        baseFrom = baseTo;
    } else {
        baseTransitioning = true;
        baseStart = millis();
        baseDuration = transitionMs;
    }

    LOG_DEBUG("ANIMATION", String("emotion -> ") + Emotions::name(e));
}

FaceParams AnimationEngine::restingFace() const {
    if (!baseTransitioning) return baseTo;
    uint32_t elapsed = millis() - baseStart;
    if (elapsed >= baseDuration) return baseTo;
    float t = Ease::apply(Easing::EASE_IN_OUT, (float)elapsed / (float)baseDuration);
    return lerpFace(baseFrom, baseTo, t);
}

// ----------------------------------------------------------------- animation

AnimPriority AnimationEngine::currentPriority() const {
    return current ? current->priority : AnimPriority::PRIO_IDLE;
}

FaceParams AnimationEngine::buildStepTarget(const AnimStep& step) const {
    FaceParams base = (step.emotion == EMOTION_KEEP) ? restingFace()
                                                     : Emotions::get(step.emotion);
    return applyMod(base, step.mod, mirror);
}

void AnimationEngine::beginStep(uint8_t index, uint32_t now) {
    stepIndex = index;
    stepStart = now;
    inHold = false;
    stepFrom = rendered;
    stepTarget = buildStepTarget(current->steps[index]);
}

bool AnimationEngine::play(AnimId id, bool mirrored) {
    const Animation& a = AnimLib::get(id);

    // Priority gate. Equal priority is allowed to retrigger (a second pet
    // should restart the pet reaction), but lower priority is refused outright.
    if (current && !returning && a.priority < current->priority) {
        LOG_TRACE("ANIMATION", String("refused ") + a.name + " (busy with " + current->name + ")");
        return false;
    }

    current = &a;
    currentAnimId = id;
    mirror = mirrored;
    returning = false;

    // The animation's own keyframes drive the visuals, so the resting emotion
    // is switched immediately and silently -- it is only used as the target to
    // blend back to when the sequence ends.
    if (a.resultEmotion != EMOTION_KEEP) {
        baseEmotion = a.resultEmotion;
        baseTo = Emotions::get(a.resultEmotion);
        baseFrom = baseTo;
        baseTransitioning = false;
    }

    uint32_t now = millis();
    beginStep(0, now);

    if (a.sound != SoundId::NONE) pendingSound = a.sound;
    if (a.suppressBlink) { blinking = false; blinkValue = 0.0f; }

    deferIdle(400);
    LOG_DEBUG("ANIMATION", a.name);
    return true;
}

bool AnimationEngine::playByName(const char* name, bool mirrored) {
    AnimId id;
    if (!AnimLib::fromName(name, id)) return false;
    return play(id, mirrored);
}

void AnimationEngine::stop() {
    if (!current) return;
    returning = true;
    stepFrom = rendered;
    stepTarget = restingFace();
    stepStart = millis();
    inHold = false;
}

void AnimationEngine::advance(uint32_t now) {
    while (current) {
        if (returning) {
            uint32_t d = current->returnMs ? current->returnMs : 1;
            if (now - stepStart >= d) {
                current = nullptr;
                returning = false;
            }
            return;
        }

        const AnimStep& step = current->steps[stepIndex];

        if (!inHold) {
            if (now - stepStart < step.durationMs) return;
            inHold = true;
            stepStart = now;
        }

        if (now - stepStart < step.holdMs) return;

        uint8_t next = stepIndex + 1;
        if (next < current->stepCount) {
            beginStep(next, now);
        } else if (current->loop) {
            beginStep(0, now);
        } else {
            // Sequence finished: blend back to the resting expression.
            returning = true;
            stepFrom = rendered;
            stepTarget = restingFace();
            stepStart = now;
            inHold = false;
            return;
        }
    }
}

// -------------------------------------------------------------------- blink

void AnimationEngine::scheduleBlink(uint32_t now, const Emotions::EmotionDynamics& dyn) {
    uint32_t base = (uint32_t)random((long)Config::BLINK_MIN_INTERVAL_MS,
                                     (long)Config::BLINK_MAX_INTERVAL_MS);
    nextBlink = now + (uint32_t)(base * dyn.blinkIntervalScale);
}

void AnimationEngine::updateBlink(uint32_t now, const Emotions::EmotionDynamics& dyn) {
    bool suppressed = !blinkEnabled || (current && current->suppressBlink && !returning);

    if (suppressed) {
        blinking = false;
        blinkValue = 0.0f;
        if (now >= nextBlink) scheduleBlink(now, dyn);   // do not blink the moment it ends
        return;
    }

    if (blinking) {
        uint32_t closeMs = (uint32_t)(Config::BLINK_CLOSE_MS * dyn.blinkSpeedScale);
        uint32_t openMs  = (uint32_t)(Config::BLINK_OPEN_MS * dyn.blinkSpeedScale);
        if (closeMs == 0) closeMs = 1;
        if (openMs == 0) openMs = 1;

        uint32_t t = now - blinkStart;
        if (t < closeMs) {
            blinkValue = Ease::apply(Easing::EASE_IN, (float)t / closeMs);
        } else if (t < closeMs + openMs) {
            blinkValue = 1.0f - Ease::apply(Easing::EASE_OUT, (float)(t - closeMs) / openMs);
        } else {
            blinking = false;
            blinkValue = 0.0f;
            scheduleBlink(now, dyn);
        }
    } else if (now >= nextBlink) {
        blinking = true;
        blinkStart = now;
    }
}

// --------------------------------------------------------------------- idle

void AnimationEngine::setIdleEnabled(bool on) {
    idleEnabled = on;
    if (on) {
        Emotions::EmotionDynamics dyn = Emotions::dynamics(baseEmotion);
        scheduleIdle(millis(), dyn);
    }
}

void AnimationEngine::deferIdle(uint32_t ms) {
    uint32_t target = millis() + ms;
    if (target > nextIdle) nextIdle = target;
}

void AnimationEngine::scheduleIdle(uint32_t now, const Emotions::EmotionDynamics& dyn) {
    uint32_t base = (uint32_t)random((long)Config::IDLE_ACTION_MIN_MS,
                                     (long)Config::IDLE_ACTION_MAX_MS);
    nextIdle = now + (uint32_t)(base * dyn.idleIntervalScale);
}

void AnimationEngine::updateIdle(uint32_t now, const Emotions::EmotionDynamics& dyn) {
    if (!idleEnabled) return;
    if (current) return;              // never interrupt a real animation
    if (now < nextIdle) return;

    uint8_t n = 0;
    const AnimId* pool = AnimLib::idlePool(n);
    if (n == 0) return;

    play(pool[random(0, (long)n)], random(0, 2) == 0);
    scheduleIdle(now, dyn);
}

// -------------------------------------------------------------------- audio

SoundId AnimationEngine::consumePendingSound() {
    SoundId s = pendingSound;
    pendingSound = SoundId::NONE;
    return s;
}

// ------------------------------------------------------------------- update

void AnimationEngine::update() {
    if (!renderer || !renderer->ready()) return;

    uint32_t now = millis();
    if (now - lastFrameMs < Config::FRAME_INTERVAL_MS) return;
    lastFrameMs = now;

    Emotions::EmotionDynamics dyn = Emotions::dynamics(baseEmotion);

    if (baseTransitioning && (now - baseStart) >= baseDuration) {
        baseTransitioning = false;
        baseFrom = baseTo;
    }

    updateIdle(now, dyn);
    advance(now);

    FaceParams face;

    if (current) {
        uint32_t dur;
        float raw;
        Easing ease;

        if (returning) {
            dur = current->returnMs ? current->returnMs : 1;
            ease = Easing::EASE_IN_OUT;
            // Keep chasing the resting face: the emotion may still be moving.
            stepTarget = restingFace();
        } else {
            const AnimStep& step = current->steps[stepIndex];
            dur = step.durationMs ? step.durationMs : 1;
            ease = step.easing;
            if (step.emotion == EMOTION_KEEP) {
                stepTarget = applyMod(restingFace(), step.mod, mirror);
            }
        }

        uint32_t elapsed = now - stepStart;
        raw = inHold ? 1.0f : (float)elapsed / (float)dur;
        if (raw > 1.0f) raw = 1.0f;
        face = lerpFace(stepFrom, stepTarget, Ease::apply(ease, raw));
    } else {
        face = restingFace();
    }

    // Breathing: always present, so the robot is never perfectly still.
    if (dyn.breathPeriodMs > 1.0f) {
        float phase = (float)(now % (uint32_t)dyn.breathPeriodMs) / dyn.breathPeriodMs;
        face.offsetY += sinf(phase * 2.0f * (float)PI) * dyn.breathAmplitude;
    }

    updateBlink(now, dyn);
    if (blinkValue > face.blink) face.blink = blinkValue;

    rendered = face;
    renderer->render(face);
}
