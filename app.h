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

#include "boss.h"
#include "game.h"
#include "render.h"
#include "sound.h"
#include "rhythm.h"

/* One frame's worth of player input. */
typedef struct {
    bool up, left, down, right;   /* W/A/S/D or arrow keys                   */
    bool enter;                   /* start / continue                         */
    bool back;                    /* Escape                                   */
    bool pause;                   /* P                                        */
    bool mute;                    /* M                                        */
    bool quit;                    /* Q                                        */
    bool help;                    /* H: how to play (title screen)            */
    bool offset_dec, offset_inc;  /* [ and ]: beat offset (fixes audio delay) */
    bool tab;                     /* Tab: switch menu box                     */
    bool backspace;
    bool click;                   /* left mouse button pressed this frame (the SKIP button) */
    int  mouse_x, mouse_y;        /* mouse position in game pixels            */
    int  digit;                   /* 0-9 typed this frame, or -1              */
} Input;

typedef enum {
    SCREEN_MENU, SCREEN_PLAY, SCREEN_PAUSE, SCREEN_OVER, SCREEN_BYE, SCREEN_HELP,
    SCREEN_BOSS_INTRO,            /* WARNING animation + story film before the boss level */
    SCREEN_BOSS_END               /* "defeated" or "retreat" screen after the boss level  */
} Screen;

typedef struct {
    Game game;
    bool game_ready;              /* true while game.grid is allocated        */

    /* hidden boss level: the normal game is parked in saved_game while the arena is in `game` */
    Game saved_game;
    bool saved_ready;             /* true while saved_game.grid is allocated  */
    bool boss_done;               /* the first boss level (Demon King) was already offered in this run  */
    bool boss2_done;              /* the second boss level (Demon Engineer) was already offered         */
    bool boss3_done;              /* the final level (Demon Father) was already offered                  */
    int boss_kind;                /* which boss arena is being played / was just played (1, 2 or 3)      */
    bool boss_won;
    float scene_time;             /* seconds since the boss opening / ending began */
    StoryKind story;              /* which story is on screen                      */
    int story_page;               /* current page of the story (-1 = the WARNING animation) */
    float page_time;              /* seconds since this page appeared              */
    float story_time;             /* seconds since the story began                 */
    float cue_clock;              /* page_time of the last frame, for sound cues   */
    float frame_dt;               /* seconds of the current frame (the boss level moves the snake by time) */
    float step_accum;             /* milliseconds collected towards the next move (boss level)            */
    Screen screen;

    char text[2][4];              /* the two menu boxes: width, height        */
    int field;                    /* active menu row: 0 width, 1 height, 2 song, 3 skin, 4 speed */
    int song_choice;              /* 0 = random song, 1.. = one of the play songs */
    int skin;                     /* Skin chosen in the menu                  */
    int speed;                    /* SPEED_SLOW / SPEED_NORMAL / SPEED_FAST chosen in the menu */
    char error[64];

    float time;                   /* seconds since start, for animations      */
    int high_score;
    bool new_record;              /* did the last game beat the high score?   */
    bool want_quit;               /* main loop stops when this becomes true   */

    Fx fx;
    Sfx sfx;

    int song;                     /* song that should be playing, or -1        */
    float music_origin;           /* value of `time` when that song (re)started */
    Lights lights;                /* stage lights that follow the music's beat  */

    /* rhythm: every key press is judged against the beat of the song */
    Rhythm rhythm;
    int play_song;                /* song chosen for the current game          */
    int beat_offset_ms;           /* compensates for audio delay               */
    int loop_wraps;               /* how many times the song restarted         */
    int last_slot;                /* which "step slot" of the beat we were in  */
    int last_steps;               /* steps per beat in the previous frame      */
    bool step_ready;              /* false: re-sync the slots before stepping  */
    Beat beat;                    /* song position, for drawing the beat bar   */
} App;

/* Call after InitWindow() and InitAudioDevice(). Returns false on failure. */
bool app_init(App *app);

/* Run one frame: handle input, advance the game, draw the screen. */
void app_frame(App *app, const Input *in, float dt);

void app_shutdown(App *app);

#endif /* APP_H */
