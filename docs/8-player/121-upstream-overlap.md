# 121. Where we and upstream solve the same problem

Written Dec 25-26, 2026, on `w/upstream-overlap` (aurora branch of the same name), cut from U6 (doc
[120](120-upstream-dec22.md)). Compared: upstream Wiicompiled `d65246d6` and aurora `7bb50c16` against ours. Not
covered: menus, scoring, split-screen layout, the two-TV features and #459 (ours stays).

The rule: theirs only where it is as good or better in timing, the picture is identical, and nothing for 5-12 players or
two TVs is lost.

## The list

"Ours" and "theirs" name the file and function on each side. Times are per frame.

### GX worker, FIFO and display lists

| Problem | Ours | Theirs | What ours does that theirs doesn't | Last measured | Verdict |
|---|---|---|---|---|---|
| Collecting gather-pipe bytes | `gx_worker.h` `FifoAppend` into a buffer, `FlushFifo` copies it to the ring | `gx_worker.cpp` `BeginFifo` / `FifoWrite`, straight into the ring | The write is inline; draw replay tapes can hook it | Never by itself ([98](98-upstream-dec13.md)) | **measure**: `MKW_GX_FIFO_RING=1` |
| A list call written as one command | `gx_stubs.cpp` `GX_HLE_FIFO_WriteCommand`, three writes | `gx_fifo.cpp`, one fused write that skips the parser states | Goes through our tapes and vertex copy | Never | keep ours: tied to the vertex copy below |
| Game-thread copy of the vertex state | `gx_vtx_shadow.cpp`, `gx_dl.cpp` `FollowDisplayListInVtxShadow` | `gx_vtx_shadow.h` `Tracker` | Check mode, a cache of each list's effect | Ours: 1M queries, 0 wrong ([98](98-upstream-dec13.md)) | keep ours: this is the #459 design |
| Hash of the vertex layout | `gx_dl.cpp` `ScanLayoutHashParts` | `gx_dl_cache.h` `HashVtxLayout` | Check mode | Theirs 0.05-0.13 ms faster ([120](120-upstream-dec22.md)) | **theirs, taken in U6** |
| Trusting an unchanged list without hashing | `gx_dl_cache.h` `Probe` with `MKW_GX_DL_DIGEST` | `Probe`, always | Check mode, a way back | Ours 0.20 ms ([33](33-draw-replay.md)); the same thing now | keep ours: same behaviour |
| Drawing while the worker finishes the frame | `vi.cpp`, `MKW_GX_OVERLAP` | the same code | The switch | 0.2-0.3 ms ([120](120-upstream-dec22.md)) | **theirs, taken in U6** |
| Handing draws to aurora's FIFO thread | `fifo.cpp`: every draw and list at once | ded04df + 5833d38: batches of 8 draws or 8 KiB, wakes only a waiting thread | Nothing | Only inside ded04df | **measure**: `AURORA_FIFO_BATCH=1` |

### aurora: vertex data, pipelines, uniforms, textures

| Problem | Ours | Theirs | What ours does that theirs doesn't | Last measured | Verdict |
|---|---|---|---|---|---|
| Not staging the same geometry twice | `command_processor.cpp` geometry cache (`AURORA_GEOMETRY_REUSE`): skips decode, vertex copy and index build | `stage_array`: reuses an array's staged copy, across frames | Whole draws, on every screen | On top of ours, theirs costs 0.20-0.37 ms ([120](120-upstream-dec22.md)); never one against the other | **measure**: ours off, theirs on |
| Index patterns | `AURORA_STATIC_INDICES` | the same code | The switch | No difference ([120](120-upstream-dec22.md)) | **theirs, taken in U6** |
| Clearing uniform memory | `recording.cpp` `map`: zeroes each block, then writes it | ded04df `map_uninitialized`: writes it, clears the tail | Room checks for 12 screens (kept either way) | Only inside ded04df | **measure**: `AURORA_UNIFORM_NOCLEAR=1` |
| Building the pipeline key | `AURORA_PIPE_INCREMENTAL`, `AURORA_PIPE_FRONT`: only what changed | `populate_pipeline_config`, all of it | The reuse; check modes | [33](33-draw-replay.md) | keep ours: theirs is the plain path ours skips |
| Hashing long keys | `hash.hpp`: the secret is kept per seed | rebuilt on each call | The reuse, same hashes | Within noise ([36](36-performance-attempts.md)) | keep ours: same result, less work |
| Plain I8 textures | `texture_convert.cpp`, then a copy | ded04df: straight into upload staging | Nothing | Never; matters while loading, not in a race | not measured: no loading benchmark |
| Which uploads an op copies | `recording.cpp`: each op lists the whole frame's | ded04df: only the new ones | Nothing | Never; matters while loading | not measured: no loading benchmark |
| Draw constants per draw | `pipeline.cpp` `render`: all of them on a change | ded04df: only the word that moved | Nothing | Never; render worker only, which has room | not measured |
| Staging sizes | `resources.hpp`, `frame.cpp` `grow_uniform_buffers` | fixed 24/5/2/8 MiB | 12 screens don't fit in theirs | An overrun at 8 screens ([06](06-eight-view-mode.md)) | keep ours: needed |

### Render worker, interpolation, presenting

| Problem | Ours | Theirs | What ours does that theirs doesn't | Last measured | Verdict |
|---|---|---|---|---|---|
| Render queue | `render_worker.cpp` ring | the same code (a1c5dfc) | Busy counters | [120](120-upstream-dec22.md) | **theirs, taken in U6** |
| Command lists | `recording.cpp` pool | allocated and freed every frame | The pool: up to 11 ms saved on a first start | [B19](40-backlog-history.md), Dec 9 | keep ours: needed at 9-12 screens |
| Ops with nothing to draw | skipped | ded04df encodes them, for its upload lists | Goes with our upload lists | With ded04df | keep ours unless the upload lists change |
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
| Voice updates | `snd_voice_native.cpp`, native | the translated game code | Native; check mode | 0.4-1 ms at 8 (Dec 4); upstream's translator is faster since | **measure**: `MKW_SND_NATIVE_VOICE=0` |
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

So main itself draws a few pixels differently now and then at 12 players (a racer's head, step 300, 1 run in 9). The cause
isn't known. A single differing run at 12 needs a repeat before it is blamed on a change.

Doc 120's interpolated runs differ in the same place: step 300, the same racer's head (x 526-569, y 42-97 in the 892x456
picture; here x 525-569, y 33-97). There, 4 of 12 pictures, main's and U6's together, differ from the most common one, so
interpolation on is probably the quicker way to reproduce it.

## Measured

To be filled in from tonight's runs.
