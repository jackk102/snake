/*
 * app.h - the program as a whole: menu -> playing -> game over.
 *
 * App holds ALL state of the running program (the Game, the sounds, the
 * effects, the menu text boxes), so main.c needs no global variables.
 * The keyboard is read in main.c and handed over as a plain Input struct, so
 * this file does not care whether keys come from a real keyboard or a test.
 */
#ifndef APP_H
#define APP_H

#include <stdbool.h>

#include "game.h"
#include "render.h"
#include "sound.h"

/* One frame's worth of player input. */
typedef struct {
    bool up, left, down, right;   /* W/A/S/D or arrow keys                   */
    bool enter;                   /* start / continue                         */
    bool back;                    /* Escape                                   */
    bool pause;                   /* P                                        */
    bool mute;                    /* M                                        */
    bool quit;                    /* Q                                        */
    bool tab;                     /* Tab: switch menu box                     */
    bool backspace;
    int  digit;                   /* 0-9 typed this frame, or -1              */
} Input;

typedef enum { SCREEN_MENU, SCREEN_PLAY, SCREEN_PAUSE, SCREEN_OVER, SCREEN_BYE } Screen;

typedef struct {
    Game game;
    bool game_ready;              /* true while game.grid is allocated        */
    Screen screen;

    char text[2][4];              /* the two menu boxes: width, height        */
    int field;                    /* which box is active (0 or 1)             */
    char error[64];

    float acc_ms;                 /* time collected towards the next move     */
    float time;                   /* seconds since start, for animations      */
    int high_score;
    bool new_record;              /* did the last game beat the high score?   */
    bool want_quit;               /* main loop stops when this becomes true   */

    Fx fx;
    Sfx sfx;

    int song;                     /* song that should be playing, or -1        */
    float music_origin;           /* value of `time` when that song (re)started */
    Lights lights;                /* stage lights that follow the music's beat  */
} App;

/* Call after InitWindow() and InitAudioDevice(). Returns false on failure. */
bool app_init(App *app);

/* Run one frame: handle input, advance the game, draw the screen. */
void app_frame(App *app, const Input *in, float dt);

void app_shutdown(App *app);

#endif /* APP_H */
