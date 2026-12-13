/*
 * Neon Snake - NCKU Program Design (I), Final Project
 *
 * A terminal Snake game written in plain C (POSIX).
 *
 * Design rules required by the course:
 *   - NO global / external variables. All state lives in the Game struct and is
 *     passed around by pointer. (Only #define constants exist at file scope.)
 *   - The map is allocated with malloc() because its size is typed by the player.
 *   - main() only wires things together; the real work is done by small functions.
 *
 * AI DISCLOSURE: This file was written with the help of Claude (Anthropic).
 * See the "Use of Generative AI" section of README.md for how the output was
 * reviewed and tested. Comments tagged [AI] mark the parts that were most
 * heavily AI-assisted.
 */

#define _POSIX_C_SOURCE 200809L

#include <poll.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

/* ------------------------------------------------------------------------- */
/* Tunable constants. Change these during the live-edit part of the video.   */
/* ------------------------------------------------------------------------- */
#define MIN_SIZE            5     /* required minimum map width / height      */
#define MAX_WIDTH           40    /* keeps the map inside a normal terminal   */
#define MAX_HEIGHT          25

#define BASE_TICK_MS        180   /* delay between moves at level 1 (ms)      */
#define TICK_STEP_PER_LEVEL 15    /* each level makes the game this much faster */
#define MIN_TICK_MS         60    /* the game never gets faster than this     */

#define SPEED_BOOST_TICKS   40    /* how long a Speed Booster lasts (moves)   */
#define SPEED_BOOST_DIVISOR 2     /* tick delay is divided by this while boosted */
#define SHRINK_AMOUNT       3     /* segments removed by a Size Reducer       */
#define MIN_SNAKE_LENGTH    2     /* the Size Reducer never shrinks below this */
#define MAX_LIVES           3     /* Extra Life is capped at this many lives  */

#define SPECIAL_FOOD_PERCENT 20   /* chance (%) that new food is a booster food */
#define FOOD_POINTS          10   /* points for normal food (times the level) */
#define SPECIAL_POINTS       25   /* points for booster food (times the level) */

#define FOODS_PER_LEVEL     5     /* level up after this many foods           */
#define OBSTACLES_PER_LEVEL 3     /* extra obstacles added at each level up   */
#define WIN_FOODS           30    /* eat this many foods to win               */

#define HIGHSCORE_FILE "snake_highscore.txt"

/* ------------------------------------------------------------------------- */
/* Types                                                                     */
/* ------------------------------------------------------------------------- */

/* What can be stored in one cell of the map. */
typedef enum {
    CELL_EMPTY,
    CELL_WALL,      /* obstacle */
    CELL_SNAKE,
    CELL_FOOD,      /* normal food */
    CELL_SPECIAL    /* booster food: gives a random booster */
} Cell;

typedef enum { DIR_UP, DIR_LEFT, DIR_DOWN, DIR_RIGHT } Dir;

typedef enum { BOOST_SPEED, BOOST_SHRINK, BOOST_LIFE } Booster;

typedef enum { STATE_RUNNING, STATE_WON, STATE_LOST, STATE_QUIT } State;

typedef struct {
    int x;
    int y;
} Point;

/*
 * Everything the game needs. It is created in main() (on the stack) and a
 * pointer to it is passed to every function, which is how we avoid globals.
 */
typedef struct {
    /* --- map --- */
    int width;
    int height;
    Cell **grid;        /* height rows, each row has width cells (malloc'ed)   */

    /* --- snake: a ring buffer of body segments --- */
    Point *body;        /* malloc'ed, capacity = width * height                */
    int capacity;
    int head;           /* index of the head inside body[]                     */
    int length;         /* number of segments currently used                   */
    Dir dir;            /* direction the snake is moving now                   */

    /* --- game progress --- */
    State state;
    int score;
    int high_score;
    int level;
    int foods_eaten;
    int lives;
    int speed_ticks_left;   /* >0 while a Speed Booster is active              */
    char message[64];       /* one line of feedback shown under the map        */

    /* --- terminal --- */
    struct termios saved_term;  /* original terminal settings to restore later */
    bool raw_mode;
} Game;

/* ------------------------------------------------------------------------- */
/* Small helpers                                                             */
/* ------------------------------------------------------------------------- */

static void set_message(Game *g, const char *text)
{
    snprintf(g->message, sizeof g->message, "%s", text);
}

static int manhattan(Point a, Point b)
{
    return abs(a.x - b.x) + abs(a.y - b.y);
}

static Point snake_head(const Game *g) { return g->body[g->head]; }

/* ------------------------------------------------------------------------- */
/* Map system (malloc / free)                                                */
/* ------------------------------------------------------------------------- */

/* Allocate the 2D grid and the snake buffer. Returns false if malloc fails. */
static bool map_create(Game *g, int width, int height)
{
    g->width = width;
    g->height = height;
    g->capacity = width * height;

    g->grid = malloc((size_t)height * sizeof *g->grid);
    if (g->grid == NULL)
        return false;
    for (int y = 0; y < height; y++) {
        g->grid[y] = calloc((size_t)width, sizeof **g->grid); /* all CELL_EMPTY */
        if (g->grid[y] == NULL) {
            while (--y >= 0)
                free(g->grid[y]);
            free(g->grid);
            g->grid = NULL;
            return false;
        }
    }

    g->body = malloc((size_t)g->capacity * sizeof *g->body);
    if (g->body == NULL) {
        for (int y = 0; y < height; y++)
            free(g->grid[y]);
        free(g->grid);
        g->grid = NULL;
        return false;
    }
    return true;
}

static void map_destroy(Game *g)
{
    if (g->grid != NULL) {
        for (int y = 0; y < g->height; y++)
            free(g->grid[y]);
        free(g->grid);
        g->grid = NULL;
    }
    free(g->body);
    g->body = NULL;
}

/*
 * Pick a random EMPTY cell that is at least `min_dist` away from the snake's
 * head. Two passes: count the candidates, then pick the n-th one. This always
 * terminates (a "keep guessing" loop could spin forever on a nearly full map).
 * Returns false when there is no such cell.
 */
static bool pick_empty_cell(const Game *g, int min_dist, Point *out)
{
    Point head = snake_head(g);
    int count = 0;

    for (int pass = 0; pass < 2; pass++) {
        int target = 0;
        if (pass == 1)
            target = rand() % count;      /* count > 0 here, see below        */
        int seen = 0;
        for (int y = 0; y < g->height; y++) {
            for (int x = 0; x < g->width; x++) {
                Point p = { x, y };
                if (g->grid[y][x] != CELL_EMPTY || manhattan(p, head) < min_dist)
                    continue;
                if (pass == 0) {
                    count++;
                } else if (seen++ == target) {
                    *out = p;
                    return true;
                }
            }
        }
        if (count == 0)
            return false;
    }
    return false;
}

static void spawn_food(Game *g)
{
    Point p;
    if (!pick_empty_cell(g, 0, &p)) {
        g->state = STATE_WON;             /* board is full: nothing left to eat */
        return;
    }
    bool special = (rand() % 100) < SPECIAL_FOOD_PERCENT;
    g->grid[p.y][p.x] = special ? CELL_SPECIAL : CELL_FOOD;
}

/* Place `count` obstacles, keeping a safe zone around the snake's head. */
static void spawn_obstacles(Game *g, int count)
{
    for (int i = 0; i < count; i++) {
        Point p;
        if (!pick_empty_cell(g, 4, &p))
            return;
        g->grid[p.y][p.x] = CELL_WALL;
    }
}

/* ------------------------------------------------------------------------- */
/* Snake                                                                     */
/* ------------------------------------------------------------------------- */

/* Put a 3-segment snake in the middle of the map, heading right. */
static void snake_init(Game *g)
{
    int cy = g->height / 2;
    int cx = g->width / 2;

    g->length = 3;
    g->head = 2;                          /* body[0] = tail ... body[2] = head */
    for (int i = 0; i < 3; i++) {
        g->body[i].x = cx - 2 + i;
        g->body[i].y = cy;
        g->grid[cy][cx - 2 + i] = CELL_SNAKE;
    }
    g->dir = DIR_RIGHT;
}

/* ------------------------------------------------------------------------- */
/* Rendering                                                                 */
/* ------------------------------------------------------------------------- */

/* Append formatted text to a buffer. Used to build a whole frame, then print it
 * with a single fwrite so the screen does not flicker. */
static void buf_add(char **cur, char *end, const char *text)
{
    size_t n = strlen(text);
    if (*cur + n < end) {
        memcpy(*cur, text, n + 1);
        *cur += n;
    }
}

static const char *cell_text(const Game *g, int x, int y)
{
    Point head = snake_head(g);
    switch (g->grid[y][x]) {
    case CELL_WALL:    return "\033[47m  \033[0m";
    case CELL_FOOD:    return "\033[41;97m()\033[0m";
    case CELL_SPECIAL: return "\033[45;97m??\033[0m";
    case CELL_SNAKE:
        if (head.x == x && head.y == y)
            return "\033[102;30m><\033[0m";
        return "\033[42m  \033[0m";
    default:           return "\033[100m  \033[0m";
    }
}

static void render(const Game *g)
{
    size_t size = (size_t)(g->width + 4) * (size_t)(g->height + 4) * 24 + 512;
    char *frame = malloc(size);
    if (frame == NULL)
        return;
    char *cur = frame;
    char *end = frame + size;
    char line[160];

    buf_add(&cur, end, "\033[H");         /* cursor to top-left                  */

    /* top border */
    for (int x = 0; x < g->width + 2; x++)
        buf_add(&cur, end, "\033[44m  \033[0m");
    buf_add(&cur, end, "\033[K\n");

    for (int y = 0; y < g->height; y++) {
        buf_add(&cur, end, "\033[44m  \033[0m");
        for (int x = 0; x < g->width; x++)
            buf_add(&cur, end, cell_text(g, x, y));
        buf_add(&cur, end, "\033[44m  \033[0m\033[K\n");
    }

    /* bottom border */
    for (int x = 0; x < g->width + 2; x++)
        buf_add(&cur, end, "\033[44m  \033[0m");
    buf_add(&cur, end, "\033[K\n");

    /* status lines */
    snprintf(line, sizeof line,
             "Score: %d   High: %d   Level: %d   Length: %d   Food: %d/%d\033[K\n",
             g->score, g->high_score, g->level, g->length, g->foods_eaten, WIN_FOODS);
    buf_add(&cur, end, line);

    char hearts[16] = "";
    for (int i = 0; i < g->lives && i < MAX_LIVES; i++)
        strcat(hearts, "<3 ");
    snprintf(line, sizeof line, "Lives: %-10s Speed boost: %s\033[K\n", hearts,
             g->speed_ticks_left > 0 ? "ACTIVE" : "off");
    buf_add(&cur, end, line);

    snprintf(line, sizeof line, "%s\033[K\n", g->message);
    buf_add(&cur, end, line);
    buf_add(&cur, end, "W/A/S/D move  |  P pause  |  Q quit"
                       "   () food  ?? booster food\033[K\n");

    fwrite(frame, 1, (size_t)(cur - frame), stdout);
    fflush(stdout);
    free(frame);
}

/* ------------------------------------------------------------------------- */
/* Menu / dialogs (normal terminal mode, line input)                         */
/* ------------------------------------------------------------------------- */

/* Ask for an integer in [lo, hi]; keep asking until the answer is valid.
 * Returns -1 if input ends (EOF). */
static int ask_number(const char *prompt, int lo, int hi)
{
    char line[64];
    for (;;) {
        printf("%s (%d-%d): ", prompt, lo, hi);
        fflush(stdout);
        if (fgets(line, sizeof line, stdin) == NULL)
            return -1;
        char *endp;
        long v = strtol(line, &endp, 10);
        if (endp != line && v >= lo && v <= hi)
            return (int)v;
        printf("  Please type a whole number from %d to %d.\n", lo, hi);
    }
}

static bool ask_yes_no(const char *prompt)
{
    char line[64];
    printf("%s (y/n): ", prompt);
    fflush(stdout);
    if (fgets(line, sizeof line, stdin) == NULL)
        return false;
    return line[0] == 'y' || line[0] == 'Y';
}

static void show_intro(void)
{
    printf("\033[2J\033[H");
    printf("=====================================\n");
    printf("            NEON  SNAKE\n");
    printf("=====================================\n");
    printf(" Eat food, dodge obstacles, survive!\n");
    printf(" Normal food  : ()  -> grow longer\n");
    printf(" Booster food : ??  -> random booster:\n");
    printf("     Speed Booster / Size Reducer / Extra Life\n");
    printf(" Every %d foods = next level. Eat %d to win.\n\n", FOODS_PER_LEVEL, WIN_FOODS);
}

/* ------------------------------------------------------------------------- */
/* One full game                                                             */
/* ------------------------------------------------------------------------- */

/* Reset all per-game values (the map must already be allocated). */
static void game_reset(Game *g)
{
    for (int y = 0; y < g->height; y++)
        memset(g->grid[y], CELL_EMPTY, (size_t)g->width * sizeof **g->grid);
    /* memset with CELL_EMPTY (0) is valid because the enum starts at 0. */

    g->state = STATE_RUNNING;
    g->score = 0;
    g->level = 1;
    g->foods_eaten = 0;
    g->lives = 1;
    g->speed_ticks_left = 0;
    set_message(g, "Good luck!");

    snake_init(g);
    spawn_obstacles(g, g->width * g->height / 50);
    spawn_food(g);
}

static void show_result(const Game *g)
{
    printf("\033[2J\033[H");
    if (g->state == STATE_WON)
        printf("*** YOU WIN! ***\n");
    else if (g->state == STATE_LOST)
        printf("*** GAME OVER ***\n");
    else
        printf("Game stopped.\n");
    printf("Final score: %d   Level reached: %d   Length: %d\n", g->score, g->level, g->length);
    if (g->score >= g->high_score && g->score > 0)
        printf("New high score!\n");
    printf("\n");
}

/* Stage 1 stub: show the first frame. The real game loop arrives in stage 2. */
static void play_round(Game *g)
{
    game_reset(g);
    render(g);
    printf("\nStage 1 preview. Press Enter to continue...");
    fflush(stdout);
    getchar();
    g->state = STATE_QUIT;
}

/* ------------------------------------------------------------------------- */
/* main: only sets things up and loops over rounds                           */
/* ------------------------------------------------------------------------- */

int main(void)
{
    Game game;
    memset(&game, 0, sizeof game);
    srand((unsigned)time(NULL));

    do {
        show_intro();
        int w = ask_number("Map width ", MIN_SIZE, MAX_WIDTH);
        int h = (w < 0) ? -1 : ask_number("Map height", MIN_SIZE, MAX_HEIGHT);
        if (w < 0 || h < 0)
            break;                        /* input ended */

        if (!map_create(&game, w, h)) {
            fprintf(stderr, "Out of memory while creating the map.\n");
            return 1;
        }
        play_round(&game);
        show_result(&game);
        map_destroy(&game);
        if (game.state == STATE_QUIT)
            break;
    } while (ask_yes_no("Play again?"));

    printf("Thanks for playing!\n");
    return 0;
}
