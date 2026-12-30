#ifndef SOUND_ID_H
#define SOUND_ID_H

#include <Arduino.h>

// Named sound patterns. Declared separately from BuzzerManager so the
// animation library can reference sounds without depending on the audio
// implementation.
enum class SoundId : uint8_t {
    NONE = 0,
    STARTUP,
    WAKE,
    SLEEP,
    PET,
    NOTIFICATION,
    SHAKE,
    FALL,
    TASK,
    SUCCESS,
    ERROR,
    BLIP,        // tiny UI tick
    CURIOUS,
    SAD,
    LAUGH,
    _COUNT
};

const char* soundName(SoundId id);
bool soundFromName(const char* s, SoundId& out);

#endif // SOUND_ID_H
