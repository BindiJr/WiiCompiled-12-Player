# Release notes

## WiiCompiled 12-Player 0.9.14-12p.1: event nights and two TVs

A beta: it passed the automatic checks, but people have played it less than the last release.

### New

- **Cup nights.** Play cups of 4 races with a card for every player between races, a podium after each cup, and a winner
  of the night. The final cup counts double, and a tie for the night goes to sudden death.
- **Coins and cup twists.** Coins count as cup points (up to 5 a race), and each cup can have a twist: Bounty, Giant
  killer, Revenge, Slipstream or Untouchable. It can be switched off.
- **Names and ratings.** Players can use a name. Their VR, races and wins are kept, and the new Players page shows them.
- **Two TVs.** Split the players over two screens, each laid out for the players on it.
- **Come and go.** Players can join or leave between races.
- **Race stats.** Every finished race is saved to `Stats` in the data folder, for later use.
- **New menus.** The join, character, vehicle, course and results pages were rebuilt to fit 2 to 12 players.
- **Any window shape.** 4:3, 16:10 and ultrawide work in races and menus.
- Players can pick the same character.

### Fixed

- Rare flicker in 12-player races (hair from one screen drawn on another).
- Falling off the course and lightning now cover each player's whole screen, whatever its shape.
- The course camera darkens with lightning like every other screen.

### Under the hood

- Based on upstream WiiCompiled 0.9.14, plus its fixes up to December 26, 2026.

### Known issues

- Windows only. Retro Rewind is untested. GameCube adapters and Wii Remotes are untested beyond 4 players.
- With 2 players on an ultrawide screen, Blooper ink stays in the middle of the screen.
- If the saved shader cache is damaged, two starts are slow instead of one.

### Installing

Run `WiiCompiled12P-Setup.exe` and choose your own Mario Kart Wii disc image. Windows may warn that the setup is
unsigned. The game is built on your PC from your disc, which takes a while and needs about 20 GB free; nothing from the
game is in the download. Installing over an older version keeps your settings and saves. Close the game first.
