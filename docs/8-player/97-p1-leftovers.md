# 97. P1's two leftovers: condition-register fields and the lock hooks

Part of the [8-player research notes](README.md). Measured Dec 13, 2026 on branch `w/perf-p1b` (main `2e6e564`,
with the retrained profile `a4d429b`). Measurement only: no code change came out of it.

**Result: neither pays.** Both were on doc 40's P1 row as shares from the sampler (4% and about 6%). Timed
directly, the most either could give is at or under the 0.05 ms bar, before any real implementation.

| Item | Sampler share (docs 50, 60) | Most it could give, timed | Verdict |
|---|---|---|---|
| Lock hooks (`OSLockMutex` / `OSUnlockMutex`) | about 6% | 0.03 ms a frame at 8 screens, 0.05 ms at 12, for **all** the time inside both hooks | closed |
| Condition-register fields written for a function's return | 4% | 0.03 ms at 8 screens, 0.05 ms at 12, with an **inexact** shortcut an exact version cannot beat | closed |
| Whole sound path (extra; doc 62's unrun measurement) | 0.5 to 1.6 ms | 0.6 ms median, 0.8 ms mean, at 8 and at 12 screens | under doc 62's 1 ms line |

## Method

All timing on Mark, alone: headless boot races at native 60 (`Bench-Race.ps1`), 80 s runs, 3 runs per build per
screen count, builds alternating inside one job, a second copy of the base build in every job for the noise,
every executable identified by its SHA1. No run was disturbed. "Median" is the median frame of each 4 s window,
averaged over the run; three runs are listed in order. Base build: release, `2e6e564`, executable `86BA7747BF8D`.

The two base copies differed by 0.01 ms on average at both screen counts, and single runs of one build by up
to 0.12 ms.

## Lock hooks

A probe build read the processor's time stamp on entry to and exit from both hooks and logged the sum every
262,144 calls.

| | 8 screens | 12 screens |
|---|---|---|
| Lock + unlock calls a second | about 100,000 | about 145,000 |
| Time inside the hooks, per call (includes most of the probe's own cost) | 18.5 to 19.0 ns | 18.4 to 19.3 ns |
| Share of wall time | 0.18 to 0.19% | 0.26 to 0.29% |
| Per 16.7 ms frame | **0.03 ms** | **0.05 ms** |

That is everything the hooks do, so a hook that cost nothing would save that much. Doc 61's fast path for 59%
of the calls measured 0.03 ms on Dec 8, which fits. The sampler's 6% was the overstatement doc 61 describes
for very short, very frequent functions.

## Condition-register fields

What is already done (`CxxLinearCodeGenerator.FlagElision.cs`): a compare whose only reader is the branch
after it is turned into a plain C++ comparison, and a field nobody reads before the next write is not written.
What is left is mostly one case: **the field is still set when the function returns.** A return publishes
`ctx->cr`, and the translator assumes the caller may read every field, so the last compare on every path to a
return is packed into the register. In the generated code 75,154 `SetCRResident` calls remain.

**Upper-bound experiment** (not merged, not exact): treat cr0, cr1, cr5, cr6 and cr7 as dead at every return,
which is what the PowerPC calling convention says but not what the translator may assume. That removes 23,605
of the 75,154 writes (31%) and lets more compare-and-branch pairs fuse. An exact version would have to prove
the same thing caller by caller across the whole program (direct callers, every indirect call site, the
runtime's own calls into the game, mods), and can only remove fewer.

Median game busy, ms:

| Build | 8 screens | 12 screens |
|---|---|---|
| base | 6.53 / 6.53 / 6.51 | 9.78 / 9.76 / 9.75 |
| base, second copy | 6.57 / 6.51 / 6.52 | 9.72 / 9.84 / 9.75 |
| experiment, profile retrained on it | 6.49 / 6.50 / 6.50 | 9.75 / 9.77 / 9.63 |
| **difference** | **-0.03** | **-0.05** (two runs level, one 0.13 lower) |

So the ceiling is at the bar, and the real, exact change would sit under it.

**A trap worth knowing:** the same experiment built with the shipped profile was about 0.15 ms *slower* at 8 screens
and 0.19 ms slower at 12 (at 8 screens 6.73 / 6.75 / 6.72 mean busy against 6.59 / 6.62 / 6.71 and 6.50 / 6.55 / 6.51 for
the two base copies). Changing what the
translator emits changes the functions' shapes, the profile no longer matches them, and they lose their
profile-guided layout. **Any translator change has to be timed with a profile trained on it** (`Train-Pgo.ps1`,
about 20 minutes), and merged together with that profile.

## What the profile shows instead

One sampler run each at 8 and 12 screens on the base build (`MKW_PERF_SAMPLE=1`, 30 s window). The largest own-time
entries, as shares of wall time (shares, not times: doc 61):

| Entry | 8 screens | 12 screens |
|---|---|---|
| `DrawResMdlDirectly` hook (model drawing, with the runtime code under it) | 3.5% | 6.7% |
| `VoiceManager::NotifyVoiceUpdate` (with the native voice update under it) | 3.4% | 2.2% |
| `SeqTrack::UpdateChannelParam` | 1.9% | 1.2% |
| `ScnRoot::CalcView` hook | 0.8% | 2.3% |
| `OSLockMutex` + `OSUnlockMutex` hooks | 1.2% | under 0.7% each |

Nothing new stands out: model drawing is docs 32, 33, 59 and 70; the rest of the top is sound.

### Sound on against off (doc 62's measurement, now run)

Doc 62 left one cheap measurement unrun: never start the audio block clock, and see how much game busy time
drops. A probe build read a test-only switch in `AIStartDMA` and left `g_ai.enabled` false. Same executable
(`870C3089666E`) with the switch off and on. With the clock stopped the AX callback and the sound thread never
run; the game's own sound calls still do.

| | 8 screens, median | 8 screens, mean | 12 screens, median | 12 screens, mean |
|---|---|---|---|---|
| sound on | 6.65 / 6.51 / 6.47 | 6.97 / 6.76 / 6.72 | 9.78 / 9.75 / 9.78 | 10.02 / 10.02 / 10.01 |
| sound on, second copy | 6.47 / 6.50 / 6.50 | 6.72 / 6.73 / 6.74 | 9.81 / 9.77 / 9.79 | 10.06 / 10.04 / 10.05 |
| clock never started | 5.95 / 5.90 / 5.92 | 6.01 / 5.94 / 5.97 | 9.16 / 9.24 / 9.17 | 9.22 / 9.32 / 9.25 |
| **difference** | **-0.59** | **-0.80** | **-0.59** | **-0.77** |

The AX callback plus the sound thread cost **0.6 ms on a typical frame and 0.8 ms on average**, the same at 8
and 12 screens. The mean is higher than the median because sound work lands in some frames more than others.
This is under the 1 ms that doc 62 set for reopening "sound on its own thread", so by that doc's own rule the
idea stays closed. It is still the largest single block on the game thread that is not drawing, and the number
is now a measured one.

## Not done

- The exact, whole-program version of the condition-register change (not worth building for under 0.05 ms).
- A lock fast path for the remaining calls (the whole hook is worth 0.03 to 0.05 ms).
- 30 fps and interlaced modes; only native 60 was timed.
- Q5 (named addresses) was not touched in this round.
