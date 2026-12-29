# 126. A Mac version: where we stand, what is done, the first run on the MacBook

Merged Dec 29, 2026 (b5aa1b73). Built on `w/mac-build` (aurora branch of the same name), cut from main `4e42a7e1` / aurora `0445b4e`. Compared
with upstream main `d429239a` and aurora `10edc0b`. Results from GitHub's
machines, Dec 29 (checked): on Linux the platform tests pass and the whole runtime compiles. On an Intel Mac **all 990
files of ours and aurora's compile for Apple Silicon without an error**, and the platform tests and the setup scripts'
tests pass. That run was still red, only because the last step counted four probe files of CMake's own; fixed since.
**The game itself has not been built or started on a Mac yet.** Changes after that run (marked "new") are not compiled.

- **checked** = files compared, or a text search over all of our code.
- **read** = concluded from reading code. A compiler or a real Mac may disagree.

## In short

Upstream runs on Macs and we still have all of its Mac code (checked). Our own code now compiles for Apple Silicon too.
What is left needs the MacBook: the translated game, the final link, and everything you see, hear and hold.

## Upstream's Mac and Linux changes we didn't have

| Upstream | What it does | Now |
|---|---|---|
| 4d87b7c, f73ffbd, d678a9d | Linux build works without the system's C++ headers | taken, both scripts are upstream's files |
| 1eac270e | One more test in the Mac list of `build.yml` | taken, with our own newer tests |
| #464's speed profile | Trained profile for the translated code. Windows uses ours instead; Mac and Linux builds got none | taken for Mac and Linux only |
| d2ef66ad | Translator output assembles on any system | on `w/upstream-u9`; not needed to build on a Mac for itself |

The Mac scripts, the Mac setup program, the Linux setup and AppImage scripts, and aurora's Metal files were the same as
upstream's when compared (checked); since then ours carry our own names.

## Our own code

| What | Kind | State |
|---|---|---|
| Draw replay's timer was an x86 instruction | **blocks compiling** on ARM | fixed; x86 keeps the same instruction |
| Headers that only a neighbour brings in (`front_end_profiles.cpp`, `eight_view_mode.cpp`) | could block compiling | fixed; the Mac compiler found no more |
| RmlUi (our menus) is off upstream, so nobody had built it in this project on a Mac | could block compiling | compiles; not seen on screen |
| Controllers: our input thread is not the one SDL's IOKit driver reports plugging and unplugging to | **blocks playing** with some pads | fixed by reading: thread off on a Mac, as upstream. `AURORA_INPUT_THREAD=1` turns it on |
| Draw replay (on by default) was only ever checked on Windows and x86 | could block running | `MKW_DRAW_REPLAY=check` first, `=0` if it draws wrongly |
| Second window could wait for its screen's refresh and slow the race | speed | fixed by reading: never waits on a Mac |
| Problem reports: no zip, no system facts, opened with a Linux program | missing feature | done for the Mac |
| Two copies on one data folder | missing feature | new: a lock file in the data folder, Linux too. The second copy waits 5 s for a closing one, then ends |
| "Controller not opened" warning | missing feature | new: reads the Mac's device list. Silent when SDL got a pad from Apple's framework without its real numbers |
| Core placement, Pico controller bridge, frame pacing by the Windows compositor, graphics memory reading, the lights thread and input health numbers | missing feature | compile and do nothing (next section) |
| The setups used upstream's app names and folder | would replace an upstream install, and our game never found its disc path there | new: names of our own, [doc 35](35-installer.md) section 2 |
| The Mac setup package refused version numbers like 0.9.14-12p.2 | blocks packaging | new: takes them |
| All game-level checks are Windows scripts | missing tool | open |

No Windows header is used without a guard (checked, all of the runtime and aurora's compiled files). The weak symbol in
`hook_fingerprints.cpp` is no problem: the game always has it and no test links that file (read).

## What does nothing on a Mac: does the first run need it?

Read from code. **None of it is needed to start, play and judge the picture.**

| | First run | Later |
|---|---|---|
| Only one copy | done | |
| "Controller not opened" | done; F10 > Controls names the pad and hides the DirectInput setting | |
| Core placement | no; macOS doesn't allow it anyway | see thread priority below |
| Pico controller bridge | no; pads connect directly | only if Bluetooth can't hold enough pads |
| Pacing by the Windows compositor | no; the display's own refresh paces it | look at the frame pacing numbers first |
| Graphics memory reading | no; on 8 GB watch Activity Monitor instead | the number for the performance display |
| Lights thread, input health numbers | no; lights go straight through SDL | if lights cause hitches with many pads |
| Test and timing scripts (PowerShell) | no; first runs are by hand | needed before Mac speed work |

## What an M2 changes

The user thinks the MacBook Pro is an M2; not checked. Apple menu > About This Mac tells chip, memory and macOS.

- **No x86 instructions.** Our x86 speed paths don't apply; the general or ARM ones run. ARM also lets one core see
  another's writes in a different order than x86 does. A mistake in our threaded code that never shows on a PC can show
  there, as a rare glitch or hang.
- **Memory pages are 16 KB, not 4 KB.** Upstream handles it with checked memory access, which costs some speed (read).
- **Memory is shared** by processor and graphics: 12 players' textures, the game and macOS use the same pool. With 8 GB,
  building is the tight part (the script runs one translated-code job per 2 GB).
- **Outside screens:** plain M2 one, M2 Pro two, M2 Max up to four (Apple's pages for
  [Pro and Max](https://support.apple.com/en-us/149476); [Plugable](https://kb.plugable.com/docking-stations-and-video/understanding-external-display-support-on-apple-m1-m2-m3-and-m4-chips)
  for the plain M2). On a plain M2, two-TV mode means the MacBook's own screen plus one TV.
- **macOS:** the build is set for 12.0 and newer. MetalFX upscaling needs 13, music muting for other apps 14.2 (read).
  Upstream's guide asks for 14, so update to 14 or newer.

Intel gets nothing extra beyond upstream's own checks.

### What we looked for in our code

All read, not measured. Nothing found that is clearly wrong; only the thread priority was changed.

- **Order of writes between threads.** Data handed from one thread to another goes through a lock or a release/acquire
  pair: draw queue (`gx_worker.cpp`), staging buffers (`frame.cpp`), second window (`mirror.cpp`), window probe
  (`window_probe.cpp`), pads (`pad_cache.cpp`), movies and pictures of the front end, player stats. The loosely ordered
  values are counters and settings, where a late value does no harm. Rare faults can still only show on the MacBook.
- **16 KB pages.** Nothing of ours depends on 4 KB: `race_determinism.cpp`'s 4096 is only a block size for comparing. The
  Mac's memory code (`guest_flat_memory_macos.cpp`) asks the system for the size, but its tests only ran with 4 KB pages.
  With 16 KB the checked access path runs and the null pointer reports are off.
- **Cache lines** are 128 bytes, our spacing is 64 (`gx_worker.cpp:81-95`, `gx_worker.h:31`, `gx_vertex.cpp:19`,
  `vi.cpp:55`). Never a wrong result; it can cost some speed between the game and draw threads. Measure before changing.
- **Unaligned reads:** ours copy bytes. No packed structures.
- **Waiting in place:** the draw thread's short spin (`CpuRelax`, `gx_worker.cpp`) has no pause instruction on ARM. Costs a
  little power.
- **Thread priority** (new): the game thread, GX worker, FIFO processor and render worker now ask macOS for its most urgent
  class, so they stay on fast cores. Before, aurora's start-up call took the game thread out of those classes. Not measured.
- **Decimals.** The translated game is built without the shortcuts that change results, on every system. The Mac's own
  sine, cosine and power functions may differ in the last digit, and ours use them for cameras and menus, partly written
  into the game's memory (`screens.part.h`). So a race recorded on a PC is not promised to replay the same on a Mac.

## What GitHub checks now

In `branch-checks.yml`, only for pushes to `w/mac-build` or when started by hand:

1. Platform tests on Linux and on an Intel Mac.
2. Aurora with its libraries and the whole runtime, compiled on both as the game compiles them. The Mac one compiles for
   Apple Silicon (a last step fails if any compiled file isn't) and also takes each file alone.
3. Disc extraction and app packaging tests on the Mac.

GitHub had no free Apple Silicon machine on Dec 29, so pushes use its Intel Macs. The same jobs run on Apple Silicon as well
when started by hand. So on pushes the ARM code is compiled but its tests don't run.

A failed step puts up to 10 of its errors and their total in the run's annotations, which can be read without signing in
(`.github/scripts/annotate-errors.py`).

The Windows and translator jobs also run for that branch. No game file is in the checkout, and no artifact or cache is
kept. Not covered: the translated code, the final link, anything on screen. Aurora's commit must be pushed first, or the
checkout fails.

## First run on the MacBook

For you, alone, no programming. Allow an evening: the build runs by itself but may take an hour or more (not measured).
Wait until we say the branch is ready. The disc image and everything made from it stay on the MacBook.

"Paste" means: copy the grey line, click the Terminal window, Cmd+V, Enter.

**1. Look at the Mac.** Apple menu > About This Mac.
- You see: chip, memory, macOS version. Note all three.
- macOS older than 14: update first (System Settings > General > Software Update).
- Have about 25 GB free and plug in the charger. Copy the disc image to the Mac, for example into Downloads.

**2. Open Terminal.** Cmd+Space, type `Terminal`, Enter.
- You see: a window with a line ending in `%`. That line means "ready for the next step", here and below.

**3. Install Homebrew**, which fetches the build tools. Paste the install line from the front page of
[brew.sh](https://brew.sh).
- It asks for your Mac password. Nothing shows while you type; press Enter after it. Then Enter once more to go on.
- You see at the end: `Installation successful!` and "Next steps" with a few lines to paste. **Paste those too.**
- If this fails: send a picture of the window.

**4. Install the tools.** Paste one, wait for the `%`, then the other. The second may ask for the password.

```bash
brew install cmake ninja
brew install --cask dotnet-sdk@8
```

- If it says `command not found: brew`: the "Next steps" lines of step 3 were missed. Scroll up and paste them.

**5. Get the mod.** Paste both.

```bash
git clone -b eight-player-split-screen https://github.com/BindiJr/WiiCompiled-12-Player.git ~/WiiCompiled-12-Player
cd ~/WiiCompiled-12-Player
```

- You see: `Receiving objects: 100%`, and the ready line now has `WiiCompiled-12-Player` in it.

**6. Build and start.** Paste:

```bash
Launcher/macos/first-run.command
```

- You see: lines starting with `==>`. First it checks the tools, then fetches files, then **a window asks for the disc
  image**: choose it. If macOS asks whether Terminal may open a folder: Allow.
- Then a long stretch of moving text. That is the build. Leave the lid open.
- At the end the game starts by itself, slower than normal this first time: it compares its drawing with the slow, safe way.
- `*** STOPPED`: the lines under it say what to do. Doing step 6 again goes on where it stopped.

**7. In the game: does it start?** You should see our front end with its menus. Close it again with Cmd+Q.
- Black, wrong colours, missing things: take a photo and note where.
- Nothing opens, or it closes by itself: go to "When something fails".

**8. Play at normal speed.** Paste, and try these in order. Stop at the first bad one.

```bash
Launcher/macos/first-run.command play
```

| | Try | Good when |
|---|---|---|
| a | The menus, then a race alone | picture right, sound without crackling |
| b | One controller | buttons, rumble and light work, also after unplugging it in a race and plugging it back in |
| c | A race with 4 screens, then 12 | every screen right |
| d | 4 controllers, then 8 or more, some by cable, some by Bluetooth | all found, none drops out |
| e | A TV by cable | second window opens, goes full screen, closes; pulling the cable doesn't end the game |
| f | 12 screens again, charger in | feels smooth. F10 (on the MacBook: fn + F10) opens the settings bar; its Frame rate menu can show the number |

Picture wrong in a race? Paste `Launcher/macos/first-run.command plain`. If that one is right, tell us: it says where the
fault is.

**When something fails.** Paste:

```bash
Launcher/macos/first-run.command logs
```

A Finder window shows a file `mac-logs-....zip`. Send back:
1. that file,
2. the step or letter where it stopped, and one sentence on what you saw,
3. a photo if it was the picture,
4. chip, memory and macOS version from step 1.

Send it to us directly, not to GitHub or Discord: it holds your Mac user name. The game's own data is left out of it.

**Later.** The app is in the folder `WiiCompiled12P-build` in your home folder, as `WiiCompiled 12-Player`; double-click it.
It keeps its own settings and can sit beside an upstream install. Keep the `WiiCompiled-12-Player` folder: the game reads
its files from there. For a newer version: `cd ~/WiiCompiled-12-Player`, `git pull`, then step 6.

For us: `check` compares draw replay only with the American disc; replay is off for the others. The script
(`Launcher/macos/first-run.command`) has only been read through, never run on a Mac.

## Only a real Mac can tell

Picture and shaders on Metal, sound, controllers (above all many over Bluetooth), the second screen and macOS's full-screen
spaces, speed and heat, rare thread-order faults, macOS's permission prompts, and whether the finished game links and starts.
The link needs the translated game, which never goes to GitHub.

## Next, in order

1. Push, and let the GitHub jobs look at the new parts.
2. First build and start on the MacBook: first link. Likely small.
3. Whatever the first picture shows. The largest unknown.
4. Many controllers and the second screen. Medium.
5. Speed at 12 players. Possibly large.
6. A finished setup package. Its names and version are done; nobody has built one of ours yet.
