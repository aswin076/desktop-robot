#ifndef BUZZER_MANAGER_H
#define BUZZER_MANAGER_H

#include <Arduino.h>

#include "SoundId.h"

struct Note {
    uint16_t frequency;  // 0 = rest
    uint16_t durationMs;
};

// Non-blocking tone sequencer on a LEDC channel.
//
// IMPORTANT -- the buzzer sits on GPIO43, which is also U0TXD. A UART TX line
// idles HIGH, so from reset until something claims the pin the buzzer is driven
// high and squeals, and the ROM bootloader's banner comes out of it as audible
// square waves. See silenceEarly().
class BuzzerManager {
public:
    // Call this as the FIRST statement in setup(), before Serial or anything
    // else. Detaches GPIO43 from UART0 and parks it low. Safe to call before
    // init(), and safe to call more than once.
    static void silenceEarly();

    BuzzerManager();

    void init();
    void update();

    void play(SoundId id);
    void playSequence(const Note* notes, uint16_t count);
    void stop();

    bool isPlaying() const { return playing; }

    // 0 = mute, 255 = loudest. Implemented as PWM duty; a passive buzzer gets
    // quieter, an active one is effectively on/off.
    void setVolume(uint8_t v);
    uint8_t getVolume() const { return volume; }

    void setEnabled(bool on);
    bool isEnabled() const { return enabled; }

private:
    const Note* sequence;
    uint16_t    length;
    uint16_t    index;
    uint32_t    noteStart;
    bool        playing;
    bool        enabled;
    uint8_t     volume;
    bool        attached;

    void startNote();
    void toneOn(uint16_t freq);
    void toneOff();
};

#endif // BUZZER_MANAGER_H
