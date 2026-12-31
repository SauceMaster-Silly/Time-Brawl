# Time Brawl

A time-travel beat 'em up for the CHGame, inspired by Turtles in Time.
The Time Goons are jumping through history. You chase them through
each era, then into a time portal to the next one, until you meet whoever
is behind it all.

Game design by SauceMaster-Silly: the heroes, their moves, the stages, the
enemies and the story. Built with Claude.

![gameplay](TimeBrawl/docs/gameplay.gif)

**Version 1.0.1** has four heroes (Riven, Vance, Patch and Pip) and four stages:

| Stage | Era | Boss | Ends with |
|---|---|---|---|
| 1 | 2026 A.D., the city (cars drive by behind the street) | a giant goon | a time portal |
| 2 | 65,000,000 B.C. (pterodactyls) | a giant caveman | the red diamond |
| 3 | 1720 A.D., a pirate ship (dolphins leap beside it) | the captain, with cannons | the yellow orb |
| 4 | 1350 A.D., the castle | the king, then the cloaked figure | its portal |

Each stage has three waves of enemies and a boss. Play alone, or with up to
four over LoRa radio (see [Multiplayer](#multiplayer)).

## Playing it

**[`TimeBrawl/TimeBrawl.chgame`](TimeBrawl/TimeBrawl.chgame)** is the game for both boards (Rev0 and Rev1/Rev 1.5),
the file for game jams, the web emulator and `chgame cart deploy`.

On a Rev0, you can also copy `TimeBrawl/TIMEBRWL.CHG` into the `GAMES` folder
of the SD card, then pick **TIME BRAWL** in the menu.

Multiplayer needs a Rev0: on Rev1 boards the radio's pins are the left and
right buttons, so the Rev1 version has no radio (online play says **NO RADIO
FOUND!**). Everything else is the same. The Rev1 version hasn't been tried on
a real Rev1 board yet.

After stage 1's boss a time portal opens. After the later bosses a crystal
appears: a red diamond in stage 2, a yellow orb in stage 3. Your hero grabs it,
holds it up, and warps out in a beam of light.

At the end of the castle, the beaten king gets ready to fight you with his
rapier, but a black and yellow portal opens. A cloaked figure walks out,
strikes the king down, then hits you. Your hero has something to say about it
(each hero says something different), and then you fight it. Before the
fight your health fills up and you get 5 lives, and in multiplayer anyone who
was out of lives comes back in.

The cloaked figure is the last boss, and it has every move in the game: any
hero's swings (Riven's, Vance's, Patch's and Pip's), the captain's dash, the
axe men's spin, and the king's call for help, except it calls enemies from any
time (goons, wrench throwers, cavemen, rock throwers, pirates, knights and
axe men). It also has a move of its own: a small portal opens right over you,
and a rock drops out of it and explodes. Move out from under it! Beat the
figure and it runs back into its portal, and you follow. To be continued...

![The castle's ending](TimeBrawl/docs/ending.gif)

![The cloaked figure's fight](TimeBrawl/docs/villain.gif)

![Grabbing the red diamond and warping out](TimeBrawl/docs/crystal.gif)

| Patch's lunge and throw | Vance's special | Pterodactyls |
|---|---|---|
| ![Patch](TimeBrawl/docs/brawler.gif) | ![Vance](TimeBrawl/docs/cane-special.gif) | ![pterodactyls](TimeBrawl/docs/pterodactyls.gif) |

| Pip's yo-yo | Cutlass pirates | The captain and the cannons |
|---|---|---|
| ![Pip](TimeBrawl/docs/yoyo.gif) | ![pirates](TimeBrawl/docs/pirates.gif) | ![captain](TimeBrawl/docs/captain.gif) |

| Vance's dive | Axe men |
|---|---|
| ![Vance's dive](TimeBrawl/docs/cane-dive.gif) | ![axe men](TimeBrawl/docs/axe-men.gif) |

## Multiplayer

Up to four players, each on their own CHGame with an Ebyte E220-900T22S or
T22D radio on the expansion header, wired as for
[Vector Zone](https://github.com/bitb4nger/VectorZone) and
[Gunn Co.](https://github.com/bitb4nger/GunnCo) (the radio code is Gunn Co.'s):

| CHGame | E220 |
|---|---|
| TX (PA2) | RXD |
| RX (PA3) | TXD |
| GPIO1 (PC0) | M0 |
| GPIO2 (PC3) | M1 |
| GPIO3 (PA0) | AUX |
| 3V3, GND | VCC, GND |

Fit the antenna before switching on. Everyone needs the same version of the game.

1. On the title screen press **B**.
2. Pick a code with the D-pad. **000** is a public game anyone can join. Any
   other code is private: only consoles with the same code find each other.
   Press **A**.
3. Wait in the lobby. The first console there hosts (1P); the others join it.
4. Pick your hero with left/right and press **A** when ready. Nobody can pick
   a hero someone else already has. **B** changes your mind.
5. When everyone's ready, 1P presses **A** to start.

![Two consoles with code 123 find each other; a third, on the public code, waits on its own](TimeBrawl/docs/lobby-code.png)

![The lobby on three of four consoles, and the start](TimeBrawl/docs/lobby4.png)

- **Harder with more players:** enemies are tougher and there are more of
  them: x1.25 for two players, x1.5 for three, x2 for four (`DIFF` in
  `Game.cpp`).
- Each player has three lives. Out of lives, you sit out until the next
  stage. If everyone's out, it's game over, and 1P can continue for everyone.
- Pausing doesn't stop the others: the game goes on behind the pause.
- If 1P is out of lives, the game goes on: 1P's console keeps running it
  for the others.
- If the radio drops out, a guest shows **SIGNAL WEAK...** and waits. After
  12 seconds of nothing, 1P carries on without that guest, and a guest that
  can't hear 1P carries on alone with the enemies on screen.
- The screen scrolls when someone walks right, as long as nobody would be left
  off the left edge (as in Turtles in Time), so wait for each other.
- Over the radio, a guest's grab-and-throw (Patch) knocks the enemy flying
  instead of holding them up. 1P's console runs the enemies, so a guest
  can't hold one.

![The same fight on two consoles](TimeBrawl/docs/coop2.gif)

### How it works

1P's console runs the enemies, waves, camera and cannons, and sends how things
stand about 5-6 times a second with two players, 3-4 with four. Each guest answers in its own turn, so no two
consoles talk at once. Its answer says where its hero is and how much damage
it has done to each enemy. Everyone hears everyone, so the guests see each other
too. The turns are timed for how long the E220 takes: about 1 ms a byte into
the radio, the air, then 1 ms a byte out of the radio at the other end. In
between messages, everyone else's heroes, the enemies and the camera keep
moving at the speed they were going, then ease onto where they really are. Each console runs its own hero, so your moves don't wait for the radio.
Your hits show at once and the host counts them when it hears. Damage goes as
running totals, so a lost packet loses nothing. `Net.cpp` has the details.

**Tried on real radios in version 0.4.** Players sometimes couldn't see each
other, the scrolling was jerky, and when 1P died it was game over for everyone.
The cause was the turn timing: a guest's answer kept landing just as 1P's next
message went out. Version 0.5 fixed the timing, smoothed the camera, and waits
longer before giving up on anyone. Since then it has been tested in the
simulator (two and four players, the cloaked figure's fight included), but
not yet on real radios.

The simulator's air is `tools/linkhub.py`, with the E220's timing: into the
radio at 9600 baud, the air at 62.5k, and out at 9600. Two packets on the air
at once spoil each other. (Version 0.4's simulator left out the last step,
which is why it didn't show the problem.) In two- and four-player runs, no
packets were spoiled. `HUBLOG=1` prints every packet.

```bash
python3 tools/mprun.py out/mp4 tools/scripts/mp/q0.txt tools/scripts/mp/q1.txt tools/scripts/mp/q2.txt tools/scripts/mp/q3.txt
```

## Controls

| Button | Does |
|---|---|
| D-pad | Walk. Up and down move along the street, toward and away from the camera |
| Left or right twice quickly | Run (twice as fast) while you keep holding it. A running jump goes further |
| B | Attack. Press it again quickly for the 3-hit combo |
| A | Jump |
| B in the air | Air attack |
| A + B together | Special move: needs a full **SP** bar (it fills in about 3 s, faster when you land hits) |
| START | Pause (then B quits to the title; in multiplayer, B leaves the game) |

## The heroes

![character select](TimeBrawl/docs/charsel.png)

| | Riven (sword) | Vance (cane) | Patch (fists) | Pip (yo-yo) |
|---|---|---|---|---|
| HP | 2 | 3 | 1 | 2 |
| Damage | 2 | 2 | 3 | 1 |
| Range | 2 | 2 | 1 | 3 |
| Speed | 2 | 1 | 3 | 2 |
| Look | headband | top hat, monocle | eyepatch, boxing gloves | glasses, propeller hat |
| Combo | slash down, slash up, stab | swipe down, swipe up, spin (hits both sides) | punch, punch with the other hand, uppercut | swipe up, swipe down, then the yo-yo stays out spinning for 1.5 s, hitting whatever's there every 8 frames |
| Air attack | stabs the ground | dives down at the nearest enemy; the landing blast knocks down everyone close by | lunge (see below) | spin attack (hits both sides) and float down: gravity drops to 75% (`FLOAT_PCT`) |
| Special | lunge: dashes through everyone in front | tosses the cane up, catches it in the other hand, spins with it | a punch, a flurry of punches, an uppercut, then punches them back down into the ground | the propeller lifts you up while the yo-yo circles round you; the last lap knocks enemies down |

The 3rd hit of a combo knocks enemies down. Enemies can only be hit
when they're on about the same row of the street as you. You can't be
hurt during a special.

**Patch's lunge.** With at least 3/4 of the SP bar (the bar turns
gold past the white tick), the lunge grabs the enemy, holds them up, and
throws them at the nearest other enemy. That costs 3/4 of the bar.
Whoever gets hit is dizzy for 1 to 1.5 seconds (stars round the head).
With less than 3/4, the lunge is just a punch. Bosses and pterodactyls
can't be grabbed.

### How the stats become numbers

These are the tables at the top of `Game.cpp`:

| Stat | 1 | 2 | 3 |
|---|---|---|---|
| HP | 10 | 14 | 18 |
| Damage per hit | 2 | 3 | 4 |
| Weapon length | 8 px | 11 px | 14 px |
| Walk speed | 1.25 px/frame | 1.6 | 2.0 |
| Glove reach (Patch) | 3 px | 6 px | 9 px |
| Yo-yo string (Pip) | 10 px | 14 px | 18 px |

A goon has 9 HP, so with Damage 2 the full combo knocks one out.

## Enemies

- **Time Goon** (purple): walks up and punches. At most two attack you at once; the rest wait their turn.
- **Wrench Goon** (gold belt): keeps his distance and throws spinning wrenches along your row. Jump or step out of the row.
- **Caveman**: slower, hits harder with a club.
- **Rock Thrower**: a caveman who throws rocks.
- **Pterodactyls** (stage 2): circle high above, screech and flash, then swoop down at where you were standing, perch on the ground for half a second (`PERCH` in `Game.cpp`), and climb away. Watch their shadow. Hit them low in the swoop, or jump at them. One good hit knocks them out of the sky.
- **Cutlass pirates** (stage 3): flash white for a second as a warning, then dash at you and slash. Step off their row when they flash.
- **Knights** (stage 4): armored, with swords. Tougher than goons.
- **Axe men** (stage 4): flash, then spin around the floor with their axes out for about a second, hitting both sides, then they're dizzy for a moment. That's your chance.
- **The king** (stage 4's boss) summons knights to help him (two at a time with three or four players).
- **The cloaked figure** (the last boss): every move in the game, and portal rocks. Watch for a small black and yellow portal over your head, and get out from under it before the rock drops.
- **Bosses**: twice the size. They don't get knocked down until they're beaten. They punch hard (it knocks you down), and they flash before they charge across the screen.
- **The captain** (stage 3's boss) hardly warns before he dashes, and he dashes again soon after. The ship's cannons fire during his fight, one ball at a time: a red marker blinks on the deck for 3 to 5 seconds (random), blinking faster near the end, then the ball comes down there and explodes. The blast hurts anyone in it, the captain too, so lure him onto the marker.

You have 3 lives. After a game over, A continues from the same stage.

## Changing things

- **Stats:** `CHARS` in `Game.cpp`, with the heroes' names.
- **Combos:** `SWORD_COMBO`, `CANE_COMBO`, `FISTS_COMBO` and `YOYO_COMBO`. Each swing is: wind-up frames, hit frames, recovery frames, the start and end angle of the arm (0 is forward, 64 is down, -64 is up), flags, and damage %.
- **Waves:** `WAVES1` to `WAVES4`, one per stage. Letters: `g` goon, `t` wrench thrower, `c` caveman, `r` rock thrower, `p` pterodactyl, `x` cutlass pirate, `k` knight, `a` axe man, and the bosses `B`, `K`, `C` and `Q` (the king). The cloaked figure (`V`) comes in the castle's ending, not a wave.
- **The ending's timing:** the `CS_` numbers in `Game.h` (frames from the king's defeat). The heroes' lines are `LINES` in `Render.cpp`.
- **Special bar:** `METER_FULL` and `METER_THROW` in `Game.h`; how fast it fills is at the top of `playerTick` in `Game.cpp`.
- **Art:** the sprites are text pictures in `tools/sprites.py`. Edit them and run `python3 tools/sprites.py` to rebuild `Sprites.h` and `docs/sprites.png`.

![sprites](TimeBrawl/docs/sprites.png)

## Building and uploading

The game is in the repository's `TimeBrawl` folder. The Arduino IDE needs the
folder to be named `TimeBrawl`, to match `TimeBrawl.ino`. Run the commands below
from inside it.

With the CHGame repo's tools installed (`pip install -e .[sim]` in its root):

```bash
chgame --board rev0 build     # size report (Rev0 boards)
chgame --board rev0 upload    # over USB
chgame run tools/scripts/stages.txt out/stages    # simulator: the whole game, skipping fights
```

For the SD menu, copy `TIMEBRWL.CHG` (built for Rev0) to the card's `GAMES` folder.
It carries the box art (`docs/cart.png`, drawn by `python3 tools/cart_art.py`):

![box art](TimeBrawl/docs/cart.png)

To rebuild the files after a change (`chgame export` makes
`build/TimeBrawl.chgame` from `chgame.json`, a build for each board):

```bash
chgame --board rev0 build
chgame pack pack build/rev0/release/TimeBrawl.ino.bin TIMEBRWL.CHG --title "TIME BRAWL" --image docs/cart.png --device rev0
chgame export
```

Debug commands for scripts (`say M` prints the radio's state): `say G` prints the state, `say C n` starts with
hero n, `say T n` starts stage n, `say W x` moves you to x, `say J` skips to
the boss, `say X` knocks out every enemy, `say H` refills your health and
SP, `say Y d` lines the enemies up d px in front of you.

## Size and speed

- Flash: 50,928 of 50,944 B on Rev0 (16 bytes left); 45,452 B on Rev1, which has no radio.
- RAM: 13.2 KB of 18.4 KB.
- Estimated render time on the device: about 6 ms per frame on average (19 ms at worst, in the captain's fight), out of 33 ms at 30 fps (measured in version 0.4).

### Why the game data isn't on the SD card (yet)

Jo's plan for Gunn Co. is to keep big tables in a `.dat` file on the SD card,
so they take no room in the game itself. We measured Time Brawl to see if that
would help. Almost all of its 50.9 KB is code (the rules, the drawing, the
radio). The data that could move to the card (sprites, the font, sounds,
enemy stats) is only about 2 KB, and the code that reads the card (CHSd) takes
about 1.7 KB itself, so it would save almost nothing. The game would also need
the file on the card to start, and CHSd hasn't read a card on a Rev0 board yet.
It becomes worth it when the game needs big new things like more sprites,
music, or long cutscene text: those can go in a `TIMEBRWL.DAT` file.

How the room was made instead:
- Version 0.6: shapes drawn by shared helper functions (about 0.9 KB, which
  went into stage 4).
- Version 0.6.3: small `memset` and `memcpy` (the basic fill-memory and
  copy-memory functions) in `Mem.cpp`, in place of the C library's big ones
  (about 200 bytes).
- Version 1.0: the enemies' looks and swings as tables instead of long
  `switch`es, one blast function for Vance's dive and the cannons, and a few
  simpler small drawings. That paid for the cloaked figure's fight, the cars
  and the dolphins.

## Versions

| Version | What came in |
|---|---|
| 0.1 to 0.3 | The four heroes, stages 1 to 3, pterodactyls, box art |
| 0.4 | Crystals, 4-player LoRa multiplayer, private codes |
| 0.5 | Multiplayer fixes after the first real-radio test |
| 0.6 | The name Time Brawl, stage 4: the castle, the cutscene, running; then Vance's dive, the heroes' names, the floating fix |
| 1.0 | The cloaked figure's fight, cars and dolphins |
| 1.0.1 | Full health and 5 lives for the cloaked figure's fight; `TimeBrawl.chgame` for both boards |

## Next steps

1. Testing multiplayer on real radios.
2. More eras: the Wild West, the future.
3. Throwing enemies at the screen, Turtles in Time style.
4. Following the cloaked figure through its portal: new stages with their art in `TIMEBRWL.DAT` on the SD card.
