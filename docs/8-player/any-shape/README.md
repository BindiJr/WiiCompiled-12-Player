# 4y any window shape: mockup tools (not built yet)

- `fe-cap.ps1`: captures our front-end pages (game layer, RmlUi layer and its alpha) at a given window size through
  Test-Slot. Example: `-Name s219 -Out <dir> -W 2520 -H 1080 -Scale 0 -ExeDir <build>`.
- `shape-mock.py`: rearranges the real 16:9 page pieces (from the `s169` capture) over the game layer captured at
  each shape, giving Characters & Vehicles and Courses at 4:3, 21:9 and 32:9. Its paths point to
  `D:\mariokart_8_player\menu-res-fixes-out\shapes`. The pictures stay there and aren't committed (game art).
- The rule the mockups show: the page is 1080 dp tall and as wide as the window.
  - Wide (Hor+): the extra width goes to gaps; at 32:9 the character grid is 12x2 and the course vote panel is a
    column on the right.
  - 4:3: the content block shrinks to fit the width, while the bands, title, Back and help line stay full size.
  - The game layer below 16:9 needs dynamic_aspect.cpp to use the game's own 4:3 menu layout instead of Vert+.
    Conductor OK, menus only.
