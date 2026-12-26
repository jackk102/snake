/*
 * game.c - the rules of Neon Snake. See game.h for the data structures.
 *
 * AI DISCLOSURE: this project was written with the help of Claude (Anthropic).
 * Comments tagged [AI] mark the parts that were most heavily AI-assisted.
 */
#include "game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------------- */
/* Small helpers                                                             */
/* ------------------------------------------------------------------------- */

static void set_message(Game *g, const char *text)
{
    snprintf(g->message, sizeof g->message, "%s", text);
}

bool game_in_bounds(const Game *g, int x, int y)
{
    return x >= 0 && x < g->width && y >= 0 && y < g->height;
}

static int manhattan(Point a, Point b)
{
    return abs(a.x - b.x) + abs(a.y - b.y);
}

/* Index of the i-th segment counted from the head (0 = head, length-1 = tail). */
static int segment_index(const Game *g, int i)
{
    return ((g->head - i) % g->capacity + g->capacity) % g->capacity;
}

Point game_segment(const Game *g, int i)
{
    return g->body[segment_index(g, i)];
}

static Point snake_head(const Game *g) { return g->body[g->head]; }

/* ------------------------------------------------------------------------- */
/* Map system (malloc / free)                                                */
/* ------------------------------------------------------------------------- */

/* Allocate the 2D grid and the snake buffer. Returns false if malloc fails. */
bool game_create(Game *g, int width, int height)
{
    memset(g, 0, sizeof *g);
    g->width = width;
    g->height = height;
    g->capacity = width * height;

    g->grid = malloc((size_t)height * sizeof *g->grid);
    if (g->grid == NULL)
        return false;
    for (int y = 0; y < height; y++) {
        g->grid[y] = calloc((size_t)width, sizeof **g->grid);   /* all CELL_EMPTY */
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

void game_destroy(Game *g)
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
        g->events |= EV_WIN;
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
    g->queue_len = 0;
}

/* ------------------------------------------------------------------------- */
/* Start of a round                                                          */
/* ------------------------------------------------------------------------- */

/* Reset all per-game values (the map must already be allocated). */
void game_reset(Game *g)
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
    g->events = 0;
    set_message(g, "Good luck!");

    snake_init(g);
    spawn_obstacles(g, g->width * g->height / 50);
    spawn_food(g);
}
