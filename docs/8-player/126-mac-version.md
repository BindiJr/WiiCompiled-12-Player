# 126. A Mac version: where we stand, what is done, the first run on the MacBook

Dec 29, 2026, on `w/mac-build` (aurora branch of the same name), cut from main `4e42a7e1` / aurora `0445b4e`. Compared
with upstream main `d429239a` and aurora `10edc0b`. On GitHub's Linux machines the platform tests pass and the whole
runtime compiles (checked, Dec 29). **Nothing has been compiled or run on a Mac yet.**

- **checked** = files compared, or a text search over all of our code.
- **read** = concluded from reading code. A compiler or a real Mac may disagree.

## In short

Upstream runs on Macs and we still have all of its Mac code, so the base is there (checked). In our own code only one
thing was sure to stop an Apple Silicon build, and it is fixed. The rest is unknown until a Mac compiler has seen it; the
new GitHub jobs do that without the game. After that comes the MacBook.

## Upstream's Mac and Linux changes we didn't have

| Upstream | What it does | Now |
|---|---|---|
| 4d87b7c, f73ffbd, d678a9d | Linux build works without the system's C++ headers | taken, both scripts are upstream's files |
| 1eac270e | One more test in the Mac list of `build.yml` | taken, with our own newer tests |
| #464's speed profile | Trained profile for the translated code. Windows uses ours instead; Mac and Linux builds got none | taken for Mac and Linux only |
| d2ef66ad | Translator output assembles on any system | on `w/upstream-u9`; not needed to build on a Mac for itself |

The Mac scripts, the Mac setup program, the Linux setup and AppImage scripts, and aurora's Metal files are the same as
upstream's (checked).

## Our own code

| What | Kind | State |
|---|---|---|
| Draw replay's timer was an x86 instruction | **blocks compiling** on ARM | fixed; x86 keeps the same instruction |
| Headers that only a neighbour brings in (`front_end_profiles.cpp`, `eight_view_mode.cpp`) | could block compiling | fixed; more may turn up |
| RmlUi (our menus) is off upstream, so nobody has built it in this project on a Mac | could block compiling | open |
| Controllers: our input thread is not the one SDL's IOKit driver reports plugging and unplugging to | **blocks playing** with some pads | fixed by reading: thread off on a Mac, as upstream. `AURORA_INPUT_THREAD=1` turns it on |
| Draw replay (on by default) was only ever checked on Windows and x86 | could block running | `MKW_DRAW_REPLAY=check` first, `=0` if it draws wrongly |
| Second window could wait for its screen's refresh and slow the race | speed | fixed by reading: never waits on a Mac |
| Problem reports: no zip, no system facts, opened with a Linux program | missing feature | done for the Mac |
| Core placement, Pico controller bridge, "controller not opened" warning, only-one-copy guard, frame pacing by the Windows compositor, graphics memory reading | missing feature | compile and do nothing off Windows |
| With the input thread off: its separate lights thread and input health numbers | missing feature | lights go straight through SDL |
| The setup still says "WiiCompiled": same app name and folder as an upstream install | cosmetic, but would overwrite it | open; build into an own folder (below) |
| All game-level checks are Windows scripts | missing tool | open |

No Windows header is used without a guard (checked, all of the runtime and aurora's compiled files). The weak symbol in
`hook_fingerprints.cpp` is no problem: the game always has it and no test links that file (read).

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

Wait until the GitHub jobs are green. The disc image stays on the MacBook.

**Install**

1. `xcode-select --install`
2. [Homebrew](https://brew.sh), then `brew install cmake ninja` and `brew install --cask dotnet-sdk@8`
3. `nodtool-macos-arm64` from [nod's releases](https://github.com/encounter/nod/releases) (the setup uses
   v2.0.0-alpha.12), renamed `nodtool`, then `chmod +x nodtool`

**Build** (needs internet; upstream's guide is `docs/building-macos.md`)

```bash
git clone -b w/mac-build https://github.com/BindiJr/WiiCompiled-12-Player.git
cd WiiCompiled-12-Player
git submodule update --init --recursive
Launcher/local-build-macos.command --profile base --output-dir "$HOME/WiiCompiled12P-build" \
  --game /path/to/disc.iso --nodtool /path/to/nodtool
```

Use the main branch once this is merged. If memory runs out, add `--parallel 2`. Start the `WiiCompiled.app` in the output
folder from there; don't copy it to Applications, where an upstream install would be replaced.

**Look at, in this order**; stop at the first that fails and keep the log folder

1. **Starts:** reaches our front end. First start from Terminal with
   `MKW_DRAW_REPLAY=check path/to/WiiCompiled.app/Contents/MacOS/WiiCompiled`.
2. **Picture:** menus, then a 1-player race, then 4 and 12 screens.
3. **Sound:** menus and race, no crackle.
4. **One controller:** buttons, rumble, light; unplug and plug it back in during a race.
5. **Many controllers:** 4, then 8 and more, USB and Bluetooth mixed.
6. **Second screen:** open, full screen, close, unplug the cable.
7. **Speed:** 12 players first, on mains power, without `check`.

## Only a real Mac can tell

Picture and shaders on Metal, sound, controllers (above all many over Bluetooth), the second screen and macOS's full-screen
spaces, speed and heat, rare thread-order faults, macOS's permission prompts, and whether the finished game links and starts.
The link needs the translated game, which never goes to GitHub.

## Next, in order

1. Push, and fix what the GitHub jobs find. Size unknown; likely many small things.
2. Build on the MacBook: first link and first start. Likely small.
3. Whatever the first picture shows. The largest unknown.
4. Many controllers and the second screen. Medium.
5. Speed at 12 players. Possibly large.
6. Own app name, folder and setup package. Small to medium.
