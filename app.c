/*
 * app.c - menu, game loop and screens. See app.h.
 *
 * AI DISCLOSURE: written with the help of Claude (Anthropic).
 */
#include "app.h"

#include "boss.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(PLATFORM_WEB)
#include <emscripten/emscripten.h>
#endif

#define HIGHSCORE_FILE "snake_highscore.txt"
#define MAX_STEPS_PER_FRAME 3       /* never run more moves than this in one frame */
#define MAX_STEPS_PER_BEAT  8       /* the snake never moves more often than this per beat */
#define BOSS_FIRE_SEC       0.8f    /* the boss level's fire switches on / off this often (no beat needed) */
#define OFFSET_STEP_MS      10
#define OFFSET_MAX_MS       300

/* ------------------------------------------------------------------------- */
/* High score storage                                                        */
/* ------------------------------------------------------------------------- */

#if defined(PLATFORM_WEB)

/* In a browser a file would vanish on reload, so use localStorage instead. */
static int highscore_load(void)
{
    return EM_ASM_INT({
        try { return parseInt(localStorage.getItem('neon_snake_high') || '0', 10) || 0; }
        catch (e) { return 0; }
    });
}

static void highscore_save(int value)
{
    EM_ASM({
        try { localStorage.setItem('neon_snake_high', String($0)); } catch (e) {}
    }, value);
}

#else

static int highscore_load(void)
{
    int value = 0;
    FILE *f = fopen(HIGHSCORE_FILE, "r");
    if (f == NULL)
        return 0;
    if (fscanf(f, "%d", &value) != 1 || value < 0)
        value = 0;
    fclose(f);
    return value;
}

static void highscore_save(int value)
{
    FILE *f = fopen(HIGHSCORE_FILE, "w");
    if (f == NULL)
        return;
    fprintf(f, "%d\n", value);
    fclose(f);
}

#endif

/* ------------------------------------------------------------------------- */
/* Starting and finishing a game                                             */
/* ------------------------------------------------------------------------- */

static void free_game(App *app)
{
    if (app->saved_ready) {             /* the parked normal game (boss level was running) */
        game_destroy(&app->saved_game);
        app->saved_ready = false;
    }
    if (app->game_ready) {
        game_destroy(&app->game);
        app->game_ready = false;
    }
}

static void start_game(App *app, int width, int height)
{
    free_game(app);                     /* map from the previous round, if any */
    if (!game_create(&app->game, width, height)) {
        snprintf(app->error, sizeof app->error, "Out of memory. Try a smaller map.");
        return;
    }
    app->game_ready = true;
    app->game.high_score = app->high_score;
    game_reset(&app->game);
    game_set_speed(&app->game, app->speed);
    fx_reset(&app->fx);
    rhythm_reset(&app->rhythm);
    app->fx.judge = JUDGE_NONE;
    if (app->song_choice == 0)                                       /* "Random": a new song every game */
        app->play_song = PLAY_SONG_FIRST + rand() % PLAY_SONG_COUNT;
    else
        app->play_song = PLAY_SONG_FIRST + app->song_choice - 1;
    app->step_ready = false;
    app->new_record = false;
    app->boss_done = false;
    app->boss2_done = false;
    app->boss3_done = false;
    app->error[0] = '\0';
    app->screen = SCREEN_PLAY;
}

static void finish_game(App *app)
{
    Game *g = &app->game;

    if (g->score > app->high_score) {
        app->high_score = g->score;
        g->high_score = g->score;
        app->new_record = true;
        highscore_save(app->high_score);
    }
    app->screen = SCREEN_OVER;
}

/* ------------------------------------------------------------------------- */
/* Menu                                                                      */
/* ------------------------------------------------------------------------- */

#define MENU_ROWS 5                 /* width, height, song, skin, speed */

/* UP / DOWN on the active row: change the number or cycle through the choices. */
static void menu_change_value(App *app, int delta)
{
    if (app->field == 2) {          /* song: 0 = random, then each play song */
        app->song_choice = (app->song_choice + delta + PLAY_SONG_COUNT + 1) % (PLAY_SONG_COUNT + 1);
        return;
    }
    if (app->field == 4) {
        app->speed = (app->speed + delta + SPEED_COUNT) % SPEED_COUNT;
        return;
    }
    if (app->field == 3) {
        app->skin = (app->skin + delta + SKIN_COUNT) % SKIN_COUNT;
        return;
    }

    int lo = MIN_SIZE;
    int hi = (app->field == 0) ? MAX_WIDTH : MAX_HEIGHT;
    int v = atoi(app->text[app->field]);

    if (app->text[app->field][0] == '\0')
        v = lo;
    v += delta;
    if (v < lo) v = lo;
    if (v > hi) v = hi;
    snprintf(app->text[app->field], sizeof app->text[0], "%d", v);
}

static void menu_try_start(App *app)
{
    int w = atoi(app->text[0]);
    int h = atoi(app->text[1]);

    if (app->text[0][0] == '\0' || w < MIN_SIZE || w > MAX_WIDTH) {
        snprintf(app->error, sizeof app->error, "Width must be a number from %d to %d.", MIN_SIZE, MAX_WIDTH);
        app->field = 0;
    } else if (app->text[1][0] == '\0' || h < MIN_SIZE || h > MAX_HEIGHT) {
        snprintf(app->error, sizeof app->error, "Height must be a number from %d to %d.", MIN_SIZE, MAX_HEIGHT);
        app->field = 1;
    } else {
        start_game(app, w, h);
    }
}

static void menu_update(App *app, const Input *in)
{
    char dummy[4] = "";             /* typing has no effect on the song, skin and speed rows */
    char *box = (app->field < 2) ? app->text[app->field] : dummy;
    size_t len = strlen(box);

    if (in->digit >= 0 && app->field < 2) {
        if (len >= 2) {                 /* box is full: start typing again */
            box[0] = '\0';
            len = 0;
        }
        box[len] = (char)('0' + in->digit);
        box[len + 1] = '\0';
        app->error[0] = '\0';
    }
    if (in->backspace && len > 0)
        box[len - 1] = '\0';
    if (in->tab || in->right)           /* LEFT / RIGHT / TAB: switch box */
        app->field = (app->field + 1) % MENU_ROWS;
    if (in->left)
        app->field = (app->field + MENU_ROWS - 1) % MENU_ROWS;
    if (in->up)                         /* UP / DOWN: change the value */
        menu_change_value(app, +1);
    if (in->down)
        menu_change_value(app, -1);
    if (in->enter)
        menu_try_start(app);
    else if (in->help)
        app->screen = SCREEN_HELP;
}

/* ------------------------------------------------------------------------- */
/* Playing                                                                   */
/* ------------------------------------------------------------------------- */

/* Turn the EV_* flags of one move into particles and screen shake. */
static void show_effects(App *app)
{
    Game *g = &app->game;
    Layout l = layout_compute(g);

    if (g->events & EV_EAT)
        fx_burst(&app->fx, &l, g->event_cell, (Color){ 255, 90, 120, 255 }, 14);
    if (g->events & EV_SPECIAL)
        fx_burst(&app->fx, &l, g->event_cell, (Color){ 200, 110, 255, 255 }, 26);
    if (g->events & EV_SWORD)
        fx_burst(&app->fx, &l, g->event_cell, (Color){ 255, 225, 120, 255 }, 24);
    if (g->events & EV_SPEED)
        fx_burst(&app->fx, &l, g->event_cell, (Color){ 255, 190, 60, 255 }, 20);
    if (g->events & EV_LIFE)
        fx_burst(&app->fx, &l, g->event_cell, (Color){ 255, 80, 140, 255 }, 20);
    if (g->events & EV_GHOST)
        fx_burst(&app->fx, &l, g->event_cell, (Color){ 190, 245, 255, 255 }, 24);
    if (g->events & EV_SLOW)
        fx_burst(&app->fx, &l, g->event_cell, (Color){ 120, 150, 255, 255 }, 20);
    if (g->events & EV_LEVEL) {
        fx_burst(&app->fx, &l, g->event_cell, (Color){ 120, 230, 255, 255 }, 30);
        app->fx.shake = 0.25f;
    }
    if (g->events & EV_BOUNCE) {
        fx_burst(&app->fx, &l, g->event_cell, (Color){ 255, 160, 60, 255 }, 24);
        app->fx.shake = 0.6f;
    }
    if (g->events & EV_DIE) {
        fx_burst(&app->fx, &l, g->event_cell, (Color){ 255, 70, 70, 255 }, 50);
        app->fx.shake = 1.0f;
    }
}

/* How many moves the snake makes per beat: its normal move delay, rounded to a whole number. */
static int steps_per_beat(const App *app)
{
    int tick = game_tick_ms(&app->game);
    int steps = (int)(app->beat.beat_sec * 1000.0f / (float)tick + 0.5f);

    if (steps < 1) steps = 1;
    if (steps > MAX_STEPS_PER_BEAT) steps = MAX_STEPS_PER_BEAT;
    return steps;
}

/* Judge one direction-key press against the beat, then show and score the result. */
static void judge_press(App *app)
{
    Judge j = rhythm_judge(&app->rhythm, app->beat.pos, app->beat.beat_sec);

    game_add_bonus(&app->game, rhythm_bonus(&app->rhythm, j));
    app->fx.judge = j;
    app->fx.judge_timer = 0.5f;
    if (j == JUDGE_PERFECT) {
        sfx_play_hit(&app->sfx, true);
        fx_burst_at(&app->fx, BAR_HIT_X, BAR_HIT_Y, (Color){ 255, 225, 100, 255 }, 16);
    } else if (j == JUDGE_GOOD) {
        sfx_play_hit(&app->sfx, false);
        fx_burst_at(&app->fx, BAR_HIT_X, BAR_HIT_Y, (Color){ 120, 255, 170, 255 }, 8);
    }
}

/* ------------------------------------------------------------------------- */
/* Hidden boss level                                                         */
/* ------------------------------------------------------------------------- */

static bool story_is_intro(StoryKind kind)
{
    return kind == STORY_INTRO || kind == STORY2_INTRO || kind == STORY3_INTRO;
}

/* Show a story: the intro starts with the WARNING animation (page -1), the others with page 0. */
static void story_start(App *app, StoryKind kind)
{
    app->story = kind;
    app->story_page = story_is_intro(kind) ? -1 : 0;
    app->page_time = 0.0f;
    app->story_time = 0.0f;
    app->cue_clock = 0.0f;
    app->screen = story_is_intro(kind) ? SCREEN_BOSS_INTRO : SCREEN_BOSS_END;
    if (story_is_intro(kind))
        sfx_play_cue(&app->sfx, CUE_WARNING);
}

static void boss_return(App *app);

/* The story is over (read to the end, or SKIP was pressed). */
static void story_finish(App *app)
{
    if (story_is_intro(app->story)) {
        app->screen = SCREEN_PLAY;              /* the fight begins */
        app->step_ready = false;
    } else {
        boss_return(app);
    }
}

/* Turn the page cues of boss.c into sounds. */
static void story_play_cue(App *app, int cue)
{
    if (cue == BOSS_CUE_ROAR)         sfx_play_cue(&app->sfx, CUE_ROAR);
    else if (cue == BOSS_CUE_SWORD)   sfx_play_cue(&app->sfx, CUE_SWORD_FALL);
    else if (cue == BOSS_CUE_SLASH)   sfx_play_cue(&app->sfx, CUE_SLASH);
    else if (cue == BOSS_CUE_VICTORY) sfx_play_cue(&app->sfx, CUE_FANFARE);
    else if (cue == BOSS_CUE_GLITCH)  sfx_play_cue(&app->sfx, CUE_GLITCH);
    else if (cue == BOSS_CUE_KEY)     sfx_play_cue(&app->sfx, CUE_KEY);
}

/*
 * One frame of a story. ENTER shows the rest of the sentence, and when the whole
 * sentence is visible ENTER goes to the next page. SKIP (button, click or Esc) ends the story.
 */
static void story_update(App *app, const Input *in)
{
    float dt = app->frame_dt;

    app->story_time += dt;
    if (in->back || (in->click && boss_skip_hit(in->mouse_x, in->mouse_y))) {
        if (story_is_intro(app->story) && app->story_page < boss_story_pages(app->story)) {
            app->story_page = boss_story_pages(app->story);     /* skip the film, but still show the mission */
            app->page_time = 0.0f;
        } else {
            story_finish(app);
        }
        return;
    }
    if (app->story_page < 0) {                  /* the WARNING animation runs by itself */
        if (app->story_time >= BOSS_WARNING_SEC) {
            app->story_page = 0;
            app->page_time = 0.0f;
            app->cue_clock = 0.0f;
        }
        return;
    }
    app->page_time += dt;
    if (app->story_page >= boss_story_pages(app->story)) {   /* the mission page after the last sentence */
        if (in->enter)
            story_finish(app);
        return;
    }
    story_play_cue(app, boss_story_cue(app->story, app->story_page, app->cue_clock, app->page_time));
    app->cue_clock = app->page_time;

    if (in->enter) {
        int len = boss_story_text_len(app->story, app->story_page);
        float full = (float)len / BOSS_TYPE_CPS;

        if (app->page_time < full) {            /* sentence still typing: show it all */
            app->page_time = full;
        } else if (app->story_page + 1 < boss_story_pages(app->story) || story_is_intro(app->story)) {
            app->story_page++;                  /* for an intro, one page past the last sentence = mission page */
            app->page_time = 0.0f;
            app->cue_clock = 0.0f;
        } else {
            story_finish(app);
        }
    }
}

/*
 * The score reached BOSS_SCORE: park the normal game in saved_game and build
 * the Demon King's arena in `game`. Everything else (rendering, rhythm, input)
 * keeps working on `game`, it just happens to be the arena now.
 */
static void boss_begin(App *app, int kind)
{
    int min_w = (kind == 3) ? BOSS3_MIN_W : BOSS_MIN_W;
    int min_h = (kind == 3) ? BOSS3_MIN_H : BOSS_MIN_H;
    int w = (app->game.width < min_w) ? min_w : app->game.width;
    int h = (app->game.height < min_h) ? min_h : app->game.height;
    Game arena;

    if (kind == 3)
        app->boss3_done = true;                 /* each boss is offered once per run, even if it fails below */
    else if (kind == 2)
        app->boss2_done = true;
    else
        app->boss_done = true;
    if (!game_create(&arena, w, h))
        return;                                 /* out of memory: just keep playing */
    app->saved_game = app->game;
    app->saved_ready = true;
    app->game = arena;
    if (kind == 3)
        game_reset_boss3(&app->game);
    else if (kind == 2)
        game_reset_boss2(&app->game);
    else
        game_reset_boss(&app->game);
    app->boss_kind = kind;
    game_set_speed(&app->game, app->speed);
    app->game.high_score = app->saved_game.high_score;
    app->game.score = app->saved_game.score;     /* the score carries on into the arena */

    app->boss_won = false;
    story_start(app, (kind == 3) ? STORY3_INTRO : (kind == 2) ? STORY2_INTRO : STORY_INTRO);
}

/* The boss arena ended (all swords collected, or the snake died). */
static void boss_finish(App *app)
{
    app->boss_won = (app->game.state == STATE_WON);
    if (app->boss_kind == 3)
        story_start(app, app->boss_won ? STORY3_WIN : STORY3_LOSE);
    else if (app->boss_kind == 2)
        story_start(app, app->boss_won ? STORY2_WIN : STORY2_LOSE);
    else
        story_start(app, app->boss_won ? STORY_WIN : STORY_LOSE);
}

/* Throw the arena away and go on with the parked normal game. */
static void boss_return(App *app)
{
    int total = app->game.score;                /* includes the swords and rhythm bonus of the arena */
    int gained;

    game_destroy(&app->game);
    app->game = app->saved_game;
    app->saved_ready = false;
    app->game.score = total;
    if (app->boss_kind == 3) {                  /* the final level ends the whole game: show the results */
        if (app->boss_won)
            app->game.score += BOSS3_REWARD;
        app->game.state = app->boss_won ? STATE_WON : STATE_LOST;
        snprintf(app->game.message, sizeof app->game.message, app->boss_won ? "You caught the Demon Father! All levels cleared!"
                                                                            : "The Demon Father won this time. Try again!");
        finish_game(app);
        return;
    }
    if (app->boss_won) {
        app->game.score += (app->boss_kind == 2) ? BOSS2_REWARD : BOSS_REWARD;
        if (app->game.lives < MAX_LIVES)
            app->game.lives++;
        gained = app->game.score - app->saved_game.score;
        snprintf(app->game.message, sizeof app->game.message, (app->boss_kind == 2) ? "Legend! The Demon Engineer is gone. +%d points!"
                                                                                    : "Hero! The Demon King is gone. +%d points!", gained);
    } else {
        snprintf(app->game.message, sizeof app->game.message, (app->boss_kind == 2) ? "You escaped the Demon Engineer's server room."
                                                                                    : "You escaped the Demon King's land.");
    }
    app->screen = SCREEN_PLAY;
    app->step_ready = false;
}

/* One move of the snake plus its sound and effects. Returns false when the round just ended. */
static bool step_once(App *app)
{
    Game *g = &app->game;

    game_step(g);
    sfx_play_events(&app->sfx, g->events);
    show_effects(app);
    if (g->state != STATE_RUNNING) {
        if (g->boss_level)
            boss_finish(app);
        else
            finish_game(app);
        return false;
    }
    return true;
}

/*
 * The snake moves in time with the music. Every beat is cut into `steps`
 * equal slots, and the snake makes one move each time the song enters a new
 * slot. So a key pressed exactly on the beat turns the snake exactly on the beat.
 */
static void advance_snake(App *app)
{
    int steps = steps_per_beat(app);
    int slot = (int)floorf(app->beat.abs * (float)steps);

    if (!app->step_ready || steps != app->last_steps || slot < app->last_slot) {
        app->step_ready = true;             /* (re)synchronize without moving */
        app->last_steps = steps;
        app->last_slot = slot;
        return;
    }
    for (int n = 0; n < MAX_STEPS_PER_FRAME && app->last_slot < slot; n++) {
        app->last_slot++;
        if (!step_once(app))
            return;
    }
    app->last_slot = slot;                  /* never try to catch up on a long delay */
}

/* The boss level has no rhythm: the snake simply moves every game_tick_ms() milliseconds. */
static void advance_snake_timed(App *app)
{
    int tick = game_tick_ms(&app->game);

    if (!app->step_ready) {                 /* first frame, or back from a pause */
        app->step_ready = true;
        app->step_accum = 0.0f;
        return;
    }
    app->step_accum += app->frame_dt * 1000.0f;
    for (int n = 0; n < MAX_STEPS_PER_FRAME && app->step_accum >= (float)tick; n++) {
        app->step_accum -= (float)tick;
        if (!step_once(app))
            return;
    }
    if (app->step_accum >= (float)tick)     /* never try to catch up on a long delay */
        app->step_accum = 0.0f;
}

static void play_update(App *app, const Input *in)
{
    Game *g = &app->game;

    if (in->pause || in->back) {
        app->screen = SCREEN_PAUSE;
        return;
    }
    bool boss = g->boss_level;              /* the boss level has no rhythm judging at all */

    if (in->up)    { if (!boss) judge_press(app); game_queue_turn(g, DIR_UP); }
    if (in->left)  { if (!boss) judge_press(app); game_queue_turn(g, DIR_LEFT); }
    if (in->down)  { if (!boss) judge_press(app); game_queue_turn(g, DIR_DOWN); }
    if (in->right) { if (!boss) judge_press(app); game_queue_turn(g, DIR_RIGHT); }

    if (boss) {                             /* fire switches by the clock, the snake moves by the clock */
        g->score_mult = 1;
        g->pulse_on = (((int)floorf(app->time / BOSS_FIRE_SEC)) & 1) == 0;
        advance_snake_timed(app);
    } else {
        /* the rhythm drives two rules: Fever doubles food points, and beat obstacles switch on every other beat */
        g->score_mult = app->rhythm.fever ? FEVER_MULT : 1;
        g->pulse_on = (((int)floorf(app->beat.abs)) & 1) == 0;
        advance_snake(app);
    }

    /* the hidden level: reaching BOSS_SCORE points wakes up the Demon King (once per run) */
    if (app->screen == SCREEN_PLAY && !app->game.boss_level && app->game.state == STATE_RUNNING) {
        if (!app->boss_done && app->game.score >= BOSS_SCORE)
            boss_begin(app, 1);
        else if (!app->boss2_done && app->game.score >= BOSS2_SCORE)
            boss_begin(app, 2);             /* the Demon King's older brother (after the first one was offered) */
        else if (!app->boss3_done && app->boss2_done && app->game.score >= BOSS3_SCORE)
            boss_begin(app, 3);             /* the Demon Father: the final level, it ends the game */
    }
}

static void over_update(App *app, const Input *in)
{
    if (in->enter) {
        app->screen = SCREEN_MENU;          /* new game: choose the map size again */
        app->error[0] = '\0';
    } else if (in->quit) {
        app->screen = SCREEN_BYE;
        app->want_quit = true;
    }
}

/* ------------------------------------------------------------------------- */
/* Music and lights                                                          */
/* ------------------------------------------------------------------------- */

/* Which song belongs to which screen (-1 = silence). */
static int song_for_screen(const App *app)
{
    Screen screen = app->screen;
    int play_song = (app->game_ready && app->game.boss_level) ? ((app->game.boss_kind == 3) ? SONG_BOSS3 : (app->game.boss_kind == 2) ? SONG_BOSS2 : SONG_BOSS) : app->play_song;

    switch (screen) {
    case SCREEN_MENU:
    case SCREEN_HELP:
    case SCREEN_OVER:
    case SCREEN_BOSS_END: return SONG_MENU;
    case SCREEN_PLAY:
    case SCREEN_PAUSE: return play_song;
    default:           return -1;
    }
}

/*
 * Keep the right song playing and work out where we are inside the beat.
 * The beat clock is "virtual": it is the time since the song started (minus the
 * player's offset), so the beat, the lights and the judging keep working even
 * when the sound is muted or no audio device exists.
 */
static void update_music_and_lights(App *app)
{
    int want = song_for_screen(app);
    bool restarted = sfx_music_loop(&app->sfx, want);
    const SongDef *def = (want >= 0) ? music_song(want) : NULL;
    float length = (def != NULL) ? music_length_sec(def) : 1.0f;

    if (want != app->song) {                    /* a new song begins now */
        app->song = want;
        app->music_origin = app->time;
        app->loop_wraps = 0;
        app->step_ready = false;
    } else if (restarted) {                     /* the song looped (or sound was switched on): re-sync */
        app->music_origin = app->time;
        app->loop_wraps++;
    } else if (def != NULL && app->time - app->music_origin >= length) {
        app->music_origin += length;            /* silent loop (muted) */
        app->loop_wraps++;
    }

    float bpm = (def != NULL) ? (float)def->bpm : 100.0f;
    float loop_beats = (def != NULL) ? (float)def->bars * 4.0f : 0.0f;
    float beats = (app->time - app->music_origin - (float)app->beat_offset_ms / 1000.0f) * bpm / 60.0f;

    app->beat.pos = beats;
    app->beat.abs = beats + (float)app->loop_wraps * loop_beats;
    app->beat.bpm = (int)bpm;
    app->beat.beat_sec = 60.0f / bpm;
    app->beat.song = (def != NULL) ? def->name : "";

    app->lights.phase = beats - floorf(beats);
    app->lights.pulse = powf(1.0f - app->lights.phase, 2.5f);

    bool in_game = (app->screen == SCREEN_PLAY || app->screen == SCREEN_PAUSE || app->screen == SCREEN_OVER
                    || app->screen == SCREEN_BOSS_END);
    float hue = 190.0f;                         /* cyan; every level shifts the color */
    if (in_game && app->game_ready)
        hue += (float)(app->game.level - 1) * 40.0f;
    if (in_game && app->game_ready && app->game.boss_level)
        hue = (app->game.boss_kind == 3) ? 285.0f : (app->game.boss_kind == 2) ? 165.0f : 350.0f;   /* the Demon King's land is red, the Engineer's is green-cyan */
    if (app->screen == SCREEN_PLAY && app->rhythm.fever && !(app->game_ready && app->game.boss_level))
        hue = app->time * 200.0f;                /* Fever: the lights cycle through all colors */
    app->lights.hue = fmodf(hue, 360.0f);
}

/* ------------------------------------------------------------------------- */
/* Public functions                                                          */
/* ------------------------------------------------------------------------- */

bool app_init(App *app)
{
    memset(app, 0, sizeof *app);
    app->speed = SPEED_NORMAL;
    app->song = -2;                             /* "nothing yet": the first update starts the clock */
    snprintf(app->text[0], sizeof app->text[0], "%d", 20);
    snprintf(app->text[1], sizeof app->text[1], "%d", 14);
    app->screen = SCREEN_MENU;
    app->high_score = highscore_load();
    fx_reset(&app->fx);
    sfx_init(&app->sfx);
    return true;
}

/* The boss level has no music beat: its fire blinks every BOSS_FIRE_SEC seconds, so draw with that clock. */
static const Beat *beat_for_drawing(const App *app, Beat *boss_beat)
{
    if (!app->game.boss_level)
        return &app->beat;
    boss_beat->pos = app->time / BOSS_FIRE_SEC;
    boss_beat->abs = boss_beat->pos;
    boss_beat->beat_sec = BOSS_FIRE_SEC;
    boss_beat->bpm = app->beat.bpm;
    boss_beat->song = app->beat.song;
    return boss_beat;
}

static void draw_screen(const App *app)
{
    char line1[96];
    Beat boss_beat;
    const Beat *beat = beat_for_drawing(app, &boss_beat);

    switch (app->screen) {
    case SCREEN_MENU:
        render_menu(app->text[0], app->text[1], app->field, app->error, app->high_score,
                    app->sfx.ready, app->sfx.muted, app->song_choice, app->skin, app->speed, app->beat_offset_ms,
                    app->time, &app->lights);
        break;
    case SCREEN_PLAY:
        render_game(&app->game, &app->fx, app->time, &app->lights, &app->rhythm, beat, app->skin);
        break;
    case SCREEN_PAUSE:
        render_game(&app->game, &app->fx, app->time, &app->lights, &app->rhythm, beat, app->skin);
        render_overlay("PAUSED", "Take a breath.", "P: resume     Q: back to menu", (Color){ 0, 220, 255, 255 }, NULL);
        break;
    case SCREEN_OVER: {
        const Game *g = &app->game;
        bool won = (g->state == STATE_WON);
        render_game(g, &app->fx, app->time, &app->lights, &app->rhythm, &app->beat, app->skin);
        snprintf(line1, sizeof line1, "Score %d   Level %d   Length %d%s", g->score, g->level, g->length,
                 app->new_record ? "   NEW HIGH SCORE!" : "");
        render_overlay(won ? "YOU WIN!" : "GAME OVER", line1,
                       "ENTER: new game     Q: quit",
                       won ? (Color){ 120, 255, 170, 255 } : (Color){ 255, 90, 110, 255 }, &app->rhythm);
        break;
    }
    case SCREEN_BOSS_INTRO:
    case SCREEN_BOSS_END:
        if (app->story_page < 0)
            boss_draw_warning(app->story_time, (app->story == STORY3_INTRO) ? 3 : (app->story == STORY2_INTRO) ? 2 : 1);
        else if (app->story_page >= boss_story_pages(app->story))
            boss_draw_briefing((app->story == STORY3_INTRO) ? 3 : (app->story == STORY2_INTRO) ? 2 : 1, app->page_time);
        else
            boss_draw_story(app->story, app->story_page, app->page_time, app->story_time,
                            (int)(app->page_time * BOSS_TYPE_CPS));
        break;
    case SCREEN_BYE:
        render_bye(app->time, &app->lights);
        break;
    case SCREEN_HELP:
        render_help(app->time, &app->lights);
        break;
    }
}

void app_frame(App *app, const Input *in, float dt)
{
    app->time += dt;
    app->frame_dt = dt;
    fx_update(&app->fx, dt);

    if (in->mute)
        sfx_toggle_mute(&app->sfx);
    if (in->offset_dec && app->beat_offset_ms > -OFFSET_MAX_MS)
        app->beat_offset_ms -= OFFSET_STEP_MS;
    if (in->offset_inc && app->beat_offset_ms < OFFSET_MAX_MS)
        app->beat_offset_ms += OFFSET_STEP_MS;

    update_music_and_lights(app);           /* the beat must be known before the screen reacts to keys */

    Screen screen_before = app->screen;

    switch (app->screen) {
    case SCREEN_MENU:
        menu_update(app, in);
        break;
    case SCREEN_PLAY:
        play_update(app, in);
        break;
    case SCREEN_PAUSE:
        if (in->pause || in->back || in->enter) {
            app->screen = SCREEN_PLAY;
            app->step_ready = false;        /* the song went on while paused: re-sync the snake */
        }
        else if (in->quit)
            app->screen = SCREEN_MENU;
        break;
    case SCREEN_OVER:
        over_update(app, in);
        break;
    case SCREEN_BOSS_INTRO:
    case SCREEN_BOSS_END:
        story_update(app, in);
        break;
    case SCREEN_BYE:
        break;
    case SCREEN_HELP:                           /* any of these keys goes back to the title screen */
        if (in->help || in->back || in->enter || in->quit)
            app->screen = SCREEN_MENU;
        break;
    }
    if (app->screen != screen_before)           /* e.g. a new game just started: switch song now */
        update_music_and_lights(app);

    BeginDrawing();
    draw_screen(app);
    EndDrawing();
}

void app_shutdown(App *app)
{
    free_game(app);
    sfx_shutdown(&app->sfx);
}
