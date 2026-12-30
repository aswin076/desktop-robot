#include "SoundId.h"

#include <strings.h>

namespace {
const char* const kSoundNames[] = {
    "none", "startup", "wake", "sleep", "pet", "notification", "shake",
    "fall", "task", "success", "error", "blip", "curious", "sad", "laugh"
};
static_assert(sizeof(kSoundNames) / sizeof(kSoundNames[0]) == (size_t)SoundId::_COUNT,
              "Sound name table is out of sync with the SoundId enum");
} // namespace

const char* soundName(SoundId id) {
    uint8_t i = (uint8_t)id;
    if (i >= (uint8_t)SoundId::_COUNT) return "none";
    return kSoundNames[i];
}

bool soundFromName(const char* s, SoundId& out) {
    if (!s || !*s) return false;
    for (uint8_t i = 0; i < (uint8_t)SoundId::_COUNT; i++) {
        if (strcasecmp(s, kSoundNames[i]) == 0) {
            out = (SoundId)i;
            return true;
        }
    }
    return false;
}
