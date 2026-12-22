# 111. Display settings across the game, our front end and the F10 menu (study, Dec 22, 2026)

The user's ask: "render resolution settings and whatever need to operate consistently between my added menus and
the base WiiCompiled/aurora menus; anything that applies to one should apply to the other ... resolution, all that
stuff." This is a study. No code was changed.

There are three places a setting can show:

- **Game:** the game's own menus and races (the GX picture).
- **Page:** our RmlUi front-end pages (front_end_page.cpp), including the 3D models, Mii faces, course movies and the
  game font.
- **F10:** the settings overlay (ImGui).

## 1. How each one is drawn (the facts the table rests on)

| | Rendered at | Composited | Scale |
|---|---|---|---|
| Game | Internal size. `[video] resolution_multiplier` gives the Wii's 640x528 x scale, widened to the shape (window.cpp `frame_buffer_size` 296-339); Auto (0) matches the window's pixels. | Letterboxed into the window (`calculate_present_viewport_for_aspect`, gpu.cpp 356); area filter when shrinking | — |
| Page | **The window's pixels, inside the game's letterbox rectangle.** Context = the same viewport as the game blit (rmlui.cpp 54-65, 560-573; aurora.cpp 955). Never the internal size. | Its own target, a premultiplied overlay in the same pass and viewport (aurora.cpp 1093-1097) | dp = viewport height / 1080, set every frame (front_end_page.cpp 2327) |
| Page imagery | 3D models: the game draws each into a 256x256 EFB copy. Mii faces: 48 px EFB copies. Both are scaled by the internal size (`scale_copy_dst`, GXFrameBuffer.cpp 65-80). Course movies: the THP's own size, no mips (front_end_movie.cpp 494). `game://` art: the TPL's size, with mips (front_end_art.cpp 346). Font: atlas level from the dp (front_end_font.cpp 495). | Drawn by the page's one sampler: linear, mip linear, anisotropy 1 (rmlui/pipeline.cpp 808-817) | — |
| F10 | The window's pixels, full surface, after game and page (aurora.cpp 1102-1123) | On top of everything; not on the mirror window | `SettingsScale` (settings_scale.h 9-15): min(fit, max(1, DPI, min(w/1920, h/1080))) (U5) |

Measured (headless captures, `D:\mariokart_8_player\menu-resolution-out`; our page at section 0x54, the race after):

| Window | Internal scale | Game picture | Page layer |
|---|---|---|---|
| 1920x1080 | 1x | 892x456 | 1920x1080 |
| 1920x1080 | 3x | 2675x1368 | 1920x1080 |
| 2560x1440 | 1x | 892x456 | 2560x1440 |
| 3840x2160 | 1x | 892x456 | 3840x2160 |
| 3840x2160 | 2x | 1783x912 | 3840x2160 |

(The race is 2 TVs wide: 1783x456 at 1x.)

Models on the page do follow the internal scale. At 4K, 1x is visibly blocky and 2x is clean
(`model-4k-1x-vs-2x.png`). At 1080p 1x and 3x look the same, because a card shows the model at about 170 px, under its
256.

The user's own settings (MergePlay Config.toml): borderless 2560x1417, `resolution_multiplier = 4`, `msaa = 4`.

## 2. Setting by setting

✔ consistent · ✖ inconsistent · — doesn't apply

| Setting | Game | Page | F10 | Verdict |
|---|---|---|---|---|
| **Internal resolution** (`resolution_multiplier`, F10 "Sharpness") | Sets the 3D picture's size | Text, boxes and art: always window pixels, so they ignore it. The models, Mii faces and the game backdrop under the page follow it. | Ignores it (window pixels) | ✔ by kind: game imagery follows it everywhere, 2D UI never does. ✖ in one spot: at 4x the 1024 px model and Mii copies are shrunk 4-6x into a card with no mips (only `game://` art gets mips), so edges can shimmer when the model turns. Not seen in stills; needs a look in motion. |
| **Internal resolution default** | `main.cpp:1908` falls back to **1x** when the key is missing; the generated Config writes **0 (Auto)** (runtime_config.h 392) | same | the combo shows what's in the file | ✖ the code and the template disagree. A Config without the key gets 1x: a blocky game and blocky models next to a sharp page at any big window. |
| **Window size, fullscreen, borderless** | Fitted in, letterboxed | Follows: the context is the letterbox viewport, the dp is its height / 1080 | Follows | ✔ |
| **UI scale with the window** | — | height / 1080, no floor, no DPI | max(1, DPI, min(w/1920, h/1080)), capped to fit | ✔ at 1080p (1), 1440p (1.33), the user's 2560x1417 (1.31), 4K (2) and ultrawide 3440x1440 (1.33). ✖ below 1080p (1280x720: page 0.67, F10 1.0) and with Windows display scaling (150% on a 1080p laptop: page 1.0, F10 1.5). |
| **Aspect, widescreen, force_aspect** | 16:9 / 4:3, stretch or black bars (dynamic_aspect.cpp 184-193) | Same rectangle as the game, so the bars match | Whole window | ✔ (F10 over the bars is fine: it's an overlay) |
| **MSAA** (`msaa`, F10 "Smooth edges") | 1/2/4/8 on the game's frame buffer | Its own fixed 4x, for its vector shapes (WebGPURenderInterface.hpp 22-23); the models' edges come from the game's MSAA, since they're game draws | ImGui's own AA | ✔ in effect: the page's 3D follows the setting, and its 2D is always smoothed, like F10. ✖ on paper only: "Smooth edges = off" doesn't make the page's boxes jaggy. Leave it. |
| **MSAA default** | Code falls back to 1 (runtime_config.h 1463); the template writes 4 | — | — | ✖ same kind as the resolution default |
| **Texture filtering** (`force_anisotropy`) | 16x on mipmapped game textures (texture.cpp 316-357) | Flat UI quads: anisotropy has nothing to do. Models get the game's samplers inside their own draw. | — | — for 2D; ✔ for the models |
| **Frame interpolation** | Races only (off in menus unless `MKW_MENU_INTERPOLATION`) | Not interpolated; the same page image is laid over every in-between frame (aurora.cpp 973-975) | Same as the page | ✔ (the page only shows in menus) |
| **Look options** (doc 78: lighting, shadows, bloom, texture detail) | Applied to the game's draws | The models and backdrop are the game's draws, so they get them; 2D art doesn't | — | ✔ (models: by reading, not captured) |
| **Copy filter / gamma** (`disable_copy_filter`) | Applied in the display copy (XFB) | The page lays over the same presented picture (no backdrop filters in our pages, so the EFB-replace path at aurora.cpp 1047 never runs) | — | ✔ |
| **Mirror window / two TVs** | The mirror shows the main render, letterboxed to its own size (mirror.cpp 245-284) | Second context at the main context's size, drawn over the mirror (rmlui.cpp 596-627) | Not on the mirror | ✔ (F10 staying on the PC's screen is right). Not checked: a mirror much smaller than the main window shrinks the page's text with no font re-pick (the atlas level follows the main dp). |
| **Course movies** | The game plays them at their own size | THP size (≤1024), no mips, shrunk to a tile on Courses (32 at once) | — | ✖ likely: shrinking 1024 → about 200 px with no mips shimmers. Not seen in stills. |

## 3. The rule

**What the game draws follows the game's video settings, wherever it is shown. What we draw as UI follows the
window, the same way the F10 menu does.**

- *Game imagery* (the 3D picture, the menu backdrop, models and Mii faces on our page, movies) follows the internal
  resolution, MSAA, filtering and the Look options. Shown smaller than it was rendered, it should be filtered down
  cleanly (mips), never pixel-skipped.
- *UI* (our page's text, boxes, cards, icons, and the F10 menu) is drawn at the window's own pixels and sized by
  **one** shared scale function, so a window that makes F10 bigger makes our page bigger by the same amount.
- *Defaults* live in one place: the value a missing Config key falls back to is the value the generated Config writes.

Today the first point holds except for minification. The second holds at 1080p and up, but not below 1080p or with
Windows display scaling. The third doesn't hold for `resolution_multiplier` and `msaa`.

## 4. Fixes, ranked

| # | Fix | Why | Size | Owner (files) |
|---|---|---|---|---|
| 1 | One default for internal resolution and MSAA: a missing `resolution_multiplier` falls back to 0 (Auto) and a missing `msaa` to 4, as the template writes | A Config without the key gets a 1x blocky game and blocky page models next to a sharp page; with Auto, game and page always match the window | S: 2 fallbacks (main.cpp:1908, runtime_config.h:1463) and a unit test. The user's Config is unaffected (both keys set). | main.cpp (conductor's OK) + runtime_config.h |
| 2 | Mips (or a box downscale) for the page's game imagery: the model and Mii EFB copies and the course movie frames | At the user's 4x a 1024 px model is drawn into about a 230 px card, and 32 movies are shrunk 5x; with no mips both can shimmer in motion | M: GPU mip generation for registered copy textures in aurora's RmlUi texture path (WebGPURenderInterface.cpp 434-441, 528-537), and once per decoded movie frame (front_end_movie.cpp 494). Measure the movie cost; 32 tiles a frame. Verify first: a short capture of Characters and Courses at 4x in motion. | aurora (RmlUi path) + front_end_movie.cpp |
| 3 | One UI scale for the page and F10: the page asks `settings_overlay::SettingsScale`'s resolution-and-DPI term instead of its own height / 1080 (it keeps fit-to-window, since it is a full 1920x1080 layout) | Same size steps for both menus at every window, including below 1080p and on scaled Windows displays | S: front_end_page.cpp 2327 plus a shared helper in settings_scale.h; tests next to settings_scale_tests.cpp | front_end_page.cpp (menu worker) |
| 4 | Pick the font atlas level from the mirror's own dp when the page draws on the mirror | Text on a small mirror window is shrunk, not re-rasterised | S-M, and only if two TVs show soft text | aurora rmlui.cpp 596-627 + front_end_font.cpp |
| 5 | (no change) The page's fixed 4x MSAA and its plain sampler | They smooth our own 2D only, as ImGui does for F10. Following "Smooth edges off" would only make our boxes jaggy. | — | — |

Not verified here (needs a real display or motion): fixes 2 and 4, and the Look options on the page's models
(by code reading only).

## 5. Results (Dec 22, 2026, branch `w/menu-res-fixes`)

1. **Defaults: done.** A missing `resolution_multiplier` now means Auto and a missing `msaa` means 4x.
   - Both values are constants in runtime_config.h (`kDefaultResolutionMultiplier`, `kDefaultMsaa`), used by the
     accessors' fallbacks and by the generated Config.toml (`DefaultConfigText()`).
   - runtime_config_tests parses the template and checks it against the constants.
   - main.cpp and the F10 combo's starting value (settings_overlay.cpp:111) no longer pass their own 1x.
   - Test copies have always run without these keys (1x, no MSAA). `Start-TestGame` now writes
     `resolution_multiplier = 1` and `msaa = 1` into the copy's `[video]` table unless the case names them, so check
     results and pictures are unchanged.
2. **Shimmer: checked, none to fix.** Consecutive frames at the user's settings (4x, 2560x1417, MSAA 4) of
   Characters (models turning: `luigi-strip.png`, `bowser-strip.png`) and Courses (movies playing:
   `movie-strip.png`), in `D:\mariokart_8_player\menu-res-fixes-out\mov4x`.
   - Model edges and wheel spokes hold steady from frame to frame.
   - The course tiles show the movie near its own size (little shrinking), and the windmill lattice is clean.
   - Not checked: a 4K window, where the models shrink less and the movies the same.
3. **One UI scale: done.** The page's dp is now `settings_overlay::ResolutionScale` (settings_scale.h), the
   resolution step F10's `SettingsScale` is built on: the smaller of width / 1920 and height / 1080.
   - Before, in a 4:3 window (640x480, the smallest window) the page, sized by height alone, was cut off at both
     sides. Now it fits by width, whole and letterboxed. 16:9 windows are unchanged.
   - The page doesn't take F10's DPI term or its small-window floor: it is a whole 1920x1080 layout that must fit
     its window. F10's narrow-window fit (`MenuBarScale`) was already there.
   - Captures at 640x480, 1280x720, 1920x1080 and 3840x2160: `menu-res-fixes-out/fix3/fix3-sheet.png`.
4. **Mirror text: checked, no fix.** The second TV's page is laid out at the main window's size and fitted to the
   mirror.
   - With a mirror smaller than the main window (960x540 from 1280x720) the text is crisp.
   - With one 1.5x larger (960x540 from 640x480) it's readable but softer (`mirror-text-down-vs-up.png`).
   - At an event both TVs run at one resolution with the mirror maximised: 1:1.
   - Worth fixing only if a TV is ever much larger than the players' window.
5. **Per-TV resolution: queued (user, Dec 22: "Yes, queue it").** Two TVs render one double-wide frame sized from
   the main window (window.cpp `frame_buffer_size`, `g_dualCanvas`), so TV 2 always gets TV 1's size. The second
   page context is laid out at the main context's size (rmlui.cpp `record_second_frame`), and Auto looks at TV 1
   only. A bigger TV 2 therefore gets a stretched, soft picture and soft menu text.
   - The plan, at today's cost when both TVs are the same size:
     - render at the larger TV's size, with an area-filtered shrink for the smaller one;
     - an optional TV 2 resolution cap;
     - the second page laid out at the mirror window's own size;
     - Auto counting both TVs;
     - the separate present thread kept.
   - Size M. Needs a real two-display test.
