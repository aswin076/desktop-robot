#ifndef EASING_H
#define EASING_H

#include <Arduino.h>

enum class Easing : uint8_t {
    LINEAR,
    EASE_IN,
    EASE_OUT,
    EASE_IN_OUT,
    SMOOTH_STEP,
    EASE_OUT_BACK,  // slight overshoot, good for "pop" reactions
    EASE_OUT_ELASTIC,
    EASE_IN_BACK
};

namespace Ease {

inline float clamp01(float t) { return t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t); }

inline float apply(Easing e, float t) {
    t = clamp01(t);
    switch (e) {
        case Easing::LINEAR:
            return t;
        case Easing::EASE_IN:
            return t * t;
        case Easing::EASE_OUT:
            return 1.0f - (1.0f - t) * (1.0f - t);
        case Easing::EASE_IN_OUT:
            return t < 0.5f ? 2.0f * t * t : 1.0f - 2.0f * (1.0f - t) * (1.0f - t);
        case Easing::SMOOTH_STEP:
            return t * t * (3.0f - 2.0f * t);
        case Easing::EASE_OUT_BACK: {
            const float c1 = 1.70158f;
            const float c3 = c1 + 1.0f;
            float p = t - 1.0f;
            return 1.0f + c3 * p * p * p + c1 * p * p;
        }
        case Easing::EASE_IN_BACK: {
            const float c1 = 1.70158f;
            const float c3 = c1 + 1.0f;
            return c3 * t * t * t - c1 * t * t;
        }
        case Easing::EASE_OUT_ELASTIC: {
            if (t <= 0.0f) return 0.0f;
            if (t >= 1.0f) return 1.0f;
            const float c4 = (2.0f * PI) / 3.0f;
            return powf(2.0f, -10.0f * t) * sinf((t * 10.0f - 0.75f) * c4) + 1.0f;
        }
    }
    return t;
}

inline float lerp(float a, float b, float t) { return a + (b - a) * t; }

} // namespace Ease

#endif // EASING_H
