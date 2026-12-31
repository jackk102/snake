/*
 * game.h - the rules of Neon Snake (no graphics, no sound, no keyboard).
 *
 * Everything the game knows lives inside the Game struct, and every function
 * receives a pointer to it. There are NO global variables in this project.
 * Because this module never touches Raylib, it can be tested on its own and
 * the same code runs in a desktop window or in a web browser.
 */
#ifndef GAME_H
#define GAME_H

#include <stdbool.h>

/* ------------------------------------------------------------------------- */
/* Tunable constants. Change these during the live-edit part of the video.   */
/* ------------------------------------------------------------------------- */
#define MIN_SIZE            5     /* required minimum map width / height      */
#define MAX_WIDTH           40    /* keeps cells a readable size on screen    */
#define MAX_HEIGHT          25

#define BASE_TICK_MS        360   /* delay between moves at level 1 (ms)      */
#define TICK_STEP_PER_LEVEL 20    /* each level makes the game this much faster */
#define MIN_TICK_MS         160   /* the game never gets faster than this     */

/* The speed chosen on the title screen sets the delay between moves at level 1. */
#define SPEED_SLOW   0
#define SPEED_NORMAL 1
#define SPEED_FAST   2
#define SPEED_COUNT  3
#define SLOW_TICK_MS 460          /* level 1 delay for "Slow"   (Normal uses BASE_TICK_MS) */
#define FAST_TICK_MS 270          /* level 1 delay for "Fast"                              */

#define SPEED_BOOST_TICKS   40    /* how long a Speed Booster lasts (moves)   */
#define SPEED_BOOST_DIVISOR 2     /* tick delay is divided by this while boosted */
#define GHOST_TICKS         30    /* how long Ghost mode lasts (moves)        */
#define SLOW_TICKS          24    /* how long Slow-mo lasts (moves)           */
#define SLOW_FACTOR         2     /* tick delay is multiplied by this during Slow-mo */
#define SHRINK_AMOUNT       3     /* segments removed by a Size Reducer       */
#define MIN_SNAKE_LENGTH    2     /* the Size Reducer never shrinks below this */
#define MAX_LIVES           3     /* Extra Life is capped at this many lives  */

#define SPECIAL_FOOD_PERCENT 20   /* chance (%) that new food is a booster food */
#define FOOD_POINTS          10   /* points for normal food (times the level) */
#define SPECIAL_POINTS       20   /* points for booster food (times the level) */

#define FOODS_PER_LEVEL     5     /* level up after this many foods           */
#define OBSTACLES_PER_LEVEL 3     /* extra obstacles added at each level up   */
#define WIN_FOODS           30    /* eat this many foods to win               */

#define PULSES_START        2     /* beat obstacles at the start of a game    */
#define PULSES_PER_LEVEL    1     /* extra beat obstacles at each level up    */
#define MAX_PULSES          16

/* Hidden boss level: reach BOSS_SCORE points and the snake wanders into the Demon King's land. */
#ifndef BOSS_SCORE
#define BOSS_SCORE          300   /* total score that triggers the hidden level */
#endif
#define BOSS_SWORDS         8     /* swords lying on the ground: collect them ALL to beat the boss */
#define BOSS_LIVES          3     /* hearts the snake has in the boss level   */
#define BOSS_PULSES         3     /* the Demon King's fire: beat obstacles    */
#define SWORD_POINTS        50    /* points for one sword                     */
#define BOSS_REWARD         100   /* bonus points for defeating the Demon King */
#define BOSS_TICK_PERCENT   85    /* the boss level is a little faster than normal (% of the normal delay) */
#define BOSS_MIN_W          14    /* the boss arena is at least this big      */
#define BOSS_MIN_H          10

/* Second hidden level: the Demon King's older brother, the Demon Engineer. */
#ifndef BOSS2_SCORE
#define BOSS2_SCORE         500   /* total score that triggers the second hidden level */
#endif
#define BOSS2_WORD          "PROGRAMMING"   /* the letters lying on the map: collect them ALL */
#define BOSS2_LETTERS       11              /* strlen(BOSS2_WORD)                             */
#define LETTER_POINTS       30    /* points for one letter                    */
#define BOSS2_REWARD        150   /* bonus points for defeating the Demon Engineer */

/* The final level: the Demon Father (the real boss) turns into a snake. Catch him to win. */
#ifndef BOSS3_SCORE
#define BOSS3_SCORE         1000  /* total score that triggers the final level                   */
#endif
#define BOSS3_REWARD        300   /* bonus points for catching the Demon Father                  */
#define BOSS3_FOE_LEN       6     /* length of the Demon Father snake                             */
#define BOSS3_FOE_PER       6     /* the Demon Father moves on BOSS3_FOE_MOVES of every BOSS3_FOE_PER steps */
#define BOSS3_FOE_MOVES     5
#define BOSS3_HOLE_DIV      10    /* at most 1/BOSS3_HOLE_DIV of all cells vanish                 */
#define BOSS3_HOLE_MIN_DIV  30    /* at least 1/BOSS3_HOLE_MIN_DIV of all cells vanish            */
#define FOE_MAX             16
#define BOSS3_MIN_W         16    /* the final arena is at least this big */
#define BOSS3_MIN_H         12

/* ------------------------------------------------------------------------- */
/* Types                                                                     */
/* ------------------------------------------------------------------------- */

/* What can be stored in one cell of the map. */
typedef enum {
    CELL_EMPTY,
    CELL_WALL,      /* obstacle */
    CELL_SNAKE,
    CELL_FOOD,      /* normal food */
    CELL_SPECIAL,   /* booster food: gives a random booster */
    CELL_SWORD,     /* boss level 1 only: collect all of them to win */
    CELL_LETTER,    /* boss level 2 only: a letter of PROGRAMMING (see Game.letter_pos) */
    CELL_HOLE,      /* final level only: a vanished cell, deadly to step on */
    CELL_FOE        /* final level only: a part of the Demon Father snake: touch it to win */
} Cell;

typedef enum { DIR_UP, DIR_LEFT, DIR_DOWN, DIR_RIGHT } Dir;

typedef enum {
    BOOST_SPEED, BOOST_SHRINK, BOOST_LIFE,
    BOOST_GHOST,                /* pass through obstacles for a while   */
    BOOST_SLOW,                 /* the snake moves slower for a while   */
    BOOSTER_COUNT
} Booster;

typedef enum { STATE_RUNNING, STATE_WON, STATE_LOST } State;

typedef struct {
    int x;
    int y;
} Point;

/*
 * Things that happened during the last game_step(). The screen and sound code
 * read these flags to decide which effect to show. (Bit flags: combine with |.)
 */
#define EV_EAT      (1u << 0)   /* ate normal food                           */
#define EV_SPECIAL  (1u << 1)   /* ate booster food                          */
#define EV_SPEED    (1u << 2)   /* Speed Booster was applied                 */
#define EV_SHRINK   (1u << 3)   /* Size Reducer was applied                  */
#define EV_LIFE     (1u << 4)   /* Extra Life was applied                    */
#define EV_BOUNCE   (1u << 5)   /* a spare life saved the snake              */
#define EV_LEVEL    (1u << 6)   /* level went up                             */
#define EV_DIE      (1u << 7)   /* the snake died                            */
#define EV_WIN      (1u << 8)   /* the player won                            */
#define EV_GHOST    (1u << 9)   /* Ghost mode was applied                    */
#define EV_SLOW     (1u << 10)  /* Slow-mo was applied                       */
#define EV_SWORD    (1u << 11)  /* picked up a sword (boss level)            */
#define EV_LETTER   (1u << 12)  /* picked up a letter (second boss level)    */
#define EV_CAUGHT   (1u << 13)  /* caught the Demon Father (final level)     */

typedef struct {
    /* --- map --- */
    int width;
    int height;
    Cell **grid;            /* height rows, each row has width cells (malloc'ed) */

    /* --- snake: a ring buffer of body segments --- */
    Point *body;            /* malloc'ed, capacity = width * height              */
    int capacity;
    int head;               /* index of the head inside body[]                   */
    int length;             /* number of segments currently used                 */
    Dir dir;                /* direction the snake is moving now                 */
    Dir queue[2];           /* turns the player pressed but that are not used yet */
    int queue_len;

    /* --- game progress --- */
    State state;
    int score;
    int high_score;
    int level;
    int foods_eaten;
    int lives;
    int speed_ticks_left;   /* >0 while a Speed Booster is active                */
    int ghost_ticks_left;   /* >0 while Ghost mode is active                     */
    int slow_ticks_left;    /* >0 while Slow-mo is active                        */
    int score_mult;         /* points for food are multiplied by this (Fever = 2); set by the rhythm code */
    int base_tick_ms;       /* delay between moves at level 1 (set from the speed choice)            */

    /* --- hidden boss level --- */
    bool boss_level;        /* true while this Game is a boss arena (either one)  */
    int boss_kind;          /* 0 = none, 1 = Demon King (swords), 2 = Demon Engineer (letters), 3 = Demon Father (final) */
    int swords_left;        /* swords still on the map; 0 = the Demon King falls */
    int swords_total;
    int letters_left;       /* letters still on the map; 0 = the Demon Engineer falls */
    int letters_total;
    Point letter_pos[BOSS2_LETTERS];   /* where letter number i of PROGRAMMING lies            */
    bool letter_got[BOSS2_LETTERS];    /* true once letter number i was collected              */
    Point foe[FOE_MAX];     /* final level: the Demon Father snake, foe[0] is his head   */
    int foe_len;
    Dir foe_dir;
    int foe_clock;          /* counts the steps, decides when he rests                   */
    int holes;              /* final level: how many cells vanished                      */

    /* --- beat obstacles: deadly only while pulse_on is true (set by the rhythm code) --- */
    Point pulses[MAX_PULSES];
    int pulse_count;
    bool pulse_on;
    char message[64];       /* one line of feedback shown on the screen          */

    /* --- results of the last step, for effects --- */
    unsigned events;        /* EV_* flags                                        */
    Point event_cell;       /* where the snake's head was when it happened       */
} Game;

/* ------------------------------------------------------------------------- */
/* Public functions                                                          */
/* ------------------------------------------------------------------------- */

/* Allocate the map for the given size. Returns false if malloc fails. */
bool game_create(Game *g, int width, int height);

/* Add bonus points (for key presses in time with the music). Ignored when the game is over. */
void game_add_bonus(Game *g, int points);

/* Free everything game_create() allocated. Safe to call twice. */
void game_destroy(Game *g);

/* Start a fresh round on the already allocated map (keeps high_score). */
void game_reset(Game *g);

/*
 * Turn the (already allocated) map into the Demon King's arena: no food, a few
 * obstacles and fire, and BOSS_SWORDS swords on the ground. Collect all of
 * them to win. Keeps nothing from the previous round.
 */
void game_reset_boss(Game *g);

/* The Demon Engineer's arena: the 11 letters of PROGRAMMING lie scattered on the map. */
void game_reset_boss2(Game *g);

/* The final level: some cells vanish and the Demon Father runs around as a snake. Catch him! */
void game_reset_boss3(Game *g);

/* Which letter number lies in this cell? Returns -1 if there is none. */
int game_letter_at(const Game *g, int x, int y);

/* Remember a turn; it is applied at the start of the next step. */
void game_queue_turn(Game *g, Dir d);

/* Advance the game by exactly one move. */
void game_step(Game *g);

/* Milliseconds to wait between two moves right now. */
void game_set_speed(Game *g, int speed);   /* SPEED_SLOW / SPEED_NORMAL / SPEED_FAST */
int game_tick_ms(const Game *g);

/* Read-only helpers for drawing. */
Point game_segment(const Game *g, int i);   /* 0 = head, length-1 = tail */
bool game_in_bounds(const Game *g, int x, int y);

#endif /* GAME_H */
