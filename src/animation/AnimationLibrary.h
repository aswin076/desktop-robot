#ifndef ANIMATION_LIBRARY_H
#define ANIMATION_LIBRARY_H

#include "AnimationTypes.h"

namespace AnimLib {

// Every animation is a real keyframe sequence, not just an identifier. Playing
// one by name and playing it by id reach exactly the same steps.
const Animation& get(AnimId id);

bool fromName(const char* name, AnimId& out);
const char* name(AnimId id);

constexpr uint8_t count() { return (uint8_t)AnimId::_COUNT; }

// Total wall-clock time the sequence takes, including the blend back to the
// resting face. Returns 0 for looping animations, which never finish.
// The state machine uses this only as a safety cap -- states normally end when
// the animation actually reports it has finished.
uint32_t totalDurationMs(AnimId id);

// Ambient animations the idle scheduler is allowed to pick from.
const AnimId* idlePool(uint8_t& outCount);

} // namespace AnimLib

#endif // ANIMATION_LIBRARY_H
