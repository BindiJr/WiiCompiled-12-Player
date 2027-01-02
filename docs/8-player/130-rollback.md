# 130. Rollback: from "in theory" to a working step back

Dec 31, 2026, branch `w/rollback-proof`. User: "get rollback from theoretically possible to actually possible". For
online play each PC guesses what the others pressed, and when a guess was wrong goes back a few steps and runs them
again before the next picture. Sections 2 to 6 are about that part; section 8 joins two games on one PC.

## 1. Where it stands

| What rollback needs | State |
| --- | --- |
| The same inputs give the same race | yes, on one PC (doc 29) |
| Go back a few steps and run them again, exactly | **yes**: section 3 |
| Fast enough to fit in a frame | **yes on this PC**: 7 steps back in 3.6 ms of a 16.7 ms frame (section 4) |
| Nothing left over from a wrong guess | **yes**: the race, its statistics, the cup coins and the sounds (section 5; the sounds were counted and compared, nobody has listened to a race) |
| Two different PCs get the same race | **never tested** |
| Sending inputs, waiting, guessing, going back | **yes, between two games on one PC** (section 8) |
| Each game shows only its own players | **yes**, 1 to 8 a side, 12 in all (section 8) |
| The games agree on the race themselves | **yes**, whole cups (section 8) |
| All twelve vote for the course, in both games | **yes** (section 8) |
| The same on every course and arena | **yes**, all 32 courses and 10 arenas in both battles (section 12) |
| One game quits or drops out | **yes**, the other one goes on (section 8) |
| Connecting over the internet | **built for two PCs on one private network** (Tailscale and the like), tried on one PC only (section 8) |

## 2. How the test works

`MKW_ROLLBACK_TEST=<steps>[,<every>][,stay][,fast][,same][,oldsound][,links]` (`runtime/src/hle/race_rollback.part.h`), inside a real race, around
`RaceScene_Step` (PAL 80554AD4), which is the whole race: karts, items, course objects, CPU drivers, Lakitu (doc 64).
Every <every> steps it goes back <steps> steps, runs them **with wrong inputs** (everyone lets go), goes back again and
runs them with the right ones. The wrong run has to be noticed, or the comparison would see nothing. With `stay` the
race carries on from the rerun, so anything lost shows up later in the race.

`Launcher\Test-Rollback.ps1 -ExeDir <build> [-Steps 7] [-Every 10] [-Course 0A] [-Mode 0|2|3] [-Fast]` runs the same race
(12 scripted pads that really race, `MKW_TEST_DRIVE`; fixed seeds, `MKW_RACE_SEEDS`) twice, with and without rollbacks,
and compares every tick: places, progress, inputs, positions, random numbers.

## 3. What a save has to hold

- **The game's memory** except low memory and the threads' own structs and stacks (doc 29).
- **The random seed counter** in our own code (`s_seedCount`). It is outside the game's memory.
- **The controllers' state**, given back per step: the input manager without the CPU holders, each player's holder, and
  **players 5-12's controller objects**, which are ours and not in the manager. Without them a held button counts as
  newly pressed after going back. (A real rollback would run the controller update again instead.)

- **Which of players 5-12 have finished** (`g_extraPads[].finished`). Found by a full race: 3 of 1,960 rollbacks came out
  wrong, each with a player crossing the line inside it. Fixed, and the race below ran after the fix.

All with 12 scripted human racers, going back 7 steps, wrong guess first, carrying on from the rerun:

| Race | Rollbacks right | Against the same race without rollbacks |
| --- | --- | --- |
| Mushroom Gorge, 26 s, every 10 steps | 160 of 160 | every kart identical |
| Moonview Highway (traffic), 33 s | 200 of 200 | every kart identical |
| Coin Runners (slow save), 25 s | 40 of 40 | every kart identical |
| Balloon Battle, 25 s | 150 of 150 | every kart identical |
| **Luigi Circuit, whole race with finishes, 12,081 ticks** | **1,150 of 1,150** | every kart, place and finish identical |

Every wrong guess was noticed. Each was the same kind of guess (everyone lets go).

What still differs is outside the race. `80864D50` picks which voice line a character says. `8084CCAC` and `8053D844` are not
draws at all: those generators are long gone and their memory was used again (the values are stick positions and a
pointer). The driver animations' draws from the race's second generator (`RI2`) come up to
4 ticks early or late and then agree again. **RI2 also rolls some item box and object animation values** (doc 65), so this one
could matter some day even though no race parted here.

## 4. Speed

`fast` saves and goes back the way real rollback would. At race start all of the game's memory becomes read-only
(`GuestFlat::TrackWrites`); the first write to each 4 KB page keeps a copy and opens it. After that a save copies only
those pages: about 1,800 (7 MB). 12 racers, 12 screens, the user's PC, nothing else running:

| | median | 95% under | longest |
| --- | --- | --- | --- |
| Saving one step (every step, always) | 0.29 ms | 0.94 | 3.5 |
| Going back | 0.34 ms | 0.40 | 0.46 |
| **All of a 7-step rollback** (back, then each step saved and run) | **3.6 ms** | 4.1 | 4.8 |

Running a step again is about 0.3 ms of that (0.75 at the 95% mark). With a second game beside it, Moonview took 5.2 ms
(9.1 at 95%). Not measured: how much of the frame is left with 1 or 2 screens, or a slower PC.

The tracking sees only the translated game's writes. Our own code writes another way: 3 or 4 pages were missed in the first
5 seconds of a race (mostly system data), and one more later in two of the races. The test finds and adds them; real use needs them added up front.

## 5. Sounds and statistics

**Which values of our own a step changes** was measured, not guessed: `MKW_ROLLBACK_TEST=7,10,audit=<file>` compares the
program's whole data section and every tracked page of the game's memory before and after each step, and writes down what
changed in steps, between them, or both. (Names: link the program again with `-Wl,-Map`; the .pdb has no private names.)
Outside caches and drawing that left the race statistics, the cup twist's coins and the driver animations' generator. All
three are in the save now. It sees the data section only, not memory our code allocates.

**Sounds stay in the present** (`race_rollback_sound.part.h`). Before this, every playing sound jumped back 7 frames at every
rollback, the music too: 2,216 jumps in 100 rollbacks. Now:

- The system libraries' memory never goes back: the main program's data, the memory set aside before the game's heaps
  and the sound heap. It has to be one piece. Keeping only a part broke Bluetooth or the voices, and once froze the game,
  probably over the music's disc reads. A race step writes only the sound library's part of it (from the audit).
- The race's objects do go back, and hold sounds by handles and lists. Those links are saved each step and repaired.
- When the rerun starts a sound the undone steps had started (same sound, same actor), it gets that one, already playing.
  What nobody asks for again fades out in 3 frames. A sound that ended by itself meanwhile isn't started over.

| Check | Result |
| --- | --- |
| Whole race, Luigi Circuit, 12,197 ticks | 1,150 of 1,150 (the statistics are part of the comparison); karts identical |
| Its statistics file against the plain race's (1,287 events, 12 racers) | identical but for the clock time in its name |
| Its sounds | 0 went back, 0 broken links; reruns asked for 7,251 starts: 1,741 had it already, 4,513 were refused as they should, 844 new, 824 faded |
| Moonview Highway, Daisy Circuit, Balloon Battle, Coin Runners, about 1,800 ticks each | 140, 140, 140 and 130 rollbacks, all right; karts identical; 0 sounds went back, 0 broken links |
| Time | a whole rollback 4.6 ms median, 5.8 at 95%, longest 11.2; Moonview 5.5, 6.8 and 13.8. All with a second game beside it |

New and faded sounds are expected there: every rollback begins with a wrong guess. With no wrong guess (`same`, 100
rollbacks) nearly all are one sound, 416, an item's own.

**Compared by recording** (Jan 1). `-Sound` in `Test-Rollback.ps1` and `Test-Link.ps1` records what each game mixes (`MKW_RECORD_SOUND`), and
`Launcher/compare-sound.py` lines two recordings up. One race played back twice, 49 s on Luigi Circuit, without rollbacks and with a
real wrong guess and 7 steps back every 10: as loud as the other (0.05 dB apart in all, half of the tenths of a second within 0.5 dB, 95% within
2.3), nothing heard twice within 9 frames, 1 click in both (the race being loaded). A planted click and echo are found.

Not covered: nobody has **listened** to a race as it is played; a sound that a wrong guess stopped starts from its
beginning or not at all; the addresses are the USA version's; effects go back with the race but were not looked at.

## 6. The start, the finish, pausing and the HUD

**Real guesses** (`late`, with `-Fast`). The test now does what an online game would: for the last 7 steps before each rollback
every player's buttons are guessed (what they last pressed), and that is really played, drawn and heard. Then the race goes
back and reruns those steps with the right buttons. A race's buttons are recorded first (`MKW_RACE_RECORD`) and played back
(`MKW_RACE_PLAY`) in both runs: scripted drivers steer by what they see, so they would react to the guess. The race may
differ from the plain one only while a guess plays (6 ticks at most here), never after its correction.

**Where it goes back.** From the countdown until 7 steps after the race has ended for everyone. Not in the flyover: its end
comes from outside the race steps. Not in the results: they add up points and write files.

**The menus and the HUD stay in the present.** Their update runs between steps, and no step writes in their memory (`watch` says
so if one does). Undone, the results page added up the points and wrote the statistics twice. What stays:

- everything `SectionMgr::LoadSection` takes from the scene's heaps;
- our own pieces, made later (`RollbackKeep`, from `LytAlloc` and `TakeArena`). Half undone, a list of animations never ended
  and the game froze;
- the heaps' own books. A coin counter's stack is first made in the middle of a race; with the books undone the heap gave the
  same memory to the next piece, and the game crashed two laps later.

The log says so if a layout piece is left out (`NOT KEPT`), memory is given twice (`GIVEN TWICE`) or a step takes memory from
these heaps (`A STEP TOOK MEMORY`). None of them came up in the last runs.

**The cameras are rerun** after every rerun step but the last (`CameraLink::UpdateAllCameras`; `nocam` leaves them out): they
follow the karts from outside the step, so without it every picture lagged behind.

| Check (12 players, real guesses, a rollback of 7 steps every 10) | Result |
| --- | --- |
| Whole race, Luigi Circuit, countdown to finish | 1,182 rollbacks; differs only while a guess plays; the last tick is the same |
| Its statistics file (1,300 lines) | identical but for the clock time; the race's end and its results written once |
| A pause in the middle (pad 5 presses Start, the menu closes again) | the menu opens and closes, the race goes on as in the plain one |
| Balloon Battle, about 1,150 ticks | differs only while a guess plays |
| Pictures, two sets of 10 steps | first set: 0.4-0.6% of the pixels differ. Second: 1.7-6.3%, most of it one screen where the guess missed a mushroom, the rest item boxes and drivers |
| Time | a whole rollback 5.0 ms median, 8.5 at 95%, longest 28.5, with another game beside it; not timed alone |

Not covered: what the HUD showed because of a wrong guess (a place, a hit, a finish) isn't taken back, it shows the right thing
when it next looks; two PCs; nobody has listened; more than one course and one battle with real guesses.

## 7. What Nintendo's online mode does

Read from the translated game (USA addresses).

| Moment | Nintendo | For us |
| --- | --- | --- |
| Start | `Raceinfo::Update` (8052E66C) holds the countdown until its flag +46 is set. `PacketMgr::UpdateAsRacer` (8064FCC8) sets it once everyone is connected and a start timer has run out; each console takes the smallest timer of all | set the same flag when every PC is ready; rollback begins at the countdown |
| Pause | the online HUD pages have no pause page (`GetPausePageId` is -1; 24 in a normal VS race) | no pausing online |
| Falling behind | `ProcessLagFrames` (80650678): a console more than one frame behind another asks the scene for a catch-up (+9529) and counts 2 frames on | the same, or slow the one ahead a little |
| Finish | `GMDataOnlineVS::CanRaceEnd` (8053A4D4): over when at most one connected racer hasn't finished | end only on steps nobody can undo any more, then results |
| Someone leaves | `SetPlayerDisconnected` (8052F23C) only marks them; the race's own update takes them out | send it as an input of one agreed step, so every PC does it on the same one |

Not read: the end-of-race countdown and waiting pages, and the item messages (their karts are not in step with each other, so
items need agreeing on; ours are, so they don't).

## 8. Two games, one race

`MKW_ROLLBACK_LINK` (`runtime/src/hle/race_link.part.h`, its socket in `net/race_link_socket.cpp`, which speaks to
127.0.0.1, or with `host=` to one PC of the home network) joins two copies of the game. Both run the whole race; each drives its own people's racers and gets the other's
over the connection. Off unless the switch is set.

- **Start.** Each game stops before the first step of the countdown until it hears the other. They compare a checksum of
  the start. Settings, seeds and the cup twist are set by the test, the same on both; the flyover is every game's own.
- **Input delay.** What is pressed counts `delay` steps later, so a fast connection has it there in time.
- **Guessing.** Where it isn't, that racer goes on holding what it held (without its trick press). At most `guess` steps
  past what is known; then the race stands still until the other's inputs come. `guess=0` is input delay alone.
- **Going back.** When the real input is another than the guess, the race goes back to the first wrong step and reruns to
  the present before the next step runs.
- **Settled steps.** A step whose inputs are all known can't change any more. Each game tells the other its checksum, so
  two races that part are noticed at once. The race is over only on a settled step.
- **Lost messages.** Every message repeats all inputs the other hasn't confirmed; nothing waits for a resend.
- **Who is ahead.** Both games see the other late by the time on the way; half the difference of the two is who is really
  ahead. Since Jan 2 the one **behind** runs a step more in some of its frames (section 13); the one ahead stands still for a frame now and then only
  if that isn't enough.

`Launcher\Test-Link.ps1 -ExeDir <build> [-Delay 2] [-Guess 7] [-Lag 60] [-Jitter 10] [-Loss 3]` runs both, each with other
scripted drivers, and compares every settled step: inputs, places, positions, race and statistics checksums.

| 12 players, Dec 31 | Lag one way | Steps compared | Times back | Result |
| --- | --- | --- | --- | --- |
| Luigi Circuit, delay 4, no guessing | none | 1,778 | 0 | the same |
| Luigi Circuit, **countdown to finish** | as 60 to 72 ms, 3% lost | 13,318 | 2,815 and 1,400 | the same, and so are the two statistics files |
| Balloon Battle, guess 10 | 110 to 150 ms, 10% lost | 1,627 | 161 and 146, mostly 6 to 8 steps | the same; waited 11 frames in all |

The whole race ran at three times the speed with a third of the lag. Going back took 1.3 to 2.5 ms in it and 5.5 ms in the battle (median;
longest 7.9), with both games on this PC. A message is 250 to 450 bytes, 60 a second. Places, positions, inputs and checksums are
compared; drawing and sound are not.

**It crashed once**, both games, as the leader began the last lap. The music player (outside the sound heap) has two handles
and a note of which is in use, all written between steps; going back undid the note and not the handles, and the last lap's
music found none free. It stays in the present now, and so does each kart's "last lap announced" (`KeepSoundBooks`). The
one-PC test of section 6 could have met this too and happened not to.

The first version stood still for good at step 0 with `guess=0`: each game waited for the other's first inputs before
sending its own. Inputs now go out before a game decides to wait.

### Each game shows its own six players

`own=1` (`Test-Link.ps1 -Own`). The picture is laid out as for two TVs, six screens each, and each game draws and shows
only its half in its one window (`EightViewLinkedHalf`, aurora's `AuroraSetShownCanvasHalf`). The other half's models,
effects and names aren't drawn and its karts' sounds aren't played as a player's. Six a side here; other numbers below.

All 12 cameras still run in both games, because the race reads them:

- A driver near any camera throws from its hands. Distances only, so the same in both.
- **Coin Runners moves a coin group only while none of the first 4 screens shows it.** That test uses each screen's shape,
  so it followed the window, and a 4:3 window could have moved other coins than a 16:9 one. In linked games the test is
  done as for 16:9 (`LinkedCameraShapes`); it takes in about twice the view, so nothing seen is missed.
- The same test also differed between two windows of the same shape: a rerun left it out between steps, and the cameras
  went on gliding while the race stood still for the other game. Both are put right (`BetweenSteps`,
  `EightViewLinkStands`). The checksum now includes which coin groups each of those screens shows; without that the
  difference didn't show until a coin happened to move.

| 12 players, own screens, Dec 31 | Steps compared | Result |
| --- | --- | --- |
| Luigi Circuit, **countdown to finish**, game 2 at 4:3 | 11,880 | the same |
| Coin Runners | 1,927 | the same |
| Coin Runners, game 2 at 4:3 | 2,049 | the same |
| Coin Runners, game 2's window changing shape every second | 1,964 | the same |

**It crashed**, a few seconds into the race, in the glow around bright things. The game lends out work textures from a list
of 128 pieces; the list's two ends stay in the present and the pieces went back, so pieces were lost until none was left.
With all 12 screens drawn the list ends every frame in the same order, which hid it. The pieces stay in the present now
(`KeepWorkTextures`).

**Screens went black** in one run after game 2's window changed shape. The game lays its screens out once, at that moment, and
going back past it put the old layout back for good. Each saved step now knows the shape it had, and the screens are laid out
again when it was another (`MkwScreenShapes`). The comparison can't see this, only the pictures: `-Shape1 960x720,1280x720`
changes the shape every second to meet it.

**Not covered.** Both games run on the same PC from the same build. What skipping half the
screens saves hasn't been timed.
One side pausing leaves the other waiting (quitting: below). Nobody has played or listened.

### The games agree on the race

`agree=1` (`Test-Link.ps1 -Agree`). Each game has its own six people in its own menus. When they are ready to race, the game
sends an offer and waits for the other's; then both set up the same race and start (`menu_front_end_link.part.h`,
`race_link_plan.h`).

- **Game 1 decides** the mode, class, CPUs, items, twist and number of races, and the seeds. Everyone votes for the course.
- **Each game decides** its own players' characters, vehicles, drifts, teams and names.
- **Seats.** Game 1's people race from seats 1-6 and game 2's from 7-12, in both games. Game 2's people take their
  controllers along with the same seat trade the Join page uses. Back on the page everyone has their old seat again.
- **The other game's controllers** count as connected, so nobody is asked to reconnect one and no CPU takes over.
- **Games that differ don't race.** The build, race version, region and mod names must be the same. The page
  says so.
- **Lost offers** are sent again every frame until the other game is in the race.
- **Names.** The other game's names show over the karts and aren't saved here. Each game rates its own six only: with an
  Alex on both sides, each used to give its own Alex the other's race as well.

In the test game 2 has another mode, course, class, CPUs, items and twist, other people with other karts, and no seeds from
the test.

| 12 players, six in each game's menus, Dec 31 | Steps compared | Result |
| --- | --- | --- |
| Luigi Circuit, **countdown to finish**, then back to each game's own page | 12,384 | the same |
| Coin Runners, Miis picked in both games | 3,214 | the same |
| Luigi Circuit, **countdown to finish**, Miis picked in both games | 13,085 | the same |
| Luigi Circuit, **countdown to finish**, each game rates its own six | 12,279 | the same |
| Game 2 has a mod game 1 hasn't (`-Differ`) | - | neither starts |

**The games parted at the finish**, in three of the first four whole races. Everyone past the line is driven by the CPU, whose controls
lie in the system memory that stays in the present. When a finish was guessed and then taken back, they kept their "gas on",
and the real finish began with it. They go back with the race now (`PresentRanges`). The races before had the same fault and
happened not to show it. In the next whole race it came up seven times and both games stayed the same.

**A false alarm:** the statistics' checksum held the address of the last item that touched each racer. Miis picked in one
game move things in memory, so it differed with everything else the same. It leaves the address out now.

**Left out so far.** A Mii races as its weight class's stand-in (Baby Mario, Mario or Wario), in both games: its face would have to
be sent too.

### A whole cup between the two games

`Test-Link.ps1 -Agree -Races 3`: cups of two races, through both games' pages to the first race of cup 2.

- **The night's table** has all twelve in both games, under the race's numbers (game 2's people are P7-P12 there) and with
  the names they have at home. Every offer says who sits where by that game's own list, so they keep their points from race to
  race, also if they change seats.
- **The cup is game 1's**: its number, races done, rules and twist (`cup_score.h` `Follow`). Both games write the
  grid and the totals of the race to come from it.
- **Game 1's leader guides the night**, as player 1 does in one game: only they change the rules and end a cup or
  the night. In game 2 Change rules says "Game 1 sets the rules.", and there is no End button.
  What they end ends in game 2 too, as soon as it is on a page.
- **No sudden death**: a night that ends level is a tie. Its racers could all sit at one of the two games.
- **Each game's pages go at their own pace** and meet before every race. The one that is ready says "Waiting for the other
  game." Its leader's B goes back to Join. That counts only once the other game knows, for it may have started in the meantime;
  then this one starts too (`race_link_meeting.h`; its unit test plays 15,000 races over a line that loses up to 60% and
  reorders the rest, with people going back and forth).

**A crash as the second race closed.** The sound library keeps a list of who to tell when sound memory goes. It runs through
the memory that stays in the present, but one link of it, the holder of a loaded bank at `809BDC78`, is among the game's own
variables and went back with the race. The list was then broken, and the next clean-up followed it to address 0. The holder stays
in the present now, and the list is walked as a race starts and ends ("NOT KEPT" in the log).

**The ceremony after a cup runs as a race** in the game, and the two games tried to play it in step: the one that left it first
kept the other waiting for good. Each game has its own now.

| 12 players, six in each game's menus, Dec 31 | Result |
| --- | --- |
| Three whole races on Luigi Circuit over two cups, 20 ms lag, 4% of messages lost, run twice | all 41,279 and 39,856 settled steps the same; every place, point, coin and total equal in both games |
| Game 2 takes its "ready" back while it waits, goes to Join and comes again | race 2 agreed and ran |

Everyone votes for Luigi Circuit in this test: on another course a scripted driver never finished its race. The scripted drivers also let go of the gas
for the ceremony now: a held A hid the press that leaves it.

### All twelve vote

Jan 1. The two games meet earlier now: once both have picked, not as the race starts. From there to the race the pages are
**shared**: a new cup's twist, then Courses (or the arenas) with all twelve on it. The other game's six are see-through, as
the other TV's are, and they move and vote as they do at home.

- **Game 1 draws, for both.** Game 2 never decides from what it sees itself, so a vote taken back at the last moment can't give
  two courses: the draw says who had voted for what, and that counts. Both play the same light from it.
- **Each game says all the time** where its six are (`RaceLinkVotes`); the newest word counts, so a lost one doesn't matter.
  Game 1 goes on saying the draw until both are in the race.
- **In order and Random** (Courses row): no page; game 2 gets the course from game 1.
- **Either leader's B** goes back, to Join or the picks. That calls the meeting off: the other game waits on Courses with its own
  votes kept, and the two meet again. It is told as leaving the race is, so if the race had started after all, CPUs drive for them.
- **The countdown** for the last few runs in each game and takes votes only for its own people.
- **One game goes while everyone votes**: the other one goes on alone, its votes kept.
- **The night's end and a cup ended early** reach game 2 by themselves (`RaceLinkEnd`), with who was still in at game 1, so
  both name the same winner.

**Found by the test:** with In order game 1 left for the race before it had told game 2 the course, and game 2 waited for good. It
is told as soon as it is known now.

| 12 players, six in each game's menus, 20 ms lag, 4% of messages lost, Jan 1 | Result |
| --- | --- |
| Twelve votes for twelve courses, one in each game taken back and cast again | the same votes, draw and light in both; the race starts the same |
| The arenas (Coin Runners), game 2 set to VS at home | the same |
| In order, 20% of messages lost | the same course, no vote |
| Three whole races over two cups; game 2 takes its "ready" back once, and its leader leaves Courses once during the vote | all 39,298 settled steps the same; same places, points and totals |
| A cup, then game 1 ends the night | game 2 shows the night's end too, with the same winner |
| One game closed during the vote (game 1, game 2) | the other one votes and races on alone, its votes kept |
| Game 2 frozen for 20 s in a race | both race on, meet again (the cup started over then; since Jan 2 it goes on) |

**Not tested**: people voting by hand, the countdown between two games, a controller lost during the vote, a cup ended early, and
the pages on two TVs (each linked game shows its people on one).

### One of the two games goes

`Test-Link.ps1 -Agree -Leave kill|close|freeze|quit|menu -Leaver 1|2`. Every 8 frames, paused or not, each game says it is
there (`LinkNote`). The other one has gone when it says goodbye (the window was closed), says that its people quit the race, or
says nothing for 10 seconds (30 while it loads the course).

- **In a race** the one that stays takes the race over from the step it is at: no more waiting or going back, and **CPUs drive
  the other six to the finish**. They are handed over as the game itself does with whoever crosses the line
  (`EightViewCpuTakes`: the AI's holder, then USA `805898EC`). Their places count for that race. What was still guessed for
  them stays: nobody is left to compare with.
- **After it** the six go on alone: their own votes, twist and rules, with the cup's points as they are. The others stay in
  the night's table as people who have left do.
- **If it comes back** the two meet before the next race and **the cup goes on** (user, Jan 2: "Keep the cup going"). The game
  whose night got further (more cups won, then more races of the cup; level: game 1) hands the whole night over: the table with
  everyone's points and coins, cups won, rules, twist, last race's places. The other one takes it in place of its own, so races it drove alone
  meanwhile don't count. That holds for a game started again, one that froze, and one that lost the line.
  A game started again counts on from the other's races (`race_link_meeting.h` `Forget`, `fresh`), and a guest without a name is known
  by their seat. The rule is `race_link_night.h` `Next`; the night travels as `LinkNight` messages, and one that is cut short or has a value out of
  bounds isn't taken.
- **Pausing stays possible**, unlike online at Nintendo's (section 7): these are two rooms of one party. The other game
  stands still meanwhile, and so it does for a lost controller. Quit in the pause menu leaves only that race, for that game.
- On screen: "Waiting for the other game." once a race has stood still for a second, "The other game has left. CPUs drive for
  them." for six seconds, and "The other game has left." in the menus' band.

**The race after that parted** at the step the first person crossed the line (found Jan 2). Every CPU driver keeps its
last input from race to race (`AIControllerHolder`, 384 bytes each in the input manager), and a kart handed to it drives on with
that for one step. The game that had stayed open had race 1's input there, the one started again had none. Both clear it as a linked race
starts now (`LinkForgetCpuInputs`).

Players 5-12 first stood still after the hand-over. They had been given the way of a player who never had a controller, which
only starts a kart's AI at the start of a race.

| One game goes, 12 players, Luigi Circuit, 20 ms lag, 4% of messages lost, Jan 1 | The other one |
| --- | --- |
| Killed mid-race (game 1, game 2) | waits 10 s, CPUs finish for the six, the night goes on alone |
| Window closed mid-race (game 1, game 2) | the same, at once (game 2's run was before the goodbye worked: 10 s) |
| Quit from the race (game 1) | the same; game 1 is back in its menus |
| Frozen for 20 s mid-race (game 2; again Jan 2) | both race on without each other, meet again, and go on with game 1's cup; all 12,852 steps of the next race the same |
| Closed in the menus after a race (game 1, game 2) | goes on alone |
| Killed mid-race and started again 15 s later (`-Leave return`, game 1, game 2; Jan 2) | CPUs finish for the other home; the two meet before the next race, the cup goes on with the same points in both, and that race stays the same to its end (13,192 and 12,260 steps), with the same totals and cup winner |

Seen on the way: with CPUs in all of a cup's top three places, the ceremony's trophy looks for an effect that isn't there. The
game logs it and goes on (backlog 4o39; not the link's).

### Ready for two PCs

Jan 1, tried on one PC only.

- **`host=<address>`** is the other PC's. Only home network addresses are taken, and only that address and port are listened
  to. Windows asks about its firewall the first time a program does this; every test copy is a new program to it.
- **The same build and files.** The offer now also holds a checksum of every course, arena and shared race file as the mods leave
  them (103 files, 0.2 to 1.5 s on its own thread, `race_link_files.cpp`). Where they differ nobody races, the page says "The other
  game has other course files.", and both logs list every file's checksum. A playtest build is told by its program's checksum, no
  longer by the file's time, which a copy can change.
- **Where two races part.** At the first step that differs each game writes what its last 20 steps were made of
  (`parted-race<n>-step<n>.txt` beside the log), and they tell each other their checksums by part: the log names the step and which
  racers, or the random generator, differ.
- **Another processor.** The game's own floats are exact on any (`ppc_isa_float.h`). What isn't the same everywhere: the
  approximate square root and reciprocal instructions (74 in the program, all in drawing, menus, settings files and
  encryption), and the tangent our camera angles are worked out with. Cameras decide who throws from the hand and
  which coins move, so linked games round those angles to 1/4096 of a degree. `bend=1` sets one game's off by the last bit.

| 12 players, six in each game's menus, game 2's angles bent, Jan 1 | Times back | A whole rollback | Result |
| --- | --- | --- | --- |
| Luigi Circuit, **countdown to finish at normal speed**, 45 to 60 ms one way, 2% lost | 2,104 and 3,199, 1 to 3 steps | 1.0 and 1.5 ms median, longest 3.8 | all 12,148 steps the same |
| The first 2,548 steps, 130 to 150 ms one way, 5% lost | 672 and 553, mostly 6 | 4.4 and 4.2 ms median, longest 6.8 | the same; stood still for 61 and 97 frames |
| Game 2's race changed on purpose at step 400 | - | - | both say step 400, the random generator |
| Game 2 has one more course file | - | - | neither starts |

The times are with both games on this PC, each drawing its own six screens. Whether a frame was late because of one wasn't measured.

**With two PCs:** copy one build folder to both, then `Test-Link.ps1 -ExeDir <it> -Own -Agree -PeerHost <the other's address>
-Side 0` on one and `-Side 1` on the other. Put both side0.* and side1.* in one folder and run `Test-Link.ps1 -ExeDir x -Agree
-Compare -OutDir <folder>`.

### Any number of players

Jan 1. One to eight people in each game and twelve together at most; the rest are CPUs, or nobody, as game 1's rules say. Game 1's
people take the first seats and game 2's the ones after them. Each game's picture is the one its own TV would have: 5 and 4 is
five screens and a TV camera on one, a four-way split on the other.

- **Too many** (7 and 7): neither starts, and both pages say "At most twelve players in both games." More than eight in one
  game: "At most eight players here."
- **One person is enough** to start a linked game. Alone again after the other game left, the rule is two, as ever.
- **Teams** take six at most, and with no CPUs neither may be empty; people change over from the last seat on.
- **Somebody leaves** while their game waits: the offer is taken back and made anew. During the vote: the two games meet again
  without them.

**Found by the tests:**

- **Other CPU racers** in each game (1 and 8). When a player has a CPU's character the game gives the CPU another one at random,
  from those the save has unlocked. Linked games swap in a fixed order.
- **Coin Runners parted with 2 and 5.** The spare screen's TV camera picked its racer by what its director had seen, which going
  back doesn't undo, and what a screen shows decides which coins may move. In linked games it takes turns by the race's clock.
- **A game with one person counted two** for the next race, and its Go button looked switched off.

| 20 ms lag or so, 4% of messages lost, Jan 1 | Steps compared | Result |
| --- | --- | --- |
| VS: 1 and 1, 3 and 3, 5 and 4, 8 and 2 | 906 to 1,927 each | the same |
| Team VS: 1 and 8 | 1,118 | the same |
| Coin Runners: 2 and 1, 3 and 1, 2 and 5, 5 and 5, 6 and 6 | 1,195 to 2,237 each | the same |
| 5 and 3, three whole races over two cups, with the vote | 39,409 | the same; same places, points and totals |
| 1 and 6, a cup, then game 1 ends the night | 24,397 | the same; the night ends in both |
| 5 and 3, two of game 1's leave: one while it waits, one during the vote | 1,264 | agreed again each time, and the race is the same |
| 4 and 2, game 2 killed mid-race | - | CPUs finish for the two, the night goes on alone |
| 7 and 7 | - | neither starts |

**Not tested**: no CPUs with fewer than twelve, Balloon Battle, team cups with uneven groups, and people leaving in game 2.

### Two homes

Jan 1, tried on one PC only. No server and no code to trade yet: both PCs are on one private network over the internet
(Tailscale, or another of its kind), which also keeps strangers out and the traffic encrypted. `Launcher/online/Play-Online.cmd` beside
`WiiCompiled.exe` on both PCs asks: host (shows this PC's address, if Tailscale is there) or join (asks for the host's).

- **`host=any`**: this game waits to be called. It takes the first one that calls from a home or private address with a message of
  ours, and only that one until it has gone. The other game alone needs an address. Nobody outside such networks is ever spoken to
  or listened to (`race_link_line.h`, with its unit test).
- **`delay=auto`**: both games measure how long messages take (`LinkNote`'s clocks) and set their own delay before each
  race: 1 to 3 steps, by the way one way; guessing covers the rest, 7 to 12 steps.
- The menus say "The other game is here." for a few seconds as it comes.
- What the other game says about its rules is cut to what there is, so a broken message can't ask for a course that isn't there.

| `Test-Link.ps1 -Own -Agree -Call`, Jan 1 | Delay, guessing | Result |
| --- | --- | --- |
| 5 and 4 players, 60 ms one way as measured, 2% lost | 3, 7 | 1,624 steps the same; 1 or 2 steps back |
| 5 and 4, 151 ms one way, 5% lost | 3, 9 | 1,419 steps the same; 4 to 9 steps back; stood still 3 and 11 frames |
| 3 and 3, game 2 frozen for 20 s mid-race | | both go on alone, find each other again and race |

**Both need the very same build**, as before (the program's checksum): one build folder copied to both PCs. Whether two people's own builds come
out the same wasn't looked at; if not, online needs another way to tell that two games are alike.

**Not tested:** two real PCs, a real private network, Windows' firewall question, the start script with a game.

## 9. Next, in this order

1. **Two PCs.** The same test between this PC and Mark (away until about January); section 8 says how. If two PCs don't agree, nothing after
   this works. The Mac (doc 126) would be a harder second case: another processor.
2. **Play it and listen**: one person on each side, with rollbacks happening.
3. Two homes over a private network (section 8), then without one: a short code and a small server that introduces the two games. And more
   than two games.
4. **A USA game with a European one** (user's question, Jan 1; needs a European disc). First test: record a 12-player race on
   one, play the same inputs into the other, and compare. Then: the 15 USA addresses in `race_rollback.part.h` through the
   region table (both switches are off on other discs until then), a checksum that leaves out what differs by version, the
   course, kart and item files compared, and both at 60 Hz.

## 10. The main menu and Online (Jan 1, 2027)

The user: "bring back the base game main menu repurposing it". Merged Jan 1 (60c5ba1b).

- **After the title** the game's own main menu (section 0x41), without the license select. `title_hand_off.cpp` `TakeLicense` does what the
  license button does (`ResetLicenseParams`, the license number, its Mii into SectionParams +568): without the Mii, Single Player's
  pick pages read address 0. A save without a license gets the game's license page from Single Player. B goes to the title.
- **The buttons** (`eight_view/main_menu_ours.part.h`): Single Player is the game's; Multiplayer is one button to Join; Online turns the page
  into Host and Join; the Mario Kart Channel is the game's. Join's B goes back here when nobody else is in.
- **Host** opens the link at once (port 47110) and Join's line shows this PC's code. **Join** asks for one
  (`menu_front_end_address.part.h`): pad, keyboard, Ctrl+V, and the last five reached with who was there (`online.txt` beside
  the rules file, as addresses). Only home and private addresses.
- **Join codes** (`race_link_address.h`): five letters and digits (no I, O, 0, 1) that are the address itself written shorter, so there
  is no server to ask and a PC keeps its code as long as Tailscale keeps its address. Tailscale's range (100.64.0.0/10) and
  192.168.0.0/16 have one; other home ranges show the address, which Join takes too. Times 7: six slips of the finger in seven are
  no code at all. Every address we call begins with a 1 and no code does, so Join knows which one is being typed.
- **The connection check** (Join's line; `LinkHint`, `CallSays`, `LineSays`): no network here; Tailscale off here (a Tailscale code, and no
  such address of our own); the PC is there but no game waits on it (only where the network tells: Windows usually keeps quiet);
  a home code from another home; else, after 6 seconds, what it may be, in turn every 8: not on Host, Tailscale off there, its
  firewall. Once connected: another version, other mods or other course files at once (`LinkCompare`, each offer has the game's name from
  the menus on), else Good (the slowest twentieth within 50 ms one way), OK (100), Slow, Uneven (now and then Slow), or the messages
  lost (5% or more of the last 64 notes, by their numbers) with the round trip.
- **Tests**: `MKW_TEST_ONLINE=x` keeps Host and every call on this PC (also `lag=`, `jitter=`, `loss=`, `show=<address>`, `other=1`: another version);
  `mkw_race_link_address_tests`. Two games called each other through the pages and raced 1,200 steps in step (42 ms one way).
- **Not tested**: two PCs, a keyboard and mouse on the address page, the main menu on a second TV.

### Nintendo's online flow, and ours after it

Read from the page lists of sections 0x55-0x60 and the game's messages (4000-4375), not seen running: it needs a server.

| Nintendo | Words on screen | Ours today | To do |
|---|---|---|---|
| Connect, then Worldwide / Regional / Friends | "Connecting to Nintendo WFC..." | Host / Join | nothing |
| Friends: create a room, or the roster | "See what your friends are doing." | addresses reached before | the roster could show who is hosting now |
| Character, vehicle, drift: **before** the search | | the same: each home picks on its own, connected or not | nothing |
| The globe, turning to each one found | "Waiting for friends..." / "Joining a friend...", "Your opponents have been chosen!" | the globe page, built | nothing |
| Everyone's Mii and VR (section 0x58 starts here) | "{} VR" | the players page: names and VR, built | Mii faces |
| Course vote, then everyone's votes and the roulette | "Vote for the next course?", "Waiting for everyone's vote..." | the same, built | nothing |
| | "Preparing the race..." | black | the words |
| Results, then the players page again with the new VR | | our results, then the players page, built | nothing |
| The other side gone | "You were disconnected from the other players." | our words | the game's |

**The globe** (`kScreenGlobe`, `menu_front_end_link.part.h` `GlobeStep`) takes the place of whatever page was up once this game is
ready and has waited half a second for the other one, also between races. Its band has the address, "Calling ...", the round trip, or
why there is no race; the leader's B takes this game back to Join. **The players** (`kScreenHomes`, `ToHomes`) come as soon as both
are ready, before the twist and Courses of every race, for 4 seconds. VR goes over with the seats (`RaceLinkSeat::vr`), -1 a guest.

The globe is the game's own (`front_end_globe.cpp`): `contents/globe.arc`'s model, flattened once into a 2048 x 1024 map on a thread of
ours (about 0.1 s) and turned on a ball 30 times a second (3-4 ms a picture on that thread, only while shown), over the stars of
`Scene/Model/Earth.szs`. The game's GlobeScene isn't used: our section has neither its scene nor its memory. The space is cut out
along the two bands by their own curve pictures (`Space`, `kCurveTop` ...).

**The plates** are Nintendo's members' page (`common_w100_earth_mii_point_wifi`, twelve, left and right in turn): face, name, the VR in orange
with its yellow "VR", the gold frame on those at home. Ours: the P-number beside the name, and "Guest".

**The votes** (every vote page, linked or not) are the game's vote plate (`common_w058_vote`, `.vplate`): left and right in turn, grey,
the course in pale yellow (`KartVote`), the roulette's light the gold frame alone, a face 1.2 times as big for who is at home. Ours: the
P-number and name (Nintendo's plate has neither: a face and the course), a dim plate until they vote, plates as tall as the players
leave room for, and the cards of 2 to 4 players in the same grey.

**Numbers.** Nintendo's players' page and the tag over a kart online have each player's Mii and name (message 9501) and no number, two at
one console too; someone without a VR has "Guest" (9703) there. Read in the code, not seen running; its results page not looked at.
Ours (the user, Jan 1, 2027): each game numbers its own people from P1, in the colours they have on its Join page, all the way
through; the other home's have a name and face, no number, and the quiet grey: the players' page, the votes (on a course, a small
face for the tab), the race (the plain balloon, no cone on the map), the cup tables, the results
list and the podium (`Retint`, `GreyedBack`). `SeatNumber` by the seat, `TableNumber` for
the tables, whose ports stay the race's. Logs and the results file keep the race's numbers, the same in both games.

Open: on an ultrawide window the game's own main menu has a 16:9 backdrop with black at both sides.

### Joining without Tailscale (looked into Jan 1, 2027, nothing built)

Both games must be told each other's outside address, and some pairs of routers let nothing through directly, so it takes (a) a small
meeting point both can reach, (b) UDP hole punching from our own socket, (c) a relay for the pairs that fail. Published direct rates run from
about 70% (a libp2p study) to over 90% (Tailscale's and iroh's own figures).

- **Ours**: a code room on a free web host (Cloudflare Workers: 100,000 requests a day), a public STUN server, Cloudflare's TURN as the relay
  (1,000 GB a month free, then $0.05 a GB). No account for players. The socket, the messages and the codes stay; codes would be
  rooms that end, no longer addresses. Needs an account of the user's, and the relay's secret stays on the server.
- **Epic Online Services**: punching and relay done by Epic, free, players need no Epic account (device id). Closed library in an
  open project; its terms for a mod of somebody else's game would have to be read first.
- **iroh**: the same as a library; its free relays are for testing, a relay of ours or a paid plan for real use; written in Rust.

Then `PrivateAddress` no longer protects the port: only an address the meeting point named may be heard, and both prove the room's secret.

After 3 minutes without an answer Nintendo's pages give up (10,800 frames, `SELECTStageMgr::AfterControlUpdate`).

## 11. How it feels: the delay in the race, and karts that ease over (Jan 1, 2027)

**The button delay follows the line during the race** (`Pace`, `race_link_line.h`). Until now it was set as the race began and
stayed. Up by one step after a second in which the line wants more, down by one after ten in which it wants less, and never down
in the middle of a press. Each game changes its own: an input says which step it is for, so the other needn't know. At most 3 steps
(50 ms) up to about 117 ms one way, as before; from there a fourth and a fifth (83 ms).

**How far going back moves the others' karts** was measured (`LinkJumps`, in every linked race's log). Luigi Circuit, 11
scripted drivers, 2% of messages lost, 2,400 steps; the kart's speed is about 80 a step:

| One way | Delay | Half of the corrections under | 90% | 99%, game 1 and 2 |
| --- | --- | --- | --- | --- |
| 60 ms | 3 | 0.0 | 0.1 | 7.7 and 14.2 |
| 150 ms | 3 | 0.0 | 2.1 | 28.5 and 34.1 |
| 150 ms | 5 | 0.0 | 1.0 | 19.5 and 26.1 |

So most can't be seen, and about one in a hundred is a twitch. People steer more suddenly than the scripted drivers do.

**Those ease over** (`race_link_ease.h`). A kart that is put right stays where it was seen and goes over to its true place by a
fifth of what is left each step, about ten steps in all. More than 400 (put back on the course) or 60 degrees (a spin) is shown
at once. Drawing only: while a screen's view of the models is worked out, the matrices of that kart's models (body, wheels,
driver, shadows) are moved and put straight back (`link_ease.part.h`), because driver animation and hands belong to the race (doc 65).
Only the other game's karts: one's own camera follows the true place.

`-Ease test` draws the other game's karts 150 above the road: body, wheels and driver go up together, the shadow stays on the road. Name tags,
held items and effects don't move along.

| With both, real speed, Jan 1 | Steps compared | Times back | Result |
| --- | --- | --- | --- |
| 6 and 5, 75 to 90 ms one way, 2% lost | 2,548 | 562 and 540, 2 to 5 steps | the same; every correction eased, none shown at once (the largest was 47) |
| Coin Runners, 5 and 5, 20 ms, then 150 ms for 15 s, 2% lost | 1,928 | 138 and 75 | the same; the delay went up with the line |
| 6 and 5, 15 ms, then 150 ms for 15 s, 1% lost (before the easing was built) | 2,550 | 252 and 251 | the same; 5 steps of delay 5 s later, back down from 26 s on |

Moving the matrices took 8 us a screen. **Not tested:** how it feels to play (nobody has), real connections, real drivers' steering.

## 12. Every course and arena (Jan 1, 2027)

`Launcher/Test-LinkCourses.ps1` runs two linked games on each course or arena in turn: three people a side and six CPUs, three times the
speed, 2 steps of delay, a line with lag, jitter and 3% lost. About a minute each. New seeds every time.

| | Before | After the fixes below |
| --- | --- | --- |
| 32 courses, 4,500 to 4,680 steps each, back 400 to 970 times | 32 the same | 4 run again, the same |
| Balloon Battle, 10 arenas | the races the same; the statistics differed in 4, then in 7 | 10 the same |
| Coin Runners, 10 arenas | the races parted in 3, then in 3 again | 10 the same; 7 more runs the same |

(Before: two rounds. After: about 4,200 steps each, back 220 to 810 times, a whole rollback 3.1 to 3.9 ms at the median and 10.7 at the longest.)

- **Coin Runners draws from the wrong generator.** The race has two: Raceinfo +4, which the racing uses and the checksum holds, and +8,
  for looks. Effects draw from +8. `CoinMgr::Update` (USA 0x80874C3C) picks
  the coin group that moves, and its new place, from +8 too. So the two games had the coins some steps apart or in other places,
  and the CPUs went after them. For a linked game's call the generator now stands at a number made of the +4 one and the race's clock.
  About 59 functions read +8; the coins are the only ones found that change a race.
- **View areas by turns.** `ClipInfoMgr::Update` looks up an object's view area for an eighth of the objects a frame, by a frame
  counter that isn't the race's (USA 0x809BF0C4). What a screen hides decides which coins may move. Linked games use the race's clock.
  This was fixed first and wasn't enough: 3 of 10 still parted.
- **A battle hit's statistics kept a leftover register** (r6) as its number. Nothing read it. It is 0 now. This one is for every race.

`-Deep` puts the cameras, the coin manager and the statistics in the trace, so the first difference says where to look. The coin objects
themselves are left out: words 68 to 80 of a group just switched on hold leftovers until it is set up (looked like a parting in
2 of 10; everything else was the same at every step).

The nightly checks run one linked race and one linked battle (`LINKRACE`, `LINKBATTLE` in `Overnight-Check.ps1`) on another course and
arena every night, so each course comes by in 32 nights. `LINKBACK` kills one of the two in a race, starts it again and has them
finish the cup (game 1 one night, game 2 the next); every third night their first race is made another one instead (section 13).

`MKW_TEST_DRIVE=<seed>,<players>,rough` (`-Rough`) has every driver throw the stick over, let go, hop, brake or lift several times a
second, as no CPU would. Jan 2, three courses and two arenas, 33 ms of lag, 3% lost:

| | Calm drivers, 3 courses | Swerving, 3 courses and 2 arenas |
| --- | --- | --- |
| The same at every step | 3 of 3 | 5 of 5, and 2 run again |
| Times back in 4,200 steps | 570 to 750 | 980 to 1,180 |
| A correction moved their karts by, at 90% | 2 to 8 | 8 to 18 |
| The same at 99% | 31 to 46 | 31 to 51 |
| Jumps of more than 10 left on the screen, both games together | 4 | 1 |

(Single waits of 20 to 61 frames in those five were this PC deleting folders at the time; 3 at most in the two run again.)

A race that parts is run once more by `Test-LinkCourses.ps1` with the same seeds (`seeds=` in `MKW_RACE_LINK`) and `-Deep`, and
`Compare-LinkTrace.py` names what differed first.

Each session's `online-report.txt`, beside the console log, has everything the link said with the time: no addresses, no names.

**Not tested:** two PCs; real drivers; the whole of a cup on each.

## 13. What Slippi has and we hadn't (Jan 2, 2027)

Slippi is the rollback of Super Smash Bros. Melee (`project-slippi/Ishiiruka`, `EXI_DeviceSlippi.cpp`, `SlippiNetplay.cpp`). Read, not copied.

| | Slippi | Here |
| --- | --- | --- |
| The games no longer match | both start the match again from the last lives, damage and time they agree on | **below** |
| One PC falls behind | runs up to 1% faster and a few frames twice, the other up to 0.5% slower; stands still only when far ahead | **below**, as Nintendo's `ProcessLagFrames` does (section 7) |
| A bad connection or a slow PC | says so; a ranked match can be ended | **says so**; the people decide |
| Most steps guessed | 7 | 7 to 12, by the line |
| Input delay | set by the player | by the line, in the race too |
| PCs | up to 4 | 2 |

**After a mismatch the race never ended.** The other home's people steer by what they see, which is another race by then: in this game
their karts drove into walls and never finished, and the race waits for everyone. 30,000 steps (over 8 minutes) and still going in both games.
Two seconds after the first difference (time to compare what differs) each game now goes on by itself: CPUs drive the other
home's karts to the finish, as when it has left. At the next meeting the two nights are made one again as in
section 8 ("If it comes back"): level, so **game 1's result counts**. Until then game 2's tables show its own race. A game can't take over the other's race
midway: the same things lie at other addresses in the two games' memory.

If one game finishes a race that is another's without either noticing, the one left waiting goes on after two seconds too (`LinkNote::doneRace`; not tested).

**Keeping up** (`ExtraEvery`, `HoldsBack` in `race_link_line.h`). A race step costs 0.3 ms, a picture far more. So a PC that can't draw 60 a
second runs two steps in some frames: every 12th when it is 0.75 steps behind, every 4th from 1.5, every one from 2.5. The one ahead
only waits from 3 steps on. It needs a button delay of at least one step, which there always is online.

**Messages**, at the bottom while people drive, each once a race: "The two games no longer match. CPUs drive for the other side, and game 1's result counts.",
"The connection is slow." (3 s of a slow, uneven or losing line), "The other PC is running slowly." and "This PC is running slowly." (5 s more than 3 steps apart).

| Two games on this PC, 4 and 3 players, Jan 2 | Result |
| --- | --- |
| Game 2's first race of two changed on purpose at step 1500 (`Test-Link.ps1 -Leave part`), before | both still in the race after 30,000 steps |
| The same, now | both finish it alone, go on with game 1's points, the second race the same in both, the same cup winner |
| Game 2 draws a picture every 20 ms (50 a second), before | game 1 stood still in 309 of the first 1,200 steps' frames, and 38 more to let it catch up |
| The same, now | 0 and 0; game 2 ran 247 extra steps |
| Every 28 ms (36 a second) | game 1 stood still for 1 frame |
| Every 45 ms (22 a second) | 452 frames: two steps a picture can't make that up; both say so |
| About 50 ms one way, 2% lost | no waiting; 4 extra steps |
| About 160 ms one way | 1 and 9 frames; "The connection is slow." in both |

In every test but the one changed on purpose all steps were the same in both games.
**Not tested:** two real PCs, a real slow PC (the test only makes its frames longer), people looking at it.
