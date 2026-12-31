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
static Point snake_tail(const Game *g) { return game_segment(g, g->length - 1); }

/* Unit step for each direction. */
static Point dir_delta(Dir d)
{
    static const Point deltas[] = { {0, -1}, {-1, 0}, {0, 1}, {1, 0} };
    return deltas[d];
}

static bool is_opposite(Dir a, Dir b)
{
    return ((int)a + 2) % 4 == (int)b;
}

/* How long to wait between two moves (milliseconds). */
void game_set_speed(Game *g, int speed)
{
    if (speed == SPEED_SLOW)
        g->base_tick_ms = SLOW_TICK_MS;
    else if (speed == SPEED_FAST)
        g->base_tick_ms = FAST_TICK_MS;
    else
        g->base_tick_ms = BASE_TICK_MS;
}

int game_tick_ms(const Game *g)
{
    int ms = g->base_tick_ms - (g->level - 1) * TICK_STEP_PER_LEVEL;
    int min_ms = g->base_tick_ms * MIN_TICK_MS / BASE_TICK_MS;    /* same ratio for every speed */

    if (ms < min_ms)
        ms = min_ms;
    if (g->boss_level)
        ms = ms * BOSS_TICK_PERCENT / 100;
    if (g->speed_ticks_left > 0)
        ms /= SPEED_BOOST_DIVISOR;
    if (g->slow_ticks_left > 0)
        ms *= SLOW_FACTOR;
    return ms;
}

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

void game_add_bonus(Game *g, int points)
{
    if (g->state == STATE_RUNNING && points > 0)
        g->score += points;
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
/* Is there a beat obstacle on this cell? (They are not stored in the grid.) */
static bool is_pulse_cell(const Game *g, int x, int y)
{
    for (int i = 0; i < g->pulse_count; i++)
        if (g->pulses[i].x == x && g->pulses[i].y == y)
            return true;
    return false;
}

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
                if (g->grid[y][x] != CELL_EMPTY || manhattan(p, head) < min_dist || is_pulse_cell(g, x, y))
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

/*
 * Beat obstacles: they blink with the music. While pulse_on is true they are
 * deadly, otherwise the snake can pass over them. They live in their own list
 * so that a snake on top of one does not erase it from the map.
 */
static void spawn_pulses(Game *g, int count)
{
    for (int i = 0; i < count && g->pulse_count < MAX_PULSES; i++) {
        Point p;
        if (!pick_empty_cell(g, 5, &p))
            return;
        g->pulses[g->pulse_count++] = p;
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

/* Add a new head segment in front of the current head. */
static void snake_push_head(Game *g, Point p)
{
    g->head = (g->head + 1) % g->capacity;
    g->body[g->head] = p;
    g->length++;
    g->grid[p.y][p.x] = CELL_SNAKE;
}

/* Remove the tail segment and free its cell. */
static void snake_pop_tail(Game *g)
{
    Point t = snake_tail(g);
    g->grid[t.y][t.x] = CELL_EMPTY;
    g->length--;
}

/*
 * The player may press two keys within one move (for example "up" then "left"
 * to make a U-turn). Keep up to two turns in a tiny queue so none are lost.
 * A turn that repeats the last direction or reverses it is ignored, because
 * reversing would send the head straight into the neck.
 */
void game_queue_turn(Game *g, Dir d)
{
    Dir last = (g->queue_len > 0) ? g->queue[g->queue_len - 1] : g->dir;

    if (d == last || is_opposite(d, last))
        return;
    if (g->queue_len < 2)
        g->queue[g->queue_len++] = d;
}

/* ------------------------------------------------------------------------- */
/* Boosters                                                                  */
/* ------------------------------------------------------------------------- */

/* [AI] Choose a booster with rand() and apply its effect. */
static void apply_random_booster(Game *g)
{
    Booster b = (Booster)(rand() % BOOSTER_COUNT);

    switch (b) {
    case BOOST_SPEED:
        g->speed_ticks_left = SPEED_BOOST_TICKS;
        g->events |= EV_SPEED;
        set_message(g, "Speed Booster! Hold on tight!");
        break;
    case BOOST_SHRINK:
        for (int i = 0; i < SHRINK_AMOUNT && g->length > MIN_SNAKE_LENGTH; i++)
            snake_pop_tail(g);
        g->events |= EV_SHRINK;
        set_message(g, "Size Reducer! You got shorter.");
        break;
    case BOOST_LIFE:
        if (g->lives < MAX_LIVES) {
            g->lives++;
            set_message(g, "Extra Life! +1 heart.");
        } else {
            g->score += SPECIAL_POINTS;   /* already full: convert to points   */
            set_message(g, "Lives are full: bonus points instead.");
        }
        g->events |= EV_LIFE;
        break;
    case BOOST_GHOST:
        g->ghost_ticks_left = GHOST_TICKS;
        g->events |= EV_GHOST;
        set_message(g, "Ghost! Obstacles can't stop you.");
        break;
    case BOOST_SLOW:
        g->slow_ticks_left = SLOW_TICKS;
        g->events |= EV_SLOW;
        set_message(g, "Slow-mo! Take your time.");
        break;
    case BOOSTER_COUNT:                   /* not a real booster */
        break;
    }
}

/* ------------------------------------------------------------------------- */
/* Levels, collisions, one game step                                         */
/* ------------------------------------------------------------------------- */

static void level_up_if_needed(Game *g)
{
    int new_level = 1 + g->foods_eaten / FOODS_PER_LEVEL;   /* 0-4 foods = level 1 */
    if (new_level > g->level) {
        g->level = new_level;
        spawn_obstacles(g, OBSTACLES_PER_LEVEL);
        spawn_pulses(g, PULSES_PER_LEVEL);
        g->events |= EV_LEVEL;
        set_message(g, "LEVEL UP! Faster, with more obstacles.");
    }
}

/* Would moving the head to (x, y) be fatal? The tail cell is safe because the
 * tail moves away in the same step (food never sits on the snake, so the snake
 * does not grow on that move). */
static bool is_deadly(const Game *g, int x, int y)
{
    if (!game_in_bounds(g, x, y))
        return true;
    Cell c = g->grid[y][x];
    if (c == CELL_HOLE)                           /* a vanished cell: even a ghost falls through */
        return true;
    if (g->ghost_ticks_left <= 0) {               /* a ghost passes through obstacles */
        if (c == CELL_WALL)
            return true;
        if (g->pulse_on && is_pulse_cell(g, x, y))
            return true;
    }
    if (c == CELL_SNAKE) {
        Point t = snake_tail(g);
        return !(t.x == x && t.y == y);
    }
    return false;
}

/*
 * The Demon Father snake (final level). Every step he looks at the ways he can go and
 * picks the one that is farthest from the player's head, measured as the number of moves
 * the player would need (a breadth-first search), and that does not lead into a dead end.
 * He rests on one of every BOSS3_FOE_PER steps, so the player is a little faster.
 */
static void foe_move(Game *g)
{
    int w = g->width, h = g->height;
    int *dist = malloc((size_t)(w * h) * sizeof *dist);
    int *queue = malloc((size_t)(w * h) * sizeof *queue);
    Point head = snake_head(g);
    int best_score = -1, best = -1, qh = 0, qt = 0;
    Point tail = g->foe[g->foe_len - 1];

    g->foe_clock++;
    if (dist == NULL || queue == NULL || g->foe_clock % BOSS3_FOE_PER >= BOSS3_FOE_MOVES) {
        free(dist);
        free(queue);
        return;
    }
    for (int i = 0; i < w * h; i++)
        dist[i] = -1;
    dist[head.y * w + head.x] = 0;
    queue[qt++] = head.y * w + head.x;
    while (qh < qt) {                               /* distance from the player's head to every free cell */
        int cur = queue[qh++];

        for (int d = 0; d < 4; d++) {
            Point dd = dir_delta((Dir)d);
            int nx = cur % w + dd.x, ny = cur / w + dd.y;

            if (!game_in_bounds(g, nx, ny) || dist[ny * w + nx] >= 0)
                continue;
            if (g->grid[ny][nx] != CELL_EMPTY && g->grid[ny][nx] != CELL_FOE)
                continue;
            dist[ny * w + nx] = dist[cur] + 1;
            queue[qt++] = ny * w + nx;
        }
    }
    for (int d = 0; d < 4; d++) {
        Point dd = dir_delta((Dir)d);
        int nx = g->foe[0].x + dd.x, ny = g->foe[0].y + dd.y;
        int open = 0, score;

        if ((d + 2) % 4 == (int)g->foe_dir || !game_in_bounds(g, nx, ny))
            continue;
        if (g->grid[ny][nx] != CELL_EMPTY && !(nx == tail.x && ny == tail.y))
            continue;
        for (int e = 0; e < 4; e++) {               /* how many ways out would he have afterwards? */
            Point ee = dir_delta((Dir)e);

            if (game_in_bounds(g, nx + ee.x, ny + ee.y) && g->grid[ny + ee.y][nx + ee.x] == CELL_EMPTY)
                open++;
        }
        score = ((dist[ny * w + nx] < 0) ? 200 : dist[ny * w + nx]) * 4 + open * 3 + rand() % 3;
        if (open == 0)
            score -= 100;                            /* a dead end */
        if (score > best_score) {
            best_score = score;
            best = d;
        }
    }
    if (best >= 0) {                                 /* move: the tail cell is freed, the new head cell is taken */
        Point dd = dir_delta((Dir)best);

        g->grid[tail.y][tail.x] = CELL_EMPTY;
        for (int i = g->foe_len - 1; i > 0; i--)
            g->foe[i] = g->foe[i - 1];
        g->foe[0] = (Point){ g->foe[0].x + dd.x, g->foe[0].y + dd.y };
        g->foe_dir = (Dir)best;
        for (int i = 0; i < g->foe_len; i++)
            g->grid[g->foe[i].y][g->foe[i].x] = CELL_FOE;
    }
    free(dist);
    free(queue);
}

/*
 * [AI] Called when the next cell is deadly. With a spare life the snake
 * "bounces": it turns to the left or right if that direction is safe.
 * Returns true if the snake survived.
 */
static bool try_bounce(Game *g)
{
    if (g->lives <= 1)
        return false;

    Point head = snake_head(g);
    Dir options[2] = { (Dir)((g->dir + 1) % 4), (Dir)((g->dir + 3) % 4) };

    for (int i = 0; i < 2; i++) {
        Point d = dir_delta(options[i]);
        if (!is_deadly(g, head.x + d.x, head.y + d.y)) {
            g->dir = options[i];
            g->queue_len = 0;             /* old queued turns no longer make sense */
            g->lives--;
            g->events |= EV_BOUNCE;
            set_message(g, "Ouch! You lost a life and bounced away.");
            return true;
        }
    }
    return false;                         /* boxed in: even a spare life can't help */
}

/* Advance the game by one move. */
void game_step(Game *g)
{
    g->events = 0;
    if (g->state != STATE_RUNNING)
        return;

    /* Use the oldest queued turn (if any) as the direction for this move. */
    if (g->queue_len > 0) {
        g->dir = g->queue[0];
        g->queue[0] = g->queue[1];
        g->queue_len--;
    }

    Point head = snake_head(g);
    g->event_cell = head;
    Point d = dir_delta(g->dir);
    int nx = head.x + d.x;
    int ny = head.y + d.y;

    if (is_deadly(g, nx, ny)) {
        if (!try_bounce(g)) {
            g->state = STATE_LOST;
            g->events |= EV_DIE;
            set_message(g, "You crashed!");
        }
        return;                           /* no movement on a bounce turn      */
    }

    Cell target = g->grid[ny][nx];
    bool ate = (target == CELL_FOOD || target == CELL_SPECIAL);
    bool sword = (target == CELL_SWORD);
    bool letter = (target == CELL_LETTER);

    if (!ate && !sword && !letter)
        snake_pop_tail(g);                /* normal move: tail follows head     */
    snake_push_head(g, (Point){ nx, ny });
    g->event_cell = (Point){ nx, ny };

    if (g->speed_ticks_left > 0) {
        g->speed_ticks_left--;
        if (g->speed_ticks_left == 0)
            set_message(g, "Speed boost ended.");
    }
    if (g->ghost_ticks_left > 0) {
        g->ghost_ticks_left--;
        if (g->ghost_ticks_left == 0)
            set_message(g, "Ghost mode ended.");
    }
    if (g->slow_ticks_left > 0) {
        g->slow_ticks_left--;
        if (g->slow_ticks_left == 0)
            set_message(g, "Slow-mo ended.");
    }

    if (target == CELL_FOE) {             /* final level: the snake touched the Demon Father */
        g->state = STATE_WON;
        g->events |= EV_WIN | EV_CAUGHT;
        set_message(g, "You caught the Demon Father!");
        return;
    }
    if (sword) {                          /* boss level: every sword hurts the Demon King */
        char text[64];

        g->swords_left--;
        g->score += SWORD_POINTS * g->score_mult;
        g->events |= EV_SWORD;
        snprintf(text, sizeof text, "Sword! %d left to defeat the Demon King.", g->swords_left);
        set_message(g, text);
        if (g->swords_left <= 0) {
            g->state = STATE_WON;
            g->events |= EV_WIN;
            set_message(g, "The Demon King is defeated!");
        }
        return;
    }
    if (letter) {                         /* boss level 2: every letter hurts the Demon Engineer */
        char text[64];
        int idx = game_letter_at(g, nx, ny);

        if (idx >= 0)
            g->letter_got[idx] = true;
        g->letters_left--;
        g->score += LETTER_POINTS * g->score_mult;
        g->events |= EV_LETTER;
        snprintf(text, sizeof text, "Letter %c! %d left to defeat the Demon Engineer.",
                 (idx >= 0) ? BOSS2_WORD[idx] : '?', g->letters_left);
        set_message(g, text);
        if (g->letters_left <= 0) {
            g->state = STATE_WON;
            g->events |= EV_WIN;
            set_message(g, "PROGRAMMING complete! The Demon Engineer is defeated!");
        }
        return;
    }
    if (ate) {
        g->foods_eaten++;
        g->score += (target == CELL_SPECIAL ? SPECIAL_POINTS : FOOD_POINTS) * g->level * g->score_mult;
        g->events |= (target == CELL_SPECIAL) ? EV_SPECIAL : EV_EAT;
        if (target == CELL_SPECIAL)
            apply_random_booster(g);
        else
            set_message(g, "Yum!");
        level_up_if_needed(g);
        if (g->foods_eaten >= WIN_FOODS) {
            g->state = STATE_WON;
            g->events |= EV_WIN;
            set_message(g, "You ate everything. You win!");
            return;
        }
        spawn_food(g);
    }
    if (g->boss_kind == 3)
        foe_move(g);                      /* the Demon Father runs on */
}

/* ------------------------------------------------------------------------- */
/* Start of a round                                                          */
/* ------------------------------------------------------------------------- */

/* Clear the map and reset every per-game value (the map must already be allocated). */
static void reset_common(Game *g)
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
    g->ghost_ticks_left = 0;
    g->slow_ticks_left = 0;
    g->score_mult = 1;
    g->base_tick_ms = BASE_TICK_MS;
    g->boss_level = false;
    g->boss_kind = 0;
    g->swords_left = 0;
    g->swords_total = 0;
    g->letters_left = 0;
    g->letters_total = 0;
    g->foe_len = 0;
    g->foe_dir = DIR_LEFT;
    g->foe_clock = 0;
    g->holes = 0;
    memset(g->letter_got, 0, sizeof g->letter_got);
    g->pulse_count = 0;
    g->pulse_on = false;
    g->events = 0;
}

/* Start a normal round. */
void game_reset(Game *g)
{
    reset_common(g);
    set_message(g, "Good luck!");

    snake_init(g);
    spawn_obstacles(g, g->width * g->height / 50);
    spawn_pulses(g, PULSES_START);
    spawn_food(g);
}

/* Place the swords of the boss level (at least 3 cells away from the snake). */
static void spawn_swords(Game *g, int count)
{
    for (int i = 0; i < count; i++) {
        Point p;
        if (!pick_empty_cell(g, 3, &p))
            return;
        g->grid[p.y][p.x] = CELL_SWORD;
        g->swords_total++;
        g->swords_left++;
    }
}

void game_reset_boss(Game *g)
{
    reset_common(g);
    g->boss_level = true;
    g->boss_kind = 1;
    g->lives = BOSS_LIVES;
    set_message(g, "Collect ALL the swords to defeat the Demon King!");

    snake_init(g);
    spawn_obstacles(g, g->width * g->height / 60);
    spawn_pulses(g, BOSS_PULSES);
    spawn_swords(g, BOSS_SWORDS);
}

/* Which letter of PROGRAMMING lies in cell (x, y)? Several letters are equal (R, M, G twice), so we
 * look the cell up in letter_pos instead of reading the letter from the map. */
int game_letter_at(const Game *g, int x, int y)
{
    for (int i = 0; i < g->letters_total; i++)
        if (!g->letter_got[i] && g->letter_pos[i].x == x && g->letter_pos[i].y == y)
            return i;
    return -1;
}

/* Scatter the letters of PROGRAMMING at random cells (at least 3 cells away from the snake). */
static void spawn_letters(Game *g)
{
    for (int i = 0; i < BOSS2_LETTERS; i++) {
        Point p;
        if (!pick_empty_cell(g, 3, &p))
            return;
        g->grid[p.y][p.x] = CELL_LETTER;
        g->letter_pos[i] = p;
        g->letters_total++;
        g->letters_left++;
    }
}

void game_reset_boss2(Game *g)
{
    reset_common(g);
    g->boss_level = true;
    g->boss_kind = 2;
    g->lives = BOSS_LIVES;
    set_message(g, "Collect ALL the letters of PROGRAMMING!");

    snake_init(g);
    spawn_obstacles(g, g->width * g->height / 60);
    spawn_pulses(g, BOSS_PULSES);
    spawn_letters(g);
}

/* True if every cell that is not a hole can still be reached from the snake's head. */
static bool floor_is_connected(const Game *g)
{
    int w = g->width, h = g->height, total = 0, seen = 0, qh = 0, qt = 0;
    Point head = snake_head(g);
    char *mark = calloc((size_t)(w * h), 1);
    int *queue = malloc((size_t)(w * h) * sizeof *queue);

    if (mark == NULL || queue == NULL) {
        free(mark);
        free(queue);
        return false;
    }
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            if (g->grid[y][x] != CELL_HOLE)
                total++;
    mark[head.y * w + head.x] = 1;
    queue[qt++] = head.y * w + head.x;
    while (qh < qt) {
        int cur = queue[qh++];

        seen++;
        for (int d = 0; d < 4; d++) {
            Point dd = dir_delta((Dir)d);
            int nx = cur % w + dd.x, ny = cur / w + dd.y;

            if (game_in_bounds(g, nx, ny) && !mark[ny * w + nx] && g->grid[ny][nx] != CELL_HOLE) {
                mark[ny * w + nx] = 1;
                queue[qt++] = ny * w + nx;
            }
        }
    }
    free(mark);
    free(queue);
    return seen == total;
}

/* Make a random number of cells vanish: at least 1/BOSS3_HOLE_MIN_DIV and at most 1/BOSS3_HOLE_DIV of all cells. */
static void spawn_holes(Game *g)
{
    int cells = g->width * g->height;
    int hi = cells / BOSS3_HOLE_DIV, lo = cells / BOSS3_HOLE_MIN_DIV;
    int want;

    if (lo < 1)
        lo = 1;
    if (hi < lo)
        hi = lo;
    want = lo + rand() % (hi - lo + 1);
    for (int i = 0; i < want; i++) {
        for (int tries = 0; tries < 40; tries++) {      /* never cut the floor into pieces */
            Point p;

            if (!pick_empty_cell(g, 3, &p))
                return;
            g->grid[p.y][p.x] = CELL_HOLE;
            if (floor_is_connected(g)) {
                g->holes++;
                break;
            }
            g->grid[p.y][p.x] = CELL_EMPTY;
        }
    }
}

/* The Demon Father starts as far from the snake as possible, lying in a straight line. */
static void spawn_foe(Game *g)
{
    Point head = snake_head(g);
    int best = -1, bx = 0, by = 0, bd = 0;

    for (int len = BOSS3_FOE_LEN; len >= 3 && best < 0; len--) {
        for (int y = 0; y < g->height; y++)
            for (int x = 0; x < g->width; x++)
                for (int d = 0; d < 4; d++) {
                    Point dd = dir_delta((Dir)d);
                    bool ok = true;

                    for (int i = 0; i < len && ok; i++) {            /* head at (x, y), body behind him */
                        int cx = x - dd.x * i, cy = y - dd.y * i;

                        ok = game_in_bounds(g, cx, cy) && g->grid[cy][cx] == CELL_EMPTY;
                    }
                    if (ok && manhattan((Point){ x, y }, head) > best) {
                        best = manhattan((Point){ x, y }, head);
                        bx = x;
                        by = y;
                        bd = d;
                    }
                }
        if (best >= 0)
            g->foe_len = len;
    }
    if (best < 0)
        return;
    {
        Point dd = dir_delta((Dir)bd);

        g->foe_dir = (Dir)bd;
        for (int i = 0; i < g->foe_len; i++) {
            g->foe[i] = (Point){ bx - dd.x * i, by - dd.y * i };
            g->grid[g->foe[i].y][g->foe[i].x] = CELL_FOE;
        }
    }
}

void game_reset_boss3(Game *g)
{
    reset_common(g);
    g->boss_level = true;
    g->boss_kind = 3;
    g->lives = 1;                           /* one mistake and it is over */
    set_message(g, "Catch the Demon Father! Walls and holes are deadly.");

    snake_init(g);
    spawn_holes(g);
    spawn_foe(g);
}
