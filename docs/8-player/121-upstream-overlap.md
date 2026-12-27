# 121. Where we and upstream solve the same problem

Written Dec 25-26, 2026, on `w/upstream-overlap` (aurora branch of the same name), cut from U6 (doc
[120](120-upstream-dec22.md)). Compared: upstream Wiicompiled `d65246d6` and aurora `7bb50c16` against ours. Not
covered: menus, scoring, split-screen layout, the two-TV features and #459 (ours stays).

The rule: theirs only where it is as good or better in timing, the picture is identical, and nothing for 5-12 players or
two TVs is lost.

**Result:** one part switched to theirs here, uniform blocks no longer zeroed (aurora, one commit; `AURORA_UNIFORM_NOCLEAR=0`
goes back). Everything else measured stays ours. Five parts had already become theirs in U6. Two switches stay in, off, for
measuring again: `AURORA_FIFO_BATCH=1` and `MKW_GX_FIFO_RING=1`.

## The list

"Ours" and "theirs" name the file and function on each side. Times are per frame.

### GX worker, FIFO and display lists

| Problem | Ours | Theirs | What ours does that theirs doesn't | Last measured | Verdict |
|---|---|---|---|---|---|
| Collecting gather-pipe bytes | `gx_worker.h` `FifoAppend` into a buffer, `FlushFifo` copies it to the ring | `gx_worker.cpp` `BeginFifo` / `FifoWrite`, straight into the ring | The write is inline; draw replay tapes can hook it | No difference (below) | keep ours (`MKW_GX_FIFO_RING=1` tries theirs) |
| A list call written as one command | `gx_stubs.cpp` `GX_HLE_FIFO_WriteCommand`, three writes | `gx_fifo.cpp`, one fused write that skips the parser states | Goes through our tapes and vertex copy | Never | keep ours: tied to the vertex copy below |
| Game-thread copy of the vertex state | `gx_vtx_shadow.cpp`, `gx_dl.cpp` `FollowDisplayListInVtxShadow` | `gx_vtx_shadow.h` `Tracker` | Check mode, a cache of each list's effect | Ours: 1M queries, 0 wrong ([98](98-upstream-dec13.md)) | keep ours: this is the #459 design |
| Hash of the vertex layout | `gx_dl.cpp` `ScanLayoutHashParts` | `gx_dl_cache.h` `HashVtxLayout` | Check mode | Theirs 0.05-0.13 ms faster ([120](120-upstream-dec22.md)) | **theirs, taken in U6** |
| Trusting an unchanged list without hashing | `gx_dl_cache.h` `Probe` with `MKW_GX_DL_DIGEST` | `Probe`, always | Check mode, a way back | Ours 0.20 ms ([33](33-draw-replay.md)); the same thing now | keep ours: same behaviour |
| Drawing while the worker finishes the frame | `vi.cpp`, `MKW_GX_OVERLAP` | the same code | The switch | 0.2-0.3 ms ([120](120-upstream-dec22.md)) | **theirs, taken in U6** |
| Handing draws to aurora's FIFO thread | `fifo.cpp`: every draw and list at once | ded04df + 5833d38: batches of 8 draws or 8 KiB, wakes only a waiting thread | Nothing | Theirs costs the worker 0.21 ms at 12 (below) | keep ours (`AURORA_FIFO_BATCH=1` tries theirs) |

### aurora: vertex data, pipelines, uniforms, textures

| Problem | Ours | Theirs | What ours does that theirs doesn't | Last measured | Verdict |
|---|---|---|---|---|---|
| Not staging the same geometry twice | `command_processor.cpp` geometry cache (`AURORA_GEOMETRY_REUSE`): skips decode, vertex copy and index build | `stage_array`: reuses an array's staged copy, across frames | Whole draws, on every screen | On top of ours, theirs costs 0.20-0.37 ms ([120](120-upstream-dec22.md)); one against the other, ours saves the worker 1.7-2.5 ms (below) | keep ours |
| Index patterns | `AURORA_STATIC_INDICES` | the same code | The switch | No difference ([120](120-upstream-dec22.md)) | **theirs, taken in U6** |
| Clearing uniform memory | `recording.cpp` `map`: zeroes each block, then writes it | ded04df `map_uninitialized`: writes it, clears the tail | Room checks for 12 screens (kept either way) | Theirs saves the worker 0.08 ms at 12, level at 8 (below) | **theirs, switched here** (`AURORA_UNIFORM_NOCLEAR=0`: ours) |
| Building the pipeline key | `AURORA_PIPE_INCREMENTAL`, `AURORA_PIPE_FRONT`: only what changed | `populate_pipeline_config`, all of it | The reuse; check modes | [33](33-draw-replay.md) | keep ours: theirs is the plain path ours skips |
| Hashing long keys | `hash.hpp`: the secret is kept per seed | rebuilt on each call | The reuse, same hashes | Within noise ([36](36-performance-attempts.md)) | keep ours: same result, less work |
| Plain I8 textures | `texture_convert.cpp`, then a copy | ded04df: straight into upload staging | Nothing | No gain in loading, render worker 0.56 ms slower at 12 ([123](123-upstream-dec26.md)) | keep ours (`AURORA_I8_DIRECT=1` tries theirs) |
| Which uploads an op copies | `recording.cpp`: each op lists the whole frame's | ded04df: only the new ones | Nothing | A tie, races and loading ([123](123-upstream-dec26.md)) | **theirs, taken in U7** (`AURORA_UPLOAD_DELTAS=0`: ours) |
| Draw constants per draw | `pipeline.cpp` `render`: all of them on a change | ded04df: only the word that moved | Nothing | A tie at 12 ([123](123-upstream-dec26.md)) | **theirs, taken in U7** (`AURORA_SHORT_IMMEDIATES=0`: ours) |
| Staging sizes | `resources.hpp`, `frame.cpp` `grow_uniform_buffers` | fixed 24/5/2/8 MiB | 12 screens don't fit in theirs | An overrun at 8 screens ([06](06-eight-view-mode.md)) | keep ours: needed |

### Render worker, interpolation, presenting

| Problem | Ours | Theirs | What ours does that theirs doesn't | Last measured | Verdict |
|---|---|---|---|---|---|
| Render queue | `render_worker.cpp` ring | the same code (a1c5dfc) | Busy counters | [120](120-upstream-dec22.md) | **theirs, taken in U6** |
| Command lists | `recording.cpp` pool | allocated and freed every frame | The pool: up to 11 ms saved on a first start | [B19](40-backlog-history.md), Dec 9 | keep ours: needed at 9-12 screens |
| Ops with nothing to draw | skipped | ded04df encodes them, for its upload lists | Goes with our upload lists | A tie, with the lists ([123](123-upstream-dec26.md)) | **theirs, taken in U7** with the upload lists |
| Dawn from several threads | `gpu.cpp`, the device lock always asked for | asked for when offered (7e16cfe) | `AURORA_DEVICE_LOCK=0` | - | keep ours: same behaviour |
| Frame interpolation | `frame_interpolation.cpp`: 30 to 60 as well, room checks | 60 to 120 and up | 30 fps races, 8-12 screens | [28](28-wild-performance-ideas.md) | keep ours: needed |
| Hidden test window | presents to it | ded04df: skips it | Test runs measure the real work | [101](101-upstream-dec18.md) | keep ours: theirs hides work from timing |

### Pacing, disc, movies, saves, audio, translated code

| Problem | Ours | Theirs | What ours does that theirs doesn't | Last measured | Verdict |
|---|---|---|---|---|---|
| The 60 Hz clock | `vi.cpp` `IntervalForFormat`: locked to the display | a fixed 16,666 us | No repeated refresh every 19 s; 30 fps races | [36](36-performance-attempts.md) | keep ours: needed |
| Late frame start | off for 30 fps races | always | Races of 3+ screens at 30 fps | - | keep ours: theirs reads them as late |
| Disc reads | `dvd.cpp` | the same, other names for addresses | Mod checks | - | the same code |
| Movies | `thp_decode.cpp` | the same code | One log line | 3.15 to 1.11 ms of game thread ([120](120-upstream-dec22.md)) | **theirs, taken in U6** |
| setting.txt | `nand_settings.h` `ReadSettled` | `Read` once | Tries again when a virus scan holds the file | - | keep ours: fixes a failure we saw |
| Voice updates | `snd_voice_native.cpp`, native | the translated game code | Native; check mode | 0.4-1 ms at 8 (Dec 4); a tie now, same memory left behind ([123](123-upstream-dec26.md)) | **theirs, ours removed in U7** |
| Voice blocks after the mix | `audio.cpp` `PrefetchAxParamBlocks` | nothing | The prefetch | About 0.6 ms of misses (Dec 5) | keep ours: theirs has no counterpart |
| Int-to-float in translated code | `FlatGuestMemory.cs` split loads | one 8-byte load | Avoids a CPU stall | [98](98-upstream-dec13.md) | keep ours: theirs has no counterpart |
| Indirect calls | `IndirectDispatchSite` | the same code | `--no-indirect-call-cache` | [98](98-upstream-dec13.md) | the same code (taken in U3) |
| An NTSC-U address, 809C21D4 | `guest_versions.inc`, -0x47C0 | +0xB840 | Matches the addresses on both sides of it | - | keep ours: looks like a mistake in theirs |

**ded04df** (left out in U4: GX worker +1.6 to 2.6 ms) turned out to be seven separate pieces. Three are switches here,
its array reuse came in with U6 (off), and the other three only matter while loading or on the render worker.

## Pictures

Main against the overlap build, same race, compared pixel by pixel:

- **Draw batching on** (`AURORA_FIFO_BATCH=1`): 0 different at 4 and 8 players on one TV and at 6+6 on two. At 12 on one
  TV, 112 pixels differed in one picture. **Main was the odd one there:** its picture differs from its own other 8 runs,
  which all match the batching build.
- **All three switches on** (batching, ring FIFO, uniforms not zeroed): 0 different, two runs each at 8 and 12.
- **All switches off:** 0 different, two runs at 12.

- **Uniforms not zeroed, as the new default:** 0 different at 1 player (`CM1-DK`, `CM1-LUIGI`), 2, 4, 8, 12, 2+2,
  6+6 and 8 with the glow on Clean. M8, M12, B8 and C12 pass, and `gx_fifo_tests`.

Main's odd picture is Toadette's braids drawn on another screen, found and fixed since: doc 122, on `w/flicker-12`. That
fix is not on this branch, so a single differing run at 12 here still needs a repeat before it is blamed on a change.

## Measured

Dec 26, 2:15-3:23 AM, idle PC, one release build (main `2da45f82` plus the switches, `ef2532bd`), three interleaved runs of
80 s each. Milliseconds a frame, mean [lowest-highest run]. "Wait" is the game thread waiting on the GX worker.

| 8 screens | Game busy | Wait | Idle | GX worker |
|---|---|---|---|---|
| ours | 3.47 [3.44-3.48] | 0.25 [0.20-0.32] | 12.92 [12.89-12.95] | 2.55 [2.51-2.61] |
| ours again | 3.50 [3.46-3.53] | 0.19 [0.18-0.19] | 12.95 [12.93-12.99] | 2.47 [2.45-2.49] |
| draw batching | 3.47 [3.45-3.50] | 0.18 [0.17-0.19] | 12.96 [12.93-12.98] | 2.55 [2.54-2.56] |
| uniforms not zeroed | 3.47 [3.46-3.47] | 0.18 [0.16-0.20] | 12.99 [12.98-13.00] | 2.46 [2.43-2.48] |
| ring FIFO | 3.46 [3.46-3.47] | 0.20 [0.19-0.22] | 12.97 [12.96-12.99] | 2.50 [2.48-2.51] |
| their array reuse, our geometry cache off | 3.45 [3.44-3.45] | **1.81** [1.79-1.83] | **11.26** [11.24-11.28] | **4.20** [4.19-4.23] |
| translated voice code | 3.49 [3.46-3.55] | 0.19 [0.17-0.20] | 12.95 [12.91-12.97] | 2.49 [2.47-2.51] |

| 12 screens | Game busy | Wait | Idle | GX worker |
|---|---|---|---|---|
| ours | 5.16 [5.14-5.19] | 0.27 [0.25-0.29] | 11.24 [11.23-11.25] | 3.75 [3.73-3.77] |
| ours again | 5.16 [5.14-5.18] | 0.27 [0.27-0.27] | 11.24 [11.23-11.25] | 3.74 [3.73-3.76] |
| draw batching | 5.20 [5.13-5.28] | 0.28 [0.26-0.30] | 11.19 [11.14-11.22] | **3.96** [3.95-3.97] |
| uniforms not zeroed | 5.19 [5.17-5.21] | 0.22 [0.21-0.24] | 11.26 [11.25-11.27] | 3.67 [3.65-3.71] |
| ring FIFO | 5.22 [5.17-5.27] | 0.24 [0.22-0.26] | 11.22 [11.19-11.25] | 3.73 [3.67-3.78] |
| their array reuse, our geometry cache off | 5.23 [5.21-5.26] | **2.63** [2.58-2.69] | **8.67** [8.60-8.72] | **6.26** [6.21-6.33] |
| translated voice code | 5.19 [5.17-5.23] | 0.26 [0.25-0.27] | 11.21 [11.19-11.23] | 3.75 [3.73-3.77] |

- **Our geometry cache stays.** It saves the GX worker 1.7 ms at 8 screens and 2.5 ms at 12 over upstream's array reuse, and
  the game thread 1.7 and 2.6 ms of idle time.
- **Draw batching: no.** It costs the GX worker 0.21 ms at 12 and gains nothing at 8.
- **Ring FIFO: no.** No difference outside the spread, so ours stays.
- **Uniforms not zeroed: qualifies on timing.** At 12 the worker saves about 0.08 ms and the wait 0.05 ms, both just outside
  the baselines' spread; at 8 it is level. Small, but the pictures and checks are clean, so it is on. Both places that take a
  uniform block write all of it: `build_uniform` clears what it leaves, and the interpolated copies are whole copies.
- **Voice code: a tie.** Our native version no longer measures faster than the translated code (the difference is at most
  0.03 ms). Ours stays for now; it is a candidate to retire, since theirs is less to maintain.
