#include "AnimationLibrary.h"

#include <strings.h>

// ===========================================================================
// The animation library.
//
// Each entry is a real sequence of keyframes. Steps ease from wherever the face
// currently is to their target, hold, then flow into the next step; when the
// sequence ends the engine blends back to the resting expression over returnMs.
//
// Shorthand:
//   S(emotion, durationMs, holdMs, easing, ...mods)
//   K = EMOTION_KEEP -- modify the current expression instead of replacing it,
//       which is what lets one glance or blink work on top of any mood.
// ===========================================================================

#define S(emo, dur, hold, ease, ...) { emo, FaceMod{__VA_ARGS__}, dur, hold, ease }
#define K EMOTION_KEEP

#define E_LIN Easing::LINEAR
#define E_IN  Easing::EASE_IN
#define E_OUT Easing::EASE_OUT
#define E_IO  Easing::EASE_IN_OUT
#define E_SS  Easing::SMOOTH_STEP
#define E_BACK Easing::EASE_OUT_BACK
#define E_ELAS Easing::EASE_OUT_ELASTIC

namespace {

// ---------------------------------------------------------------- 1-12 idle
const AnimStep sIdleBreathing[] = {
    S(K, 500, 3200, E_SS),
};
const AnimStep sBlinkSingle[] = {
    S(K,  70,   0, E_IN,  .blink = 1.0f),
    S(K, 110,   0, E_OUT),
};
const AnimStep sBlinkDouble[] = {
    S(K,  65,   0, E_IN,  .blink = 1.0f),
    S(K,  85,  40, E_OUT),
    S(K,  65,   0, E_IN,  .blink = 1.0f),
    S(K, 110,   0, E_OUT),
};
const AnimStep sBlinkSlow[] = {
    S(K, 260, 130, E_IO, .blink = 1.0f),
    S(K, 330,   0, E_OUT),
};
const AnimStep sLookLeft[] = {
    S(K, 220, 750, E_OUT, .gazeX = -11.0f),
};
const AnimStep sLookRight[] = {
    S(K, 220, 750, E_OUT, .gazeX = 11.0f),
};
const AnimStep sLookUp[] = {
    S(K, 240, 650, E_OUT, .gazeY = -9.0f, .lLid = -0.06f, .rLid = -0.06f),
};
const AnimStep sLookDown[] = {
    S(K, 240, 650, E_OUT, .gazeY = 9.0f, .lLid = 0.12f, .rLid = 0.12f),
};
const AnimStep sLookAround[] = {
    S(K, 260, 340, E_IO, .gazeX = -10.0f),
    S(K, 340, 340, E_IO, .gazeX = 10.0f),
    S(K, 260, 260, E_IO, .gazeY = -7.0f),
    S(K, 240, 200, E_IO),
};
const AnimStep sCuriousGlance[] = {
    S(Emotion::CURIOUS, 240, 620, E_OUT, .gazeX = 8.0f),
};
const AnimStep sSleepyGlance[] = {
    S(Emotion::SLEEPY, 420, 480, E_IO, .gazeY = 4.0f),
    S(K,               320, 120, E_OUT, .blink = 0.55f),
};
const AnimStep sMicroExpression[] = {
    S(K,  90,  70, E_OUT, .rLid = 0.13f, .rEyeY = 1.5f),
    S(K, 140,   0, E_IO),
};

// --------------------------------------------------------------- 13-20 happy
const AnimStep sHappy[] = {
    S(Emotion::HAPPY, 360, 900, E_OUT),
};
const AnimStep sVeryHappy[] = {
    S(Emotion::HAPPY, 200,   0, E_BACK, .offsetY = -3.0f, .scale = 1.07f),
    S(Emotion::HAPPY, 190, 700, E_IO),
};
const AnimStep sExcited[] = {
    S(Emotion::EXCITED, 190,   0, E_BACK, .scale = 1.08f),
    S(Emotion::EXCITED, 160, 130, E_IO,   .offsetY = -4.0f),
    S(Emotion::EXCITED, 160, 130, E_IO,   .offsetY = 2.0f),
    S(Emotion::EXCITED, 180, 300, E_OUT),
};
const AnimStep sCheerfulBounce[] = {
    S(Emotion::HAPPY, 170,  0, E_OUT, .offsetY = -6.0f),
    S(Emotion::HAPPY, 150,  0, E_IN,  .offsetY = 1.0f),
    S(Emotion::HAPPY, 150,  0, E_OUT, .offsetY = -4.0f),
    S(Emotion::HAPPY, 150,  0, E_IN,  .offsetY = 1.0f),
    S(Emotion::HAPPY, 200, 350, E_OUT),
};
const AnimStep sLaugh[] = {
    S(Emotion::HAPPY, 160,  0, E_OUT, .offsetY = -3.0f, .squint = 0.10f,
                                      .mouthOpen = 7.0f, .mouthShow = 1.0f),
    S(Emotion::HAPPY, 130,  0, E_IO,  .offsetY = 1.0f,  .mouthOpen = 2.0f, .mouthShow = 1.0f),
    S(Emotion::HAPPY, 130,  0, E_IO,  .offsetY = -3.0f, .squint = 0.12f,
                                      .mouthOpen = 7.0f, .mouthShow = 1.0f),
    S(Emotion::HAPPY, 130,  0, E_IO,  .offsetY = 1.0f,  .mouthOpen = 2.0f, .mouthShow = 1.0f),
    S(Emotion::HAPPY, 240, 400, E_OUT),
};
const AnimStep sProud[] = {
    S(Emotion::PROUD, 420, 1200, E_OUT, .offsetY = -2.0f),
};
const AnimStep sAffection[] = {
    S(Emotion::LOVE, 260,   0, E_BACK, .scale = 1.08f),
    S(Emotion::LOVE, 220, 200, E_IO),
    S(Emotion::LOVE, 200, 500, E_IO,   .scale = 1.05f),
};
const AnimStep sHappyBlink[] = {
    S(Emotion::HAPPY, 150,   0, E_IN,  .blink = 1.0f),
    S(Emotion::HAPPY, 200, 320, E_OUT),
};

// ----------------------------------------------------------------- 21-24 sad
const AnimStep sSad[] = {
    S(Emotion::SAD, 520, 1200, E_IO),
};
const AnimStep sDisappointed[] = {
    S(Emotion::SAD, 260,   0, E_OUT, .offsetY = -2.0f),
    S(Emotion::SAD, 440, 900, E_IN,  .gazeY = 6.0f, .offsetY = 4.0f),
};
const AnimStep sSadLookDown[] = {
    S(Emotion::SAD, 460, 1100, E_IN, .gazeY = 9.0f, .offsetY = 3.0f,
                                     .lLid = 0.12f, .rLid = 0.12f),
};
const AnimStep sSadBlink[] = {
    S(Emotion::SAD, 300,  90, E_IN,  .blink = 1.0f),
    S(Emotion::SAD, 390, 200, E_OUT),
};

// ------------------------------------------------------------ 25-27 surprise
// Matches the shape called out in the spec: widen fast, hold, settle back.
const AnimStep sSurprised[] = {
    S(Emotion::SURPRISED, 110, 260, E_BACK, .scale = 1.07f),
    S(Emotion::SURPRISED, 150, 330, E_IO),
};
const AnimStep sShocked[] = {
    S(Emotion::SURPRISED,  90,   0, E_OUT, .offsetY = -4.0f, .scale = 1.14f,
                                           .spacing = 3.0f, .mouthOpen = 5.0f,
                                           .mouthShow = 1.0f),
    S(Emotion::SURPRISED, 130, 400, E_OUT, .scale = 1.05f),
    S(Emotion::SCARED,    220, 320, E_IO),
};
const AnimStep sStartled[] = {
    S(Emotion::SURPRISED,  70,   0, E_OUT, .scale = 1.12f),
    S(Emotion::SURPRISED,  60,   0, E_LIN, .offsetX = -4.0f, .scale = 1.12f),
    S(Emotion::SURPRISED,  60,   0, E_LIN, .offsetX = 4.0f, .scale = 1.12f),
    S(Emotion::SURPRISED, 100, 240, E_OUT),
};

// ------------------------------------------------------------ 28-31 thinking
const AnimStep sThinking[] = {
    S(Emotion::THINKING, 380, 420, E_IO, .gazeX = -9.0f, .gazeY = -7.0f),
    S(Emotion::THINKING, 620, 600, E_IO, .gazeX = -4.0f, .gazeY = -8.0f),
};
const AnimStep sConfused[] = {
    S(Emotion::CONFUSED, 300, 480, E_OUT),
    S(Emotion::CONFUSED, 360, 420, E_IO, .gazeX = 5.0f, .lEyeY = -2.0f, .rEyeY = 2.0f),
};
const AnimStep sCurious[] = {
    S(Emotion::CURIOUS, 300, 700, E_OUT, .gazeX = 7.0f),
};
const AnimStep sFocused[] = {
    S(Emotion::FOCUSED, 360, 1000, E_IO),
};

// ------------------------------------------------------------ 32-38 negative
const AnimStep sAngry[] = {
    S(Emotion::ANGRY, 220,   0, E_OUT, .scale = 1.05f),
    S(Emotion::ANGRY, 170, 900, E_IO),
};
const AnimStep sAnnoyed[] = {
    S(Emotion::ANGRY, 250, 320, E_OUT, .gazeX = 7.0f, .tilt = -3.0f),
    S(Emotion::BORED, 320, 620, E_IO),
};
const AnimStep sScared[] = {
    S(Emotion::SCARED, 140,   0, E_OUT, .scale = 1.08f),
    S(Emotion::SCARED, 110,   0, E_LIN, .offsetX = -3.0f, .scale = 1.08f),
    S(Emotion::SCARED, 110,   0, E_LIN, .offsetX = 3.0f, .scale = 1.08f),
    S(Emotion::SCARED, 190, 600, E_OUT),
};
const AnimStep sEmbarrassed[] = {
    S(Emotion::EMBARRASSED, 420, 1000, E_IO, .gazeX = -7.0f, .gazeY = 5.0f),
};
const AnimStep sShy[] = {
    S(Emotion::SHY, 450, 850, E_IO, .gazeX = -9.0f),
    S(Emotion::SHY, 320, 420, E_IO, .gazeX = -5.0f, .blink = 0.30f),
};
const AnimStep sBored[] = {
    S(Emotion::BORED, 520, 900, E_IO, .gazeX = 8.0f),
    S(Emotion::BORED, 620, 800, E_IO, .gazeX = -8.0f),
};
const AnimStep sTired[] = {
    S(Emotion::TIRED, 600, 950, E_IO),
    S(Emotion::TIRED, 400, 320, E_IN, .blink = 0.70f),
};

// --------------------------------------------------------------- 39-45 sleep
const AnimStep sGettingSleepy[] = {
    S(Emotion::SLEEPY, 700, 600, E_IO),
    S(Emotion::SLEEPY, 520, 420, E_IO, .blink = 0.42f),
};
const AnimStep sYawn[] = {
    S(Emotion::SLEEPY, 300,   0, E_IO,  .scale = 1.05f, .blink = 0.80f,
                                        .mouthOpen = 10.0f, .mouthShow = 1.0f),
    S(Emotion::SLEEPY, 430, 220, E_IO,  .scale = 1.08f, .blink = 1.0f,
                                        .mouthOpen = 16.0f, .mouthShow = 1.0f),
    S(Emotion::SLEEPY, 520, 300, E_OUT, .blink = 0.20f),
};
// ACTIVE -> sleepy -> slow blink -> eyes close -> SLEEP. Never a hard cut.
const AnimStep sSleepTransition[] = {
    S(Emotion::SLEEPY, 620, 300, E_IO),
    S(Emotion::SLEEPY, 420, 160, E_IN,  .blink = 1.0f),
    S(Emotion::SLEEPY, 360, 220, E_OUT, .blink = 0.25f),
    S(Emotion::ASLEEP, 720, 400, E_IO),
};
const AnimStep sSleeping[] = {
    S(Emotion::ASLEEP,  700, 2400, E_IO),
    S(Emotion::ASLEEP,  950, 2000, E_IO, .offsetY = 1.5f),
};
const AnimStep sDeepSleep[] = {
    S(Emotion::ASLEEP, 1300, 3500, E_IO, .offsetY = 3.0f, .scale = 0.96f),
    S(Emotion::ASLEEP, 1700, 3000, E_IO, .offsetY = 4.0f, .scale = 0.95f),
};
const AnimStep sSleepBlink[] = {
    S(Emotion::ASLEEP, 270, 230, E_OUT, .lLid = -0.22f, .rLid = -0.22f),
    S(Emotion::ASLEEP, 320,   0, E_IN),
};
// Eyes open slowly, look around, settle. The runtime turns the panel back on
// before this starts.
const AnimStep sWakeUp[] = {
    S(Emotion::ASLEEP,  150, 120, E_LIN),
    S(Emotion::SLEEPY,  650, 200, E_OUT),
    S(Emotion::NEUTRAL, 460, 160, E_OUT, .scale = 1.03f),
    S(Emotion::NEUTRAL, 300, 240, E_IO,  .gazeX = -8.0f),
    S(Emotion::NEUTRAL, 340, 240, E_IO,  .gazeX = 8.0f),
    S(Emotion::NEUTRAL, 300, 200, E_IO),
};

// --------------------------------------------------------- 46-60 interaction
const AnimStep sPetReaction[] = {
    S(Emotion::HAPPY, 180,   0, E_OUT, .offsetY = -3.0f, .scale = 1.05f, .squint = 0.10f),
    S(Emotion::LOVE,  240, 420, E_IO,  .scale = 1.03f),
    S(Emotion::HAPPY, 260, 300, E_IO),
};
const AnimStep sShakeReaction[] = {
    S(Emotion::SURPRISED,  90,   0, E_OUT, .scale = 1.08f),
    S(Emotion::SURPRISED,  70,   0, E_LIN, .offsetX = -5.0f, .scale = 1.08f),
    S(Emotion::SURPRISED,  70,   0, E_LIN, .offsetX = 5.0f, .scale = 1.08f),
    S(Emotion::SURPRISED,  70,   0, E_LIN, .offsetX = -3.0f, .scale = 1.08f),
    S(Emotion::CONFUSED,  260, 420, E_IO),
};
// Direction comes from the runtime via playMirrored(), so one definition
// covers left/right tilt.
const AnimStep sTiltReaction[] = {
    S(Emotion::CURIOUS, 230, 520, E_OUT, .gazeX = 6.0f, .lEyeY = -3.0f, .rEyeY = 3.0f),
};
const AnimStep sFallReaction[] = {
    S(Emotion::SCARED,  80,   0, E_OUT, .offsetY = -5.0f, .scale = 1.16f),
    S(Emotion::SCARED,  60,   0, E_LIN, .offsetX = -6.0f, .scale = 1.16f),
    S(Emotion::SCARED,  60,   0, E_LIN, .offsetX = 6.0f, .scale = 1.16f),
    S(Emotion::SCARED,  60,   0, E_LIN, .offsetX = -4.0f, .scale = 1.16f),
    S(Emotion::SCARED, 110, 520, E_OUT, .scale = 1.05f),
    S(Emotion::SAD,    420, 620, E_IO),
};
const AnimStep sNotification[] = {
    S(Emotion::SURPRISED, 120, 160, E_BACK, .scale = 1.08f),
    S(Emotion::EXCITED,   200,   0, E_OUT,  .offsetY = -5.0f),
    S(Emotion::EXCITED,   180,   0, E_IO,   .offsetY = 1.0f),
    S(Emotion::EXCITED,   190, 620, E_OUT,  .offsetY = -2.0f),
};
const AnimStep sTaskReaction[] = {
    S(Emotion::FOCUSED, 200, 400, E_OUT, .scale = 1.03f),
    S(Emotion::FOCUSED, 230, 320, E_IO),
};
const AnimStep sTaskSuccess[] = {
    S(Emotion::HAPPY, 180,   0, E_BACK, .offsetY = -5.0f, .scale = 1.08f),
    S(Emotion::HAPPY, 200,   0, E_IO,   .offsetY = 1.0f),
    S(Emotion::HAPPY, 200, 520, E_OUT,  .offsetY = -2.0f),
};
const AnimStep sTaskError[] = {
    S(Emotion::ANGRY, 130,   0, E_OUT),
    S(Emotion::ANGRY,  70,   0, E_LIN, .offsetX = -5.0f),
    S(Emotion::ANGRY,  70,   0, E_LIN, .offsetX = 5.0f),
    S(Emotion::ANGRY,  70,   0, E_LIN, .offsetX = -3.0f),
    S(Emotion::SAD,   280, 420, E_IO),
};
const AnimStep sConnEstablished[] = {
    S(Emotion::HAPPY, 220,   0, E_OUT, .scale = 1.04f),
    S(Emotion::HAPPY, 170,   0, E_IN,  .blink = 1.0f),
    S(Emotion::HAPPY, 230, 420, E_OUT),
};
const AnimStep sConnLost[] = {
    S(Emotion::CONFUSED, 300, 400, E_IO),
    S(Emotion::SAD,      420, 620, E_IO, .offsetY = 3.0f),
};
const AnimStep sStartup[] = {
    S(Emotion::ASLEEP,   10, 160, E_LIN, .scale = 0.60f, .blink = 1.0f),
    S(Emotion::NEUTRAL, 430, 140, E_BACK),
    S(Emotion::NEUTRAL, 260, 150, E_IO, .gazeX = -9.0f),
    S(Emotion::NEUTRAL, 330, 150, E_IO, .gazeX = 9.0f),
    S(Emotion::NEUTRAL, 260, 120, E_IO),
    S(Emotion::HAPPY,   360, 520, E_OUT),
};
const AnimStep sError[] = {
    S(Emotion::ANGRY,  90, 180, E_LIN, .scale = 1.05f),
    S(Emotion::ANGRY,  90, 180, E_LIN, .scale = 1.05f, .blink = 1.0f),
    S(Emotion::ANGRY,  90, 180, E_LIN, .scale = 1.05f),
    S(Emotion::ANGRY,  90, 380, E_LIN, .scale = 1.05f, .blink = 1.0f),
    S(Emotion::ANGRY, 220, 320, E_OUT),
};
const AnimStep sRecovery[] = {
    S(Emotion::CONFUSED, 320, 300, E_IO),
    S(Emotion::SLEEPY,   360, 220, E_IO,  .blink = 0.80f),
    S(Emotion::NEUTRAL,  520, 420, E_OUT),
};
const AnimStep sCelebration[] = {
    S(Emotion::EXCITED, 160,  0, E_BACK, .offsetY = -6.0f, .scale = 1.12f),
    S(Emotion::EXCITED, 150,  0, E_IO,   .offsetY = 2.0f, .scale = 1.04f),
    S(Emotion::EXCITED, 150,  0, E_OUT,  .offsetY = -6.0f, .scale = 1.12f,
                                         .mouthOpen = 6.0f, .mouthShow = 1.0f),
    S(Emotion::EXCITED, 150,  0, E_IO,   .offsetY = 2.0f, .scale = 1.04f),
    S(Emotion::HAPPY,   200,  0, E_OUT,  .offsetY = -4.0f, .scale = 1.10f),
    S(Emotion::HAPPY,   260, 500, E_IO),
};
const AnimStep sReturnToIdle[] = {
    S(Emotion::NEUTRAL, 460, 220, E_IO),
};

#define A(steps) steps, (uint8_t)(sizeof(steps) / sizeof(AnimStep))

// Order MUST match the AnimId enum.
const Animation kAnims[] = {
    // name                    steps                 priority                     result                returnMs sound                    supprBlink loop
    { "idle_breathing",        A(sIdleBreathing),    AnimPriority::PRIO_IDLE,     EMOTION_KEEP,          400, SoundId::NONE,          false, true  },
    { "blink_single",          A(sBlinkSingle),      AnimPriority::PRIO_IDLE,     EMOTION_KEEP,          120, SoundId::NONE,          true,  false },
    { "blink_double",          A(sBlinkDouble),      AnimPriority::PRIO_IDLE,     EMOTION_KEEP,          120, SoundId::NONE,          true,  false },
    { "blink_slow",            A(sBlinkSlow),        AnimPriority::PRIO_IDLE,     EMOTION_KEEP,          200, SoundId::NONE,          true,  false },
    { "look_left",             A(sLookLeft),         AnimPriority::PRIO_IDLE,     EMOTION_KEEP,          280, SoundId::NONE,          false, false },
    { "look_right",            A(sLookRight),        AnimPriority::PRIO_IDLE,     EMOTION_KEEP,          280, SoundId::NONE,          false, false },
    { "look_up",               A(sLookUp),           AnimPriority::PRIO_IDLE,     EMOTION_KEEP,          280, SoundId::NONE,          false, false },
    { "look_down",             A(sLookDown),         AnimPriority::PRIO_IDLE,     EMOTION_KEEP,          280, SoundId::NONE,          false, false },
    { "look_around",           A(sLookAround),       AnimPriority::PRIO_IDLE,     EMOTION_KEEP,          300, SoundId::NONE,          false, false },
    { "curious_glance",        A(sCuriousGlance),    AnimPriority::PRIO_IDLE,     EMOTION_KEEP,          320, SoundId::NONE,          false, false },
    { "sleepy_glance",         A(sSleepyGlance),     AnimPriority::PRIO_IDLE,     EMOTION_KEEP,          360, SoundId::NONE,          false, false },
    { "micro_expression",      A(sMicroExpression),  AnimPriority::PRIO_IDLE,     EMOTION_KEEP,          200, SoundId::NONE,          false, false },

    { "happy",                 A(sHappy),            AnimPriority::PRIO_MEDIUM,   Emotion::HAPPY,        350, SoundId::NONE,          false, false },
    { "very_happy",            A(sVeryHappy),        AnimPriority::PRIO_MEDIUM,   Emotion::HAPPY,        350, SoundId::SUCCESS,       false, false },
    { "excited",               A(sExcited),          AnimPriority::PRIO_MEDIUM,   Emotion::EXCITED,      350, SoundId::SUCCESS,       false, false },
    { "cheerful_bounce",       A(sCheerfulBounce),   AnimPriority::PRIO_MEDIUM,   Emotion::HAPPY,        320, SoundId::LAUGH,         false, false },
    { "laugh",                 A(sLaugh),            AnimPriority::PRIO_MEDIUM,   Emotion::HAPPY,        320, SoundId::LAUGH,         true,  false },
    { "proud",                 A(sProud),            AnimPriority::PRIO_MEDIUM,   Emotion::PROUD,        400, SoundId::SUCCESS,       false, false },
    { "affection",             A(sAffection),        AnimPriority::PRIO_MEDIUM,   Emotion::LOVE,         400, SoundId::PET,           false, false },
    { "happy_blink",           A(sHappyBlink),       AnimPriority::PRIO_LOW,      Emotion::HAPPY,        250, SoundId::NONE,          true,  false },

    { "sad",                   A(sSad),              AnimPriority::PRIO_MEDIUM,   Emotion::SAD,          450, SoundId::SAD,           false, false },
    { "disappointed",          A(sDisappointed),     AnimPriority::PRIO_MEDIUM,   Emotion::SAD,          450, SoundId::SAD,           false, false },
    { "sad_look_down",         A(sSadLookDown),      AnimPriority::PRIO_MEDIUM,   Emotion::SAD,          450, SoundId::NONE,          false, false },
    { "sad_blink",             A(sSadBlink),         AnimPriority::PRIO_LOW,      Emotion::SAD,          300, SoundId::NONE,          true,  false },

    { "surprised",             A(sSurprised),        AnimPriority::PRIO_MEDIUM,   EMOTION_KEEP,          280, SoundId::BLIP,          false, false },
    { "shocked",               A(sShocked),          AnimPriority::PRIO_MEDIUM,   EMOTION_KEEP,          360, SoundId::SHAKE,         false, false },
    { "startled",              A(sStartled),         AnimPriority::PRIO_MEDIUM,   EMOTION_KEEP,          300, SoundId::BLIP,          true,  false },

    { "thinking",              A(sThinking),         AnimPriority::PRIO_MEDIUM,   Emotion::THINKING,     400, SoundId::NONE,          false, false },
    { "confused",              A(sConfused),         AnimPriority::PRIO_MEDIUM,   Emotion::CONFUSED,     400, SoundId::CURIOUS,       false, false },
    { "curious",               A(sCurious),          AnimPriority::PRIO_MEDIUM,   Emotion::CURIOUS,      380, SoundId::CURIOUS,       false, false },
    { "focused",               A(sFocused),          AnimPriority::PRIO_MEDIUM,   Emotion::FOCUSED,      400, SoundId::NONE,          false, false },

    { "angry",                 A(sAngry),            AnimPriority::PRIO_MEDIUM,   Emotion::ANGRY,        380, SoundId::ERROR,         false, false },
    { "annoyed",               A(sAnnoyed),          AnimPriority::PRIO_MEDIUM,   Emotion::BORED,        380, SoundId::NONE,          false, false },
    { "scared",                A(sScared),           AnimPriority::PRIO_MEDIUM,   Emotion::SCARED,       380, SoundId::SHAKE,         true,  false },
    { "embarrassed",           A(sEmbarrassed),      AnimPriority::PRIO_MEDIUM,   Emotion::EMBARRASSED,  400, SoundId::NONE,          false, false },
    { "shy",                   A(sShy),              AnimPriority::PRIO_MEDIUM,   Emotion::SHY,          400, SoundId::NONE,          false, false },
    { "bored",                 A(sBored),            AnimPriority::PRIO_LOW,      Emotion::BORED,        420, SoundId::NONE,          false, false },
    { "tired",                 A(sTired),            AnimPriority::PRIO_LOW,      Emotion::TIRED,        420, SoundId::NONE,          false, false },

    { "getting_sleepy",        A(sGettingSleepy),    AnimPriority::PRIO_MEDIUM,   Emotion::SLEEPY,       500, SoundId::NONE,          false, false },
    { "yawn",                  A(sYawn),             AnimPriority::PRIO_MEDIUM,   Emotion::SLEEPY,       500, SoundId::SLEEP,         true,  false },
    { "sleep_transition",      A(sSleepTransition),  AnimPriority::PRIO_HIGH,     Emotion::ASLEEP,       400, SoundId::SLEEP,         true,  false },
    { "sleeping",              A(sSleeping),         AnimPriority::PRIO_IDLE,     Emotion::ASLEEP,       400, SoundId::NONE,          true,  true  },
    { "deep_sleep",            A(sDeepSleep),        AnimPriority::PRIO_IDLE,     Emotion::ASLEEP,       600, SoundId::NONE,          true,  true  },
    { "sleep_blink",           A(sSleepBlink),       AnimPriority::PRIO_IDLE,     Emotion::ASLEEP,       300, SoundId::NONE,          true,  false },
    { "wake_up",               A(sWakeUp),           AnimPriority::PRIO_HIGH,     Emotion::NEUTRAL,      350, SoundId::WAKE,          true,  false },

    { "pet_reaction",          A(sPetReaction),      AnimPriority::PRIO_MEDIUM,   EMOTION_KEEP,          360, SoundId::PET,           false, false },
    { "shake_reaction",        A(sShakeReaction),    AnimPriority::PRIO_MEDIUM,   EMOTION_KEEP,          380, SoundId::SHAKE,         true,  false },
    { "tilt_reaction",         A(sTiltReaction),     AnimPriority::PRIO_LOW,      EMOTION_KEEP,          320, SoundId::NONE,          false, false },
    { "fall_reaction",         A(sFallReaction),     AnimPriority::PRIO_CRITICAL, EMOTION_KEEP,          450, SoundId::FALL,          true,  false },
    { "notification",          A(sNotification),     AnimPriority::PRIO_HIGH,     EMOTION_KEEP,          360, SoundId::NOTIFICATION,  false, false },
    { "task_reaction",         A(sTaskReaction),     AnimPriority::PRIO_MEDIUM,   EMOTION_KEEP,          320, SoundId::TASK,          false, false },
    { "task_success",          A(sTaskSuccess),      AnimPriority::PRIO_MEDIUM,   EMOTION_KEEP,          340, SoundId::SUCCESS,       false, false },
    { "task_error",            A(sTaskError),        AnimPriority::PRIO_MEDIUM,   EMOTION_KEEP,          360, SoundId::ERROR,         true,  false },
    { "connection_established",A(sConnEstablished),  AnimPriority::PRIO_MEDIUM,   EMOTION_KEEP,          340, SoundId::SUCCESS,       false, false },
    { "connection_lost",       A(sConnLost),         AnimPriority::PRIO_MEDIUM,   EMOTION_KEEP,          400, SoundId::SAD,           false, false },
    { "startup",               A(sStartup),          AnimPriority::PRIO_HIGH,     Emotion::NEUTRAL,      350, SoundId::STARTUP,       true,  false },
    { "error",                 A(sError),            AnimPriority::PRIO_CRITICAL, EMOTION_KEEP,          400, SoundId::ERROR,         true,  false },
    { "recovery",              A(sRecovery),         AnimPriority::PRIO_HIGH,     Emotion::NEUTRAL,      400, SoundId::SUCCESS,       true,  false },
    { "celebration",           A(sCelebration),      AnimPriority::PRIO_MEDIUM,   Emotion::HAPPY,        400, SoundId::SUCCESS,       false, false },
    { "return_to_idle",        A(sReturnToIdle),     AnimPriority::PRIO_LOW,      Emotion::NEUTRAL,      300, SoundId::NONE,          false, false },
};

static_assert(sizeof(kAnims) / sizeof(kAnims[0]) == (size_t)AnimId::_COUNT,
              "Animation table is out of sync with the AnimId enum");

// What the idle scheduler may spontaneously do. Deliberately excludes anything
// that would change the robot's mood on its own, and excludes the single/slow
// blinks -- ordinary blinking is a continuous overlay in the engine, not a
// scheduled animation, so listing them here would double up.
const AnimId kIdlePool[] = {
    AnimId::LOOK_LEFT,      AnimId::LOOK_RIGHT,       AnimId::LOOK_UP,
    AnimId::LOOK_DOWN,      AnimId::LOOK_AROUND,      AnimId::CURIOUS_GLANCE,
    AnimId::MICRO_EXPRESSION, AnimId::BLINK_DOUBLE,
};

} // namespace

const Animation& AnimLib::get(AnimId id) {
    uint8_t i = (uint8_t)id;
    if (i >= (uint8_t)AnimId::_COUNT) i = (uint8_t)AnimId::IDLE_BREATHING;
    return kAnims[i];
}

const char* AnimLib::name(AnimId id) {
    return get(id).name;
}

bool AnimLib::fromName(const char* n, AnimId& out) {
    if (!n || !*n) return false;
    for (uint8_t i = 0; i < (uint8_t)AnimId::_COUNT; i++) {
        if (strcasecmp(n, kAnims[i].name) == 0) {
            out = (AnimId)i;
            return true;
        }
    }
    return false;
}

uint32_t AnimLib::totalDurationMs(AnimId id) {
    const Animation& a = get(id);
    if (a.loop) return 0;
    uint32_t total = a.returnMs;
    for (uint8_t i = 0; i < a.stepCount; i++) {
        total += a.steps[i].durationMs + a.steps[i].holdMs;
    }
    return total;
}

const AnimId* AnimLib::idlePool(uint8_t& outCount) {
    outCount = (uint8_t)(sizeof(kIdlePool) / sizeof(kIdlePool[0]));
    return kIdlePool;
}
