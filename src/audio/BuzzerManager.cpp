#include "BuzzerManager.h"

#include <driver/gpio.h>

#include "../config/RobotConfig.h"
#include "../diagnostics/DiagnosticsManager.h"

namespace {

constexpr uint8_t  LEDC_CHANNEL   = 0;
constexpr uint8_t  LEDC_RESOLUTION = 8;      // 0-255 duty
constexpr uint32_t LEDC_BASE_FREQ = 2000;

#define R    0        // rest
#define C5   523
#define D5   587
#define E5   659
#define F5   698
#define G5   784
#define A5   880
#define B5   988
#define C6   1047
#define D6   1175
#define E6   1319
#define F6   1397
#define G6   1568
#define A6   1760
#define C7   2093

const Note seqStartup[]      = { {C5,90}, {E5,90}, {G5,90}, {C6,180} };
const Note seqWake[]         = { {E5,80}, {G5,80}, {C6,160} };
const Note seqSleep[]        = { {C6,110}, {G5,110}, {E5,110}, {C5,220} };
const Note seqPet[]          = { {E6,70}, {G6,70}, {E6,110} };
const Note seqNotification[] = { {A5,120}, {R,50}, {A5,120}, {R,40}, {C6,160} };
const Note seqShake[]        = { {G5,60}, {C5,60}, {G5,60}, {C5,90} };
const Note seqFall[]         = { {C6,70}, {A5,70}, {F5,70}, {D5,70}, {C5,260} };
const Note seqTask[]         = { {D6,60}, {G6,90} };
const Note seqSuccess[]      = { {C6,70}, {E6,70}, {G6,70}, {C7,170} };
const Note seqError[]        = { {D5,160}, {R,50}, {C5,160}, {R,50}, {C5,260} };
const Note seqBlip[]         = { {A6,45} };
const Note seqCurious[]      = { {E5,70}, {A5,70}, {C6,90} };
const Note seqSad[]          = { {G5,150}, {E5,150}, {C5,300} };
const Note seqLaugh[]        = { {E6,60}, {R,30}, {E6,60}, {R,30}, {G6,60}, {R,30}, {E6,90} };

struct SoundEntry {
    const Note* notes;
    uint16_t    count;
};

#define ENTRY(a) { a, (uint16_t)(sizeof(a) / sizeof(Note)) }

const SoundEntry kSounds[] = {
    { nullptr, 0 },        // NONE
    ENTRY(seqStartup),
    ENTRY(seqWake),
    ENTRY(seqSleep),
    ENTRY(seqPet),
    ENTRY(seqNotification),
    ENTRY(seqShake),
    ENTRY(seqFall),
    ENTRY(seqTask),
    ENTRY(seqSuccess),
    ENTRY(seqError),
    ENTRY(seqBlip),
    ENTRY(seqCurious),
    ENTRY(seqSad),
    ENTRY(seqLaugh),
};

static_assert(sizeof(kSounds) / sizeof(kSounds[0]) == (size_t)SoundId::_COUNT,
              "Sound sequence table is out of sync with the SoundId enum");

} // namespace

// ---------------------------------------------------------------------------

void BuzzerManager::silenceEarly() {
    // GPIO43 comes out of reset wired to UART0 TX, which idles HIGH and carries
    // the bootloader banner. Resetting the pin drops it out of the IO mux, then
    // we park it low so the buzzer is quiet before anything else runs.
    gpio_reset_pin((gpio_num_t)Config::PIN_BUZZER);
    pinMode(Config::PIN_BUZZER, OUTPUT);
    digitalWrite(Config::PIN_BUZZER, LOW);
}

BuzzerManager::BuzzerManager()
    : sequence(nullptr), length(0), index(0), noteStart(0),
      playing(false), enabled(true), volume(Config::BUZZER_VOLUME), attached(false) {}

void BuzzerManager::init() {
    silenceEarly();

    ledcSetup(LEDC_CHANNEL, LEDC_BASE_FREQ, LEDC_RESOLUTION);
    ledcAttachPin(Config::PIN_BUZZER, LEDC_CHANNEL);
    ledcWrite(LEDC_CHANNEL, 0);
    attached = true;

    LOG_INFO("AUDIO", "Buzzer ready on GPIO43 (detached from UART0)");
}

void BuzzerManager::setVolume(uint8_t v) {
    volume = v;
    if (playing && sequence && sequence[index].frequency > 0) {
        toneOn(sequence[index].frequency);   // apply immediately
    }
}

void BuzzerManager::setEnabled(bool on) {
    enabled = on;
    if (!on) stop();
}

void BuzzerManager::toneOn(uint16_t freq) {
    if (!attached || freq == 0) { toneOff(); return; }
    ledcWriteTone(LEDC_CHANNEL, freq);
    // ledcWriteTone forces 50% duty; re-apply the volume as duty afterwards.
    uint32_t duty = (uint32_t)volume >> 1;   // cap at ~50%, a square wave's max
    if (duty == 0) duty = 0;
    ledcWrite(LEDC_CHANNEL, duty);
}

void BuzzerManager::toneOff() {
    if (!attached) return;
    ledcWrite(LEDC_CHANNEL, 0);
}

void BuzzerManager::play(SoundId id) {
    uint8_t i = (uint8_t)id;
    if (i == 0 || i >= (uint8_t)SoundId::_COUNT) return;
    playSequence(kSounds[i].notes, kSounds[i].count);
}

void BuzzerManager::playSequence(const Note* notes, uint16_t count) {
    if (!enabled || !notes || count == 0) return;
    sequence = notes;
    length = count;
    index = 0;
    playing = true;
    startNote();
}

void BuzzerManager::startNote() {
    if (!playing || index >= length) { stop(); return; }
    noteStart = millis();
    toneOn(sequence[index].frequency);
}

void BuzzerManager::stop() {
    playing = false;
    sequence = nullptr;
    length = 0;
    index = 0;
    toneOff();
}

void BuzzerManager::update() {
    if (!playing || !sequence) return;
    if (millis() - noteStart < sequence[index].durationMs) return;

    index++;
    if (index >= length) {
        stop();
        return;
    }
    startNote();
}
