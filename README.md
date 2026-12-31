# Neon Snake

A neon Snake game in C and Raylib that runs in your browser, with random boosters, levels, and sound.

## Team

| Student ID | Contribution (parts worked on) |
| --- | --- |
| B11901001 | Map system; collision detection; game loop and input |
| B11901002 | Booster system; Extra Life bounce mechanic; README |
| B11901003 | Advanced Part (level system, particles, sound); itch.io upload; videos |

<!-- Replace the IDs and contributions above with your real team before submitting. Delete rows if you work in a smaller team. -->

## Links

- **Playable game (itch.io):** https://YOUR-NAME.itch.io/neon-snake
- **10-minute code walkthrough video:** https://youtu.be/REPLACE_ME
- **1-minute showcase video:** https://youtu.be/REPLACE_ME

## About the Game

Neon Snake is a classic Snake game with a glowing arcade look. You type the size of the map, then eat food to grow while dodging obstacles and your own tail. Some food glows purple (`?`) and gives a random booster: Speed, Size Reducer, Extra Life, Ghost, or Slow-mo. Every five foods the level goes up, the snake gets faster, and more obstacles appear. Eat 30 foods to win. The game is written in C, uses the Raylib library, and is compiled to WebAssembly so it plays in a web page.

## How to Build and Run

- **Language:** C (C11)
- **Compiler / tools:** `gcc` or `clang`, `make`, [Raylib 5.5](https://www.raylib.com/), and [Emscripten](https://emscripten.org/) for the browser version
- **Platform tested on:** macOS <!-- write your real macOS version and browser here, e.g. "macOS 15, Chrome 130", after you test it yourself -->; the game logic and drawing were also tested on Linux

You need `git`, `make`, and a C compiler. On macOS, install them with the Xcode command line tools (`xcode-select --install`).

**Desktop version**

```
./setup.sh      # downloads and builds Raylib into deps/ (once)
make run        # builds and starts the game
```

**Browser version**

```
./setup_web.sh  # installs Emscripten and builds Raylib for the web (once, takes a while)
./build_web.sh  # compiles the game to web/index.html
make serve      # then open http://localhost:8080
```

Opening `web/index.html` by double-click does not work, because browsers do not load WebAssembly from `file://`. Use `make serve`.

**Upload to itch.io:** run `make itch`, then upload `neon-snake-web.zip` and tick "This file will be played in the browser". Set the viewport size to 960 x 640. In the browser, press F (or the Fullscreen button in the corner) for full screen; the picture scales to the window. On itch.io you can also tick "Fullscreen button".

## Controls

- **Move:** W / A / S / D or the arrow keys (up / left / down / right). **Press them in time with the music.**
- **Menu:** type the map width and height (digits), TAB or LEFT/RIGHT switches the box (width, height, song, snake skin, speed Slow / Normal / Fast), UP/DOWN changes the value or choice, ENTER starts
- **H** (title screen): how to play: rules and booster effects
- **P** or **Esc:** pause / resume
- **M:** sound on / off
- **[ and ]:** shift the beat by 10 ms if the beat bar feels early or late (audio delay differs between computers)
- **After a game:** ENTER for a new game, Q to quit
- In the browser, click the game once so it receives the keyboard.

## Features

### Basic Part

- **Map system:** At the start the player types the map width (5-40) and height (5-25); the two values can differ. The map is a 2D grid allocated with `malloc` (one array of rows, each row allocated separately) and released with `free` after every game. Food and obstacles are placed with `rand()` on empty cells only. The snake dies when it hits a wall, an obstacle, or its own body (the cell the tail is leaving is safe). The player wins by eating 30 foods, or by filling the whole map. When the game ends, a message asks whether to start a new game or quit.
- **Booster system:** About 20% of new food is booster food (a purple `?`). Eating it picks one of five boosters with `rand()`:
  - **Speed Booster:** the snake moves twice as fast for 40 moves.
  - **Size Reducer:** removes 3 segments from the tail (the snake never gets shorter than 2).
  - **Extra Life:** adds one life (maximum 3). When the snake would die and has a spare life, it loses one life and bounces to the left or right instead.
  - **Ghost:** for 30 moves the snake is see-through and passes through obstacles and beat obstacles.
  - **Slow-mo:** for 24 moves the snake moves at half speed (the beat stays the same).
- **Code quality:** There are no global or external variables. All state lives in the `Game` struct (rules) and the `App` struct (screens, sounds, effects), and is passed by pointer. `main()` only opens the window and runs the frame loop. The rules (`game.c`) never use Raylib, so they can be tested without a window.

### Advanced Part

- **Runs in the browser:** The same C code is compiled to WebAssembly with Emscripten. On the web the frame function is given to `emscripten_set_main_loop_arg`, which passes the `App` pointer, so even the web version needs no global variable. The high score is kept in the browser's `localStorage` (and in a file on the desktop).
- **Level system:** Every 5 foods the level goes up. The delay between moves shrinks by 20 ms per level (down to 120 ms); in the music version the snake always moves a whole number of times per beat and 3 new obstacles appear, never close to the snake's head. Score points are multiplied by the level.
- **Generated music:** There are no audio files. `music.c` turns a few numbers (tempo, key, chord progression, style) into a full song: square-wave lead, triangle bass, arpeggio, and kick/snare/hi-hat drums. The title screen, the Snake game and the rhythm mode each have their own song. Sound effects are synthesized the same way (`sound.c`).
- **Stage lights:** Swinging colored beams (additive blending), a map frame and a snake-head glow all pulse on the beat of the current song. A virtual beat clock keeps them working even when the sound is muted. The light color changes with the level.
- **Snake + rhythm game in one:** Every game is played to one of four songs (chosen with `rand()`). A beat bar at the bottom shows the beat: stars and planets fly from the right into an orbit-shaped hit zone at the bottom left, and a note is exactly on the beat when it is in the middle of the zone. The snake moves in time with the music (an exact number of moves per beat, more at higher levels), so a key pressed on the beat turns the snake on the beat. **Every press of a direction key is rated** by how far it is from the nearest beat: **PERFECT** (within 70 ms), **GOOD** (within 140 ms) or **BAD** (anything else). PERFECT and GOOD give bonus score (more for a longer combo) and a little drum sound; BAD gives nothing and breaks the combo. The game over screen shows the percentage of PERFECT, GOOD and BAD presses, the best combo and the number of key presses. The timing windows are constants in `rhythm.h`; the scoring (`rhythm.c`) does not use Raylib and is unit-tested.
- **Fever mode:** 10 PERFECT or GOOD presses in a row start Fever: food gives double points, bonus points double, the lights cycle through all colors, and the snake turns into a glowing rainbow. One BAD press ends it. The game over screen counts how many times you reached Fever (`rhythm.c`, `FEVER_COMBO` and `FEVER_MULT` in `rhythm.h`).
- **Beat obstacles:** Red diamonds that switch on and off with the music (on every other beat). They are deadly only while glowing, and they blink just before they switch. They are stored in their own list in `Game`, not in the grid. Each level adds one more.
- **Hidden boss level (Demon King):** When your total score reaches 300, the snake wanders into the Demon King's land. A WARNING animation shakes the screen, then a short story plays, one sentence per page (the snake collects food in a meadow, the sky turns dark, the Demon King rises, and swords rain from the sky). Press ENTER to show the whole sentence and ENTER again for the next page; the SKIP button in the top right corner (or Esc) jumps straight to the fight. When you collect the last sword, a kill animation plays (the swords fly at the Demon King, a huge slash, he turns to ash), also page by page. In the boss arena there is no food: you must collect **all 8 swords lying on the ground** to defeat him. The Demon King's health bar in the HUD shrinks with every sword, the arena is red, the fire (red diamonds) is still deadly but now blinks by the clock, and there is a faster boss song (138 BPM). The boss level has **no rhythm judging**: the beat bar is replaced by a row of sword icons, key presses are not rated, and the snake moves by a plain timer (`advance_snake_timed` in `app.c`). Defeating him gives +10 bonus points and +1 heart (the swords themselves give no points); if you lose, you return to your run without a reward. The level is offered once per run. The picture code is in `boss.c`, the rules (`CELL_SWORD`, `game_reset_boss`) are in `game.c`, and `app.c` parks the normal game in `saved_game` while the arena is played.
- **Second hidden level (Demon Engineer):** When your total score reaches 300, the Demon King's older brother, the Demon Engineer, shows up (once per run). He is a programmer demon with a hoodie, headphones and glasses, and he says: "To clear this game, you have to get past ME first." The 11 letters of **PROGRAMMING** are scattered randomly over the map (`spawn_letters` in `game.c`), and you must collect **all of them** (in any order) to win. The row of letter tiles at the bottom lights down as you collect them. Like the first boss level there is no rhythm judging, the arena is a dark teal server room with falling code, and it has its own song (124 BPM). The story pages and the kill animation (the letters fly into his screen, "COMPILING... BUILD SUCCESSFUL", ERROR 404: BOSS NOT FOUND, he turns into pixels, GAME CLEAR!) use the same ENTER / SKIP system. Winning gives +10 points and +1 heart (collecting letters gives no points). The trigger score is `BOSS2_SCORE` in `game.h`. The two boss levels are separate: swords and letters give no points and a win gives only +10 points, so you have to keep playing normally to reach the next trigger score.
- **Final level (Demon Father):** When your total score reaches 500 (and the Engineer level was offered), the real boss appears: the father of the Demon King and the Demon Engineer. He says: "You have some nerve, daring to bully my sons! Today I will teach you a lesson you will NEVER forget!" Then a random number of floor cells vanish (at least 1/30 and at most 1/10 of all cells; `spawn_holes` in `game.c` never cuts the floor into pieces, checked by a flood fill), and the Demon Father turns himself into a purple snake with a gold crown that runs around the map. **Catch him (touch any part of him with your head) to win. Touching a wall or a vanished cell is defeat**, and you only have one heart. He always runs to the free cell that is farthest from your head (breadth-first search in `foe_move`) and rests on one of every six steps, so you are a little faster. This is the last level: after the story (win: a congratulations animation with fireworks and the whole demon family, lose: a "KEEP TRYING!" animation) the whole game ends and the result screen is shown. Winning gives +10 points. The trigger score is `BOSS3_SCORE` in `game.h`.
- **Mission page:** after the boss has finished talking, a MISSION page explains the task of the level (the goal, the points, what is deadly, how many lives). ENTER starts the level. SKIP in the story jumps to this page, so the player never misses the rules.
- **How-to-play screen:** Press **H** on the title screen to see the rules, the timing windows, Fever, and the effect of every booster. The numbers on that page come from the same `#define` constants as the game, so they never get out of date.
- **Song and skin choice:** In the menu you can pick a song (or Random) and a snake skin: Neon, Rainbow or Fire.
- **Graphics and effects:** Gradient background with twinkling stars, a checkerboard floor, a snake with a color gradient and eyes that look in the moving direction, pulsing food, particle bursts when you eat, screen shake on crashes, and a HUD with hearts and a speed-boost timer.
- **Input queue:** Two quick key presses inside one move (for example up then left, for a U-turn) are both used. 180-degree reversals are ignored.
- **Ring-buffer snake:** The snake body is a circular array, so each move costs O(1): add a head, drop a tail.
- **Persistent high score**, **pause**, and a **sound on/off** key.

## Tools and Libraries Used

- Raylib 5.5 (window, drawing, keyboard, audio)
- Emscripten (compiles C to WebAssembly for the browser)
- The C standard library
- AddressSanitizer / UndefinedBehaviorSanitizer (`-fsanitize=address,undefined`) for testing

## Use of Generative AI

I used Claude (Anthropic) to help draft the code, to suggest how to split the project into modules, and to help write this README. Code comments tagged `[AI]` mark the parts that were most heavily AI-assisted: `apply_random_booster` and `try_bounce` in `game.c`, the synthesis code in `music.c`, and `rhythm_judge` / `rhythm_percents` in `rhythm.c`.

How the output was checked:

- I read every function and can explain it in the walkthrough video.
- The code compiles without warnings using `-Wall -Wextra -Wpedantic`.
- The rules in `game.c` were tested with a bot that played 600 games on different map sizes with AddressSanitizer and UndefinedBehaviorSanitizer turned on. The test checked that the number of snake cells always equals the snake length, that there is exactly one food on the map, that all five boosters and level-ups happen, that the Extra Life bounce works, that the turn queue ignores reversals, that beat obstacles are deadly only when switched on, that Ghost passes through obstacles, and that Fever doubles food points.
- The boss level rules were tested with a bot that collected all swords (and, for the Demon Engineer, all 11 letters of PROGRAMMING; for the Demon Father, caught him) in 300-400 arenas each of different sizes (AddressSanitizer on): the number of swords on the map always equals `swords_left`, there is never any food, and the score equals `SWORD_POINTS` (0) per sword. The whole flow (100 points for the Demon King, 300 for the Demon Engineer and 500 for the Demon Father, warning animation, story pages, arena, victory or retreat, back to the parked game) was run in the software renderer and checked by screenshots.
- The rhythm judging was unit-tested (on the beat, early, late, halfway between beats, negative song time, combo reset and cap, and that the three percentages always add up to exactly 100). The music was checked by rendering every song and comparing where the kick drums fall with the beat grid.
- The drawing code was run in a software renderer and checked by looking at screenshots of the menu, the game, the pause screen, the game over screen, and the largest map.
- The game design values (speeds, booster effects, level pacing) were chosen and tuned by playing the game.

## Notes

- Everything that can be tuned (speed, booster strength, win condition, map limits) is a `#define` at the top of `game.h`.
- Browsers only allow sound after the first click or key press, so the music starts after you press a key.
