# Animation Library

All 60 animations are real keyframe sequences, not identifiers. Each is a list of
steps that ease from wherever the face currently is to a target, hold, then flow
into the next; when the sequence ends the engine blends back to the resting
expression over `returnMs`.

Generated from [`src/animation/AnimationLibrary.cpp`](../src/animation/AnimationLibrary.cpp).

**Result** is the emotion the robot is left in. `KEEP` means it restores whatever
it was feeling before — that is how a reaction returns you to your previous
mood instead of dumping you in neutral.

**Priority** gates interruption: a running animation can only be replaced by one
of equal or higher priority.

Play any of them by name:

```json
{"type":"command","command":"animation","value":"pet_reaction"}
```

## Idle (1–12)

| # | Name | Steps | Duration | Priority | Result | Sound |
|---|------|-------|----------|----------|--------|-------|
| 1 | `idle_breathing` | 1 | loops | IDLE | KEEP | — |
| 2 | `blink_single` | 2 | 0.3s | IDLE | KEEP | — |
| 3 | `blink_double` | 4 | 0.5s | IDLE | KEEP | — |
| 4 | `blink_slow` | 2 | 0.9s | IDLE | KEEP | — |
| 5 | `look_left` | 1 | 1.2s | IDLE | KEEP | — |
| 6 | `look_right` | 1 | 1.2s | IDLE | KEEP | — |
| 7 | `look_up` | 1 | 1.2s | IDLE | KEEP | — |
| 8 | `look_down` | 1 | 1.2s | IDLE | KEEP | — |
| 9 | `look_around` | 4 | 2.5s | IDLE | KEEP | — |
| 10 | `curious_glance` | 1 | 1.2s | IDLE | KEEP | — |
| 11 | `sleepy_glance` | 2 | 1.7s | IDLE | KEEP | — |
| 12 | `micro_expression` | 2 | 0.5s | IDLE | KEEP | — |

## Happy (13–20)

| # | Name | Steps | Duration | Priority | Result | Sound |
|---|------|-------|----------|----------|--------|-------|
| 13 | `happy` | 1 | 1.6s | MEDIUM | happy | — |
| 14 | `very_happy` | 2 | 1.4s | MEDIUM | happy | success |
| 15 | `excited` | 4 | 1.6s | MEDIUM | excited | success |
| 16 | `cheerful_bounce` | 5 | 1.5s | MEDIUM | happy | laugh |
| 17 | `laugh` | 5 | 1.5s | MEDIUM | happy | laugh |
| 18 | `proud` | 1 | 2.0s | MEDIUM | proud | success |
| 19 | `affection` | 3 | 1.8s | MEDIUM | love | pet |
| 20 | `happy_blink` | 2 | 0.9s | LOW | happy | — |

## Sad (21–24)

| # | Name | Steps | Duration | Priority | Result | Sound |
|---|------|-------|----------|----------|--------|-------|
| 21 | `sad` | 1 | 2.2s | MEDIUM | sad | sad |
| 22 | `disappointed` | 2 | 2.0s | MEDIUM | sad | sad |
| 23 | `sad_look_down` | 1 | 2.0s | MEDIUM | sad | — |
| 24 | `sad_blink` | 2 | 1.3s | LOW | sad | — |

## Surprise (25–27)

| # | Name | Steps | Duration | Priority | Result | Sound |
|---|------|-------|----------|----------|--------|-------|
| 25 | `surprised` | 2 | 1.1s | MEDIUM | KEEP | blip |
| 26 | `shocked` | 3 | 1.5s | MEDIUM | KEEP | shake |
| 27 | `startled` | 4 | 0.8s | MEDIUM | KEEP | blip |

## Thinking (28–31)

| # | Name | Steps | Duration | Priority | Result | Sound |
|---|------|-------|----------|----------|--------|-------|
| 28 | `thinking` | 2 | 2.4s | MEDIUM | thinking | — |
| 29 | `confused` | 2 | 2.0s | MEDIUM | confused | curious |
| 30 | `curious` | 1 | 1.4s | MEDIUM | curious | curious |
| 31 | `focused` | 1 | 1.8s | MEDIUM | focused | — |

## Negative (32–38)

| # | Name | Steps | Duration | Priority | Result | Sound |
|---|------|-------|----------|----------|--------|-------|
| 32 | `angry` | 2 | 1.7s | MEDIUM | angry | error |
| 33 | `annoyed` | 2 | 1.9s | MEDIUM | bored | — |
| 34 | `scared` | 4 | 1.5s | MEDIUM | scared | shake |
| 35 | `embarrassed` | 1 | 1.8s | MEDIUM | embarrassed | — |
| 36 | `shy` | 2 | 2.4s | MEDIUM | shy | — |
| 37 | `bored` | 2 | 3.3s | LOW | bored | — |
| 38 | `tired` | 2 | 2.7s | LOW | tired | — |

## Sleep (39–45)

| # | Name | Steps | Duration | Priority | Result | Sound |
|---|------|-------|----------|----------|--------|-------|
| 39 | `getting_sleepy` | 2 | 2.7s | MEDIUM | sleepy | — |
| 40 | `yawn` | 3 | 2.3s | MEDIUM | sleepy | sleep |
| 41 | `sleep_transition` | 4 | 3.6s | HIGH | asleep | sleep |
| 42 | `sleeping` | 2 | loops | IDLE | asleep | — |
| 43 | `deep_sleep` | 2 | loops | IDLE | asleep | — |
| 44 | `sleep_blink` | 2 | 1.1s | IDLE | asleep | — |
| 45 | `wake_up` | 6 | 3.7s | HIGH | neutral | wake |

## Interaction (46–60)

| # | Name | Steps | Duration | Priority | Result | Sound |
|---|------|-------|----------|----------|--------|-------|
| 46 | `pet_reaction` | 3 | 1.8s | MEDIUM | KEEP | pet |
| 47 | `shake_reaction` | 5 | 1.4s | MEDIUM | KEEP | shake |
| 48 | `tilt_reaction` | 1 | 1.1s | LOW | KEEP | — |
| 49 | `fall_reaction` | 6 | 2.4s | CRITICAL | KEEP | fall |
| 50 | `notification` | 4 | 1.8s | HIGH | KEEP | notification |
| 51 | `task_reaction` | 2 | 1.5s | MEDIUM | KEEP | task |
| 52 | `task_success` | 3 | 1.4s | MEDIUM | KEEP | success |
| 53 | `task_error` | 5 | 1.4s | MEDIUM | KEEP | error |
| 54 | `connection_established` | 3 | 1.4s | MEDIUM | KEEP | success |
| 55 | `connection_lost` | 2 | 2.1s | MEDIUM | KEEP | sad |
| 56 | `startup` | 6 | 3.2s | HIGH | neutral | startup |
| 57 | `error` | 5 | 2.2s | CRITICAL | KEEP | error |
| 58 | `recovery` | 3 | 2.5s | HIGH | neutral | success |
| 59 | `celebration` | 6 | 2.0s | MEDIUM | happy | success |
| 60 | `return_to_idle` | 1 | 1.0s | LOW | neutral | — |

## Idle pool

The idle scheduler may spontaneously play only these, at randomised intervals
scaled by the current emotion's `EmotionDynamics`:

`look_left` `look_right` `look_up` `look_down` `look_around` `curious_glance`
`micro_expression` `blink_double`

Ordinary blinking is **not** in this pool — it is a continuous overlay in
the animation engine, so listing it here would double up.

## Mirroring

`play(id, mirrored)` negates horizontal terms *and swaps the per-eye asymmetries*,
so `tilt_reaction` leans correctly in either direction from a single definition.
