/*
 * app.c - menu, game loop and screens. See app.h.
 *
 * AI DISCLOSURE: written with the help of Claude (Anthropic).
 */
#include "app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(PLATFORM_WEB)
#include <emscripten/emscripten.h>
#endif

#define HIGHSCORE_FILE "snake_highscore.txt"
#define MAX_STEPS_PER_FRAME 3       /* never run more moves than this in one frame */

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
    fx_reset(&app->fx);
    app->acc_ms = 0.0f;
    app->new_record = false;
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

static void menu_change_value(App *app, int delta)
{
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
    char *box = app->text[app->field];
    size_t len = strlen(box);

    if (in->digit >= 0) {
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
    if (in->tab || in->up || in->down)
        app->field = 1 - app->field;
    if (in->left)
        menu_change_value(app, -1);
    if (in->right)
        menu_change_value(app, +1);
    if (in->enter)
        menu_try_start(app);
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
    if (g->events & EV_SPEED)
        fx_burst(&app->fx, &l, g->event_cell, (Color){ 255, 190, 60, 255 }, 20);
    if (g->events & EV_LIFE)
        fx_burst(&app->fx, &l, g->event_cell, (Color){ 255, 80, 140, 255 }, 20);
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

static void play_update(App *app, const Input *in, float dt)
{
    Game *g = &app->game;

    if (in->up)    game_queue_turn(g, DIR_UP);
    if (in->left)  game_queue_turn(g, DIR_LEFT);
    if (in->down)  game_queue_turn(g, DIR_DOWN);
    if (in->right) game_queue_turn(g, DIR_RIGHT);

    if (in->pause || in->back) {
        app->screen = SCREEN_PAUSE;
        return;
    }

    /* Collect time and make as many moves as are due (a few at most). */
    app->acc_ms += dt * 1000.0f;
    for (int steps = 0; steps < MAX_STEPS_PER_FRAME; steps++) {
        int tick = game_tick_ms(g);
        if (app->acc_ms < (float)tick)
            break;
        app->acc_ms -= (float)tick;

        game_step(g);
        sfx_play_events(&app->sfx, g->events);
        show_effects(app);

        if (g->state != STATE_RUNNING) {
            finish_game(app);
            return;
        }
    }
    if (app->acc_ms > 1000.0f)          /* tab was in the background: don't catch up */
        app->acc_ms = 0.0f;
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
/* Public functions                                                          */
/* ------------------------------------------------------------------------- */

bool app_init(App *app)
{
    memset(app, 0, sizeof *app);
    snprintf(app->text[0], sizeof app->text[0], "%d", 20);
    snprintf(app->text[1], sizeof app->text[1], "%d", 14);
    app->screen = SCREEN_MENU;
    app->high_score = highscore_load();
    fx_reset(&app->fx);
    sfx_init(&app->sfx);
    return true;
}

static void draw_screen(const App *app)
{
    char line1[96];

    switch (app->screen) {
    case SCREEN_MENU:
        render_menu(app->text[0], app->text[1], app->field, app->error, app->high_score,
                    app->sfx.ready, app->sfx.muted, app->time);
        break;
    case SCREEN_PLAY:
        render_game(&app->game, &app->fx, app->time);
        break;
    case SCREEN_PAUSE:
        render_game(&app->game, &app->fx, app->time);
        render_overlay("PAUSED", "Take a breath.", "P: resume     Q: back to menu", (Color){ 0, 220, 255, 255 });
        break;
    case SCREEN_OVER: {
        const Game *g = &app->game;
        bool won = (g->state == STATE_WON);
        render_game(g, &app->fx, app->time);
        snprintf(line1, sizeof line1, "Score %d   Level %d   Length %d%s", g->score, g->level, g->length,
                 app->new_record ? "   NEW HIGH SCORE!" : "");
        render_overlay(won ? "YOU WIN!" : "GAME OVER", line1,
                       "ENTER: new game     Q: quit",
                       won ? (Color){ 120, 255, 170, 255 } : (Color){ 255, 90, 110, 255 });
        break;
    }
    case SCREEN_BYE:
        render_bye(app->time);
        break;
    }
}

void app_frame(App *app, const Input *in, float dt)
{
    app->time += dt;
    fx_update(&app->fx, dt);

    if (in->mute)
        sfx_toggle_mute(&app->sfx);

    switch (app->screen) {
    case SCREEN_MENU:
        menu_update(app, in);
        break;
    case SCREEN_PLAY:
        play_update(app, in, dt);
        break;
    case SCREEN_PAUSE:
        if (in->pause || in->back || in->enter)
            app->screen = SCREEN_PLAY;
        else if (in->quit)
            app->screen = SCREEN_MENU;
        break;
    case SCREEN_OVER:
        over_update(app, in);
        break;
    case SCREEN_BYE:
        break;
    }
    sfx_music_update(&app->sfx, app->screen == SCREEN_PLAY);

    BeginDrawing();
    draw_screen(app);
    EndDrawing();
}

void app_shutdown(App *app)
{
    free_game(app);
    sfx_shutdown(&app->sfx);
}
