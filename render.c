/*
 * render.c - drawing code. See render.h.
 *
 * AI DISCLOSURE: written with the help of Claude (Anthropic). The colors,
 * layout numbers and effects were tuned by looking at screenshots.
 */
#include "render.h"

#include "boss.h"
#include "music.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define HUD_H    72      /* height of the status bar at the top      */
#define BOTTOM_H 86      /* space for the beat bar and the message line at the bottom */
#define MAX_CELL 44      /* never draw cells bigger than this        */

/* ------------------------------------------------------------------------- */
/* Small helpers                                                             */
/* ------------------------------------------------------------------------- */

static Color mix(Color a, Color b, float t)
{
    Color c;
    c.r = (unsigned char)((float)a.r + ((float)b.r - (float)a.r) * t);
    c.g = (unsigned char)((float)a.g + ((float)b.g - (float)a.g) * t);
    c.b = (unsigned char)((float)a.b + ((float)b.b - (float)a.b) * t);
    c.a = 255;
    return c;
}

static void draw_centered(const char *text, int cx, int y, int size, Color color)
{
    DrawText(text, cx - MeasureText(text, size) / 2, y, size, color);
}

/* A heart made of two circles and a triangle. */
static void draw_heart(float cx, float cy, float s, Color color)
{
    DrawCircle((int)(cx - s * 0.25f), (int)(cy - s * 0.12f), s * 0.27f, color);
    DrawCircle((int)(cx + s * 0.25f), (int)(cy - s * 0.12f), s * 0.27f, color);
    DrawTriangle((Vector2){ cx - s * 0.51f, cy - s * 0.04f },
                 (Vector2){ cx, cy + s * 0.5f },
                 (Vector2){ cx + s * 0.51f, cy - s * 0.04f }, color);
}

/* ------------------------------------------------------------------------- */
/* Layout                                                                    */
/* ------------------------------------------------------------------------- */

Layout layout_compute(const Game *g)
{
    Layout l;
    int avail_w = SCREEN_W - 40;
    int avail_h = SCREEN_H - HUD_H - BOTTOM_H;
    int cw = avail_w / g->width;
    int ch = avail_h / g->height;

    l.cell = (cw < ch) ? cw : ch;
    if (l.cell > MAX_CELL)
        l.cell = MAX_CELL;
    if (l.cell < 4)
        l.cell = 4;
    l.ox = (SCREEN_W - l.cell * g->width) / 2;
    l.oy = HUD_H + (avail_h - l.cell * g->height) / 2;
    return l;
}

/* ------------------------------------------------------------------------- */
/* Particles                                                                 */
/* ------------------------------------------------------------------------- */

static float frand(Fx *fx)      /* random number from 0 to 1 */
{
    fx->rng = fx->rng * 1664525u + 1013904223u;
    return (float)((fx->rng >> 8) & 0xFFFF) / 65535.0f;
}

void fx_reset(Fx *fx)
{
    memset(fx->particles, 0, sizeof fx->particles);
    fx->shake = 0.0f;
    fx->judge = JUDGE_NONE;
    fx->judge_timer = 0.0f;
    if (fx->rng == 0)
        fx->rng = 12345u;
}

void fx_update(Fx *fx, float dt)
{
    for (int i = 0; i < MAX_PARTICLES; i++) {
        Particle *p = &fx->particles[i];
        if (p->life <= 0.0f)
            continue;
        p->life -= dt;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->vy += 120.0f * dt;               /* a little gravity */
    }
    fx->shake -= dt * 1.6f;
    if (fx->shake < 0.0f)
        fx->shake = 0.0f;
    fx->judge_timer -= dt;
    if (fx->judge_timer < 0.0f) fx->judge_timer = 0.0f;
}

void fx_burst(Fx *fx, const Layout *l, Point cell, Color color, int count)
{
    float cx = (float)l->ox + ((float)cell.x + 0.5f) * (float)l->cell;
    float cy = (float)l->oy + ((float)cell.y + 0.5f) * (float)l->cell;

    fx_burst_at(fx, cx, cy, color, count);
}

void fx_burst_at(Fx *fx, float cx, float cy, Color color, int count)
{
    for (int n = 0; n < count; n++) {
        for (int i = 0; i < MAX_PARTICLES; i++) {
            Particle *p = &fx->particles[i];
            if (p->life > 0.0f)
                continue;
            float angle = frand(fx) * 6.2831853f;
            float speed = 60.0f + frand(fx) * 180.0f;
            p->x = cx;
            p->y = cy;
            p->vx = cosf(angle) * speed;
            p->vy = sinf(angle) * speed - 40.0f;
            p->max_life = 0.35f + frand(fx) * 0.45f;
            p->life = p->max_life;
            p->size = 2.0f + frand(fx) * 3.5f;
            p->color = color;
            break;
        }
    }
}

static void draw_particles(const Fx *fx)
{
    for (int i = 0; i < MAX_PARTICLES; i++) {
        const Particle *p = &fx->particles[i];
        if (p->life <= 0.0f)
            continue;
        float k = p->life / p->max_life;
        DrawCircle((int)p->x, (int)p->y, p->size * (0.4f + 0.6f * k), Fade(p->color, k));
    }
}

/* ------------------------------------------------------------------------- */
/* Background                                                                */
/* ------------------------------------------------------------------------- */

/* Draw a filled triangle no matter which way its corners are ordered. */
static void draw_tri(Vector2 a, Vector2 b, Vector2 c, Color color)
{
    float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);

    if (cross > 0.0f)
        DrawTriangle(a, c, b, color);       /* corners were the other way round */
    else
        DrawTriangle(a, b, c, color);
}

/*
 * Stage lights: soft colored beams that swing from the top of the screen.
 * They are drawn with ADDITIVE blending (colors add up like real light) and
 * get brighter on every beat.
 */
static void draw_beams(float time, const Lights *lt)
{
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < 5; i++) {
        float ax = (float)SCREEN_W * (0.1f + 0.2f * (float)i);
        float angle = sinf(time * 0.6f + (float)i * 1.9f) * 0.45f;     /* the beam swings */
        float spread = 0.10f + 0.04f * lt->pulse;
        float len = (float)SCREEN_H * 1.2f;
        Vector2 apex = { ax, -20.0f };
        Vector2 left = { ax + sinf(angle - spread) * len, -20.0f + cosf(angle - spread) * len };
        Vector2 right = { ax + sinf(angle + spread) * len, -20.0f + cosf(angle + spread) * len };
        Color c = ColorFromHSV(fmodf(lt->hue + (float)i * 45.0f, 360.0f), 0.75f, 1.0f);

        draw_tri(apex, left, right, Fade(c, 0.05f + 0.10f * lt->pulse));
    }
    EndBlendMode();
}

/*
 * Space background: drifting nebula clouds, three layers of scrolling stars
 * (parallax), a ringed planet, a small spiral galaxy and shooting stars.
 * Nebula and stars get brighter on every beat (lt->pulse).
 */
static void draw_space(float time, const Lights *lt)
{
    /* nebula clouds: big soft circles added together */
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < 5; i++) {
        float x = (float)SCREEN_W * (0.15f + 0.2f * (float)i) + sinf(time * 0.15f + (float)i * 2.1f) * 60.0f;
        float y = (float)SCREEN_H * (0.25f + 0.12f * (float)((i * 3) % 5)) + cosf(time * 0.12f + (float)i) * 40.0f;
        Color c = ColorFromHSV(fmodf(lt->hue + (float)i * 55.0f, 360.0f), 0.8f, 1.0f);
        for (int k = 0; k < 6; k++)
            DrawCircleV((Vector2){ x, y }, 190.0f - (float)k * 28.0f,
                        Fade(c, 0.012f + 0.006f * lt->pulse));
    }
    EndBlendMode();

    /* three star layers: far = small and slow, near = big and fast */
    for (int layer = 0; layer < 3; layer++) {
        float speed = 6.0f + 14.0f * (float)layer * (float)layer;
        int count = 40 - layer * 10;
        for (int i = 0; i < count; i++) {
            float x = fmodf((float)((i * 197 + layer * 71 + 31) % SCREEN_W) - time * speed, (float)SCREEN_W);
            if (x < 0.0f) x += (float)SCREEN_W;
            float y = (float)((i * 113 + layer * 53 + 17) % SCREEN_H);
            float a = 0.35f + 0.35f * sinf(time * 2.0f + (float)(i * 5 + layer)) + 0.2f * lt->pulse;
            DrawCircleV((Vector2){ x, y }, 0.8f + (float)layer * 0.7f, Fade(WHITE, a > 1.0f ? 1.0f : a));
        }
    }

    /* small spiral galaxy */
    {
        Vector2 gc = { 130.0f, 120.0f };
        BeginBlendMode(BLEND_ADDITIVE);
        for (int arm = 0; arm < 2; arm++)
            for (int k = 0; k < 40; k++) {
                float r = 3.0f + (float)k * 1.3f;
                float a = (float)k * 0.22f + (float)arm * 3.14159f + time * 0.25f;
                DrawCircleV((Vector2){ gc.x + cosf(a) * r, gc.y + sinf(a) * r * 0.45f },
                            1.6f, Fade((Color){ 190, 170, 255, 255 }, 0.55f * (1.0f - (float)k / 45.0f)));
            }
        DrawCircleV(gc, 7.0f, Fade((Color){ 255, 240, 200, 255 }, 0.35f));
        EndBlendMode();
    }

    /* ringed planet in the lower right, slowly bobbing */
    {
        Vector2 pc = { (float)SCREEN_W - 40.0f, 300.0f + sinf(time * 0.4f) * 6.0f };
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircleV(pc, 62.0f, Fade((Color){ 255, 150, 90, 255 }, 0.05f));
        EndBlendMode();
        DrawCircleV(pc, 44.0f, (Color){ 120, 60, 90, 255 });
        DrawCircleV((Vector2){ pc.x - 6.0f, pc.y - 6.0f }, 38.0f, (Color){ 190, 100, 90, 255 });
        DrawCircleV((Vector2){ pc.x - 13.0f, pc.y - 13.0f }, 26.0f, (Color){ 235, 150, 110, 255 });
        for (int b = -2; b <= 2; b++)       /* cloud bands */
            DrawRectangle((int)pc.x - 30, (int)pc.y + b * 12, 60, 3, Fade((Color){ 90, 40, 70, 255 }, 0.30f));
        for (int r = 0; r < 3; r++)         /* rings */
            DrawEllipseLines((int)pc.x, (int)pc.y, 76.0f + (float)r * 7.0f, 17.0f + (float)r * 2.0f,
                             Fade((Color){ 255, 220, 170, 255 }, 0.45f - 0.12f * (float)r));
    }

    /* shooting stars: one every few seconds */
    for (int s = 0; s < 3; s++) {
        float t = fmodf(time * 0.22f + (float)s * 0.37f, 1.0f);
        if (t < 0.18f) {
            float k = t / 0.18f;
            float sx = (float)((s * 331 + (int)(time * 0.22f + (float)s * 0.37f) * 197) % (SCREEN_W - 200)) + 150.0f;
            float sy = 40.0f + (float)((s * 97) % 140);
            Vector2 head = { sx + k * 220.0f, sy + k * 110.0f };
            Vector2 tail = { head.x - 70.0f, head.y - 35.0f };
            DrawLineEx(tail, head, 2.0f, Fade(WHITE, 0.7f * (1.0f - k)));
        }
    }
}

void render_background(float time, const Lights *lt)
{
    ClearBackground((Color){ 3, 4, 14, 255 });
    DrawRectangleGradientV(0, 0, SCREEN_W, SCREEN_H,
                           (Color){ 4, 5, 20, 255 }, (Color){ 22, 8, 40, 255 });
    draw_space(time, lt);
    draw_beams(time, lt);
}

/* ------------------------------------------------------------------------- */
/* In-game drawing                                                           */
/* ------------------------------------------------------------------------- */

static void hud_stat(int x, const char *label, const char *value, Color color)
{
    DrawText(label, x, 10, 14, (Color){ 150, 160, 200, 255 });
    DrawText(value, x, 28, 30, color);
}

static void draw_hud(const Game *g, float time)
{
    char text[32];

    DrawRectangle(0, 0, SCREEN_W, HUD_H - 6, (Color){ 6, 8, 24, 200 });
    DrawRectangle(0, HUD_H - 6, SCREEN_W, 2, (Color){ 0, 220, 255, 120 });

    snprintf(text, sizeof text, "%d", g->score);
    hud_stat(24, "SCORE", text, (Color){ 120, 255, 170, 255 });
    if (g->boss_level) {                    /* boss level: the Demon King's health instead of HIGH / LEVEL */
        if (g->boss_kind == 3) {
            DrawText("DEMON FATHER", 170, 10, 14, (Color){ 255, 150, 220, 255 });
            DrawText("CATCH HIM!", 170, 30, 24, Fade((Color){ 255, 220, 120, 255 }, 0.7f + 0.3f * sinf(time * 6.0f)));
        } else if (g->boss_kind == 2)
            boss_draw_hp_bar(170, 10, 250, "DEMON ENGINEER", g->letters_left, g->letters_total, time);
        else
            boss_draw_hp_bar(170, 10, 250, "DEMON KING", g->swords_left, g->swords_total, time);
    } else {
        snprintf(text, sizeof text, "%d", g->high_score);
        hud_stat(170, "HIGH", text, (Color){ 255, 215, 90, 255 });
        snprintf(text, sizeof text, "%d", g->level);
        hud_stat(316, "LEVEL", text, (Color){ 120, 200, 255, 255 });
    }
    snprintf(text, sizeof text, "%d", g->length);
    hud_stat(442, "LENGTH", text, (Color){ 230, 230, 255, 255 });
    if (g->boss_level) {
        if (g->boss_kind == 3) {
            snprintf(text, sizeof text, "%d", g->holes);
            hud_stat(580, "HOLES", text, (Color){ 210, 130, 255, 255 });
        } else if (g->boss_kind == 2) {
            snprintf(text, sizeof text, "%d/%d", g->letters_total - g->letters_left, g->letters_total);
            hud_stat(580, "LETTERS", text, (Color){ 120, 255, 200, 255 });
        } else {
            snprintf(text, sizeof text, "%d/%d", g->swords_total - g->swords_left, g->swords_total);
            hud_stat(580, "SWORDS", text, (Color){ 255, 225, 120, 255 });
        }
    } else {
        snprintf(text, sizeof text, "%d/%d", g->foods_eaten, WIN_FOODS);
        hud_stat(580, "FOOD", text, (Color){ 255, 130, 150, 255 });
    }

    DrawText("LIVES", 740, 10, 14, (Color){ 150, 160, 200, 255 });
    for (int i = 0; i < MAX_LIVES; i++) {
        Color c = (i < g->lives) ? (Color){ 255, 70, 110, 255 } : (Color){ 60, 64, 90, 255 };
        draw_heart(758.0f + (float)i * 40.0f, 46.0f, 28.0f, c);
    }

    if (g->speed_ticks_left > 0) {          /* speed boost timer bar */
        float k = (float)g->speed_ticks_left / (float)SPEED_BOOST_TICKS;
        float pulse = 0.7f + 0.3f * sinf(time * 14.0f);
        DrawRectangle(24, HUD_H - 12, 300, 4, (Color){ 60, 40, 10, 255 });
        DrawRectangle(24, HUD_H - 12, (int)(300.0f * k), 4, Fade((Color){ 255, 170, 40, 255 }, pulse));
        DrawText("SPEED", 332, HUD_H - 18, 12, (Color){ 255, 190, 80, 255 });
    }
    if (g->ghost_ticks_left > 0) {          /* ghost timer bar */
        float k = (float)g->ghost_ticks_left / (float)GHOST_TICKS;
        DrawRectangle(400, HUD_H - 12, 100, 4, (Color){ 20, 40, 50, 255 });
        DrawRectangle(400, HUD_H - 12, (int)(100.0f * k), 4, (Color){ 170, 240, 255, 255 });
        DrawText("GHOST", 506, HUD_H - 18, 12, (Color){ 170, 240, 255, 255 });
    }
    if (g->slow_ticks_left > 0) {           /* slow-mo timer bar */
        float k = (float)g->slow_ticks_left / (float)SLOW_TICKS;
        DrawRectangle(570, HUD_H - 12, 100, 4, (Color){ 20, 30, 60, 255 });
        DrawRectangle(570, HUD_H - 12, (int)(100.0f * k), 4, (Color){ 120, 150, 255, 255 });
        DrawText("SLOW", 676, HUD_H - 18, 12, (Color){ 140, 170, 255, 255 });
    }
}

static const float DIR_VEC[4][2] = { {0, -1}, {-1, 0}, {0, 1}, {1, 0} };

/* Two eyes with a white, a pupil that looks ahead and a tiny shine. */
static void draw_eyes(Dir dir, float cx, float cy, float cell)
{
    float fx = DIR_VEC[dir][0], fy = DIR_VEC[dir][1];
    float px = -fy, py = fx;                /* sideways direction */
    float r = cell * 0.15f;

    for (int side = -1; side <= 1; side += 2) {
        float ex = cx + fx * cell * 0.14f + px * (float)side * cell * 0.22f;
        float ey = cy + fy * cell * 0.14f + py * (float)side * cell * 0.22f;

        DrawCircle((int)ex, (int)ey, r + 1.0f, (Color){ 10, 20, 30, 255 });
        DrawCircle((int)ex, (int)ey, r, WHITE);
        DrawCircle((int)(ex + fx * r * 0.45f), (int)(ey + fy * r * 0.45f), r * 0.62f, (Color){ 10, 20, 30, 255 });
        DrawCircle((int)(ex + fx * r * 0.2f - px * r * 0.2f), (int)(ey + fy * r * 0.2f - py * r * 0.2f), r * 0.2f, WHITE);
    }
}

/* A forked tongue that flicks out of the head every second or so. */
static void draw_tongue(Dir dir, float cx, float cy, float cell, float time)
{
    float fx = DIR_VEC[dir][0], fy = DIR_VEC[dir][1];
    float px = -fy, py = fx;
    float ph = fmodf(time * 1.3f, 1.0f);
    float len;
    Vector2 base, tip;
    Color red = (Color){ 255, 70, 100, 255 };

    if (ph < 0.7f)
        return;
    len = cell * 0.55f * sinf((ph - 0.7f) / 0.3f * 3.14159f);
    base = (Vector2){ cx + fx * cell * 0.46f, cy + fy * cell * 0.46f };
    tip = (Vector2){ base.x + fx * len, base.y + fy * len };
    DrawLineEx(base, tip, 2.0f, red);
    DrawLineEx(tip, (Vector2){ tip.x + fx * cell * 0.1f + px * cell * 0.1f, tip.y + fy * cell * 0.1f + py * cell * 0.1f }, 2.0f, red);
    DrawLineEx(tip, (Vector2){ tip.x + fx * cell * 0.1f - px * cell * 0.1f, tip.y + fy * cell * 0.1f - py * cell * 0.1f }, 2.0f, red);
}

static void draw_cell_contents(const Game *g, const Layout *l, int x, int y, float time)
{
    float cell = (float)l->cell;
    float px = (float)(l->ox + x * l->cell);
    float py = (float)(l->oy + y * l->cell);
    float cx = px + cell / 2.0f;
    float cy = py + cell / 2.0f;

    switch (g->grid[y][x]) {
    case CELL_WALL: {
        Rectangle r = { px + cell * 0.06f, py + cell * 0.06f, cell * 0.88f, cell * 0.88f };
        DrawRectangleRounded(r, 0.25f, 4, (Color){ 120, 126, 156, 255 });
        Rectangle in = { px + cell * 0.18f, py + cell * 0.18f, cell * 0.64f, cell * 0.64f };
        DrawRectangleRounded(in, 0.25f, 4, (Color){ 84, 90, 122, 255 });
        break;
    }
    case CELL_FOOD: {
        float pulse = 1.0f + 0.12f * sinf(time * 6.0f);
        float rad = cell * 0.28f * pulse;
        DrawCircle((int)cx, (int)cy, rad * 2.0f, Fade((Color){ 255, 60, 90, 255 }, 0.12f));
        DrawCircle((int)cx, (int)cy, rad * 1.5f, Fade((Color){ 255, 60, 90, 255 }, 0.22f));
        DrawCircle((int)cx, (int)cy, rad, (Color){ 255, 70, 100, 255 });
        DrawCircle((int)(cx - rad * 0.3f), (int)(cy - rad * 0.3f), rad * 0.3f, Fade(WHITE, 0.8f));
        break;
    }
    case CELL_SPECIAL: {
        float pulse = 1.0f + 0.1f * sinf(time * 7.0f);
        float rad = cell * 0.42f * pulse;
        DrawCircle((int)cx, (int)cy, rad * 1.6f, Fade((Color){ 200, 80, 255, 255 }, 0.14f));
        /* a spinning square looks like a spinning diamond */
        DrawRectanglePro((Rectangle){ cx, cy, rad * 1.55f, rad * 1.55f },
                         (Vector2){ rad * 0.775f, rad * 0.775f }, time * 90.0f, (Color){ 190, 90, 255, 255 });
        DrawRectanglePro((Rectangle){ cx, cy, rad * 1.06f, rad * 1.06f },
                         (Vector2){ rad * 0.53f, rad * 0.53f }, time * 90.0f, (Color){ 250, 215, 255, 255 });
        {
            int fs = (int)(cell * 0.55f);
            if (fs >= 8)
                draw_centered("?", (int)cx, (int)(cy - (float)fs / 2.0f), fs, (Color){ 110, 30, 160, 255 });
        }
        break;
    }
    case CELL_HOLE: {                       /* a vanished cell: a black void with a glowing purple edge */
        float pulse = 0.5f + 0.5f * sinf(time * 3.0f + (float)(x + y));

        DrawRectangle((int)px, (int)py, (int)cell, (int)cell, (Color){ 2, 0, 8, 255 });
        DrawRectangleLinesEx((Rectangle){ px + 1.0f, py + 1.0f, cell - 2.0f, cell - 2.0f }, 2.0f, Fade((Color){ 200, 70, 255, 255 }, 0.35f + 0.3f * pulse));
        DrawRectangle((int)(px + cell * 0.25f), (int)(py + cell * 0.25f), (int)(cell * 0.5f), (int)(cell * 0.5f), Fade((Color){ 120, 30, 170, 255 }, 0.25f * pulse));
        break;
    }
    case CELL_LETTER: {
        int idx = game_letter_at(g, x, y);

        if (idx >= 0)
            boss_draw_letter(cx, cy + sinf(time * 2.0f + (float)(x * 3 + y)) * cell * 0.05f, cell * 1.05f, BOSS2_WORD[idx], 1.0f, time);
        break;
    }
    case CELL_SWORD:
        boss_draw_sword(cx, cy + cell * 0.08f, cell * 1.5f, sinf(time * 2.0f + (float)(x * 3 + y)) * 6.0f, 1.0f, time);
        break;
    default:
        break;
    }
}

const char *skin_name(int skin)
{
    static const char *const names[SKIN_COUNT] = { "Neon", "Rainbow", "Fire" };

    return (skin >= 0 && skin < SKIN_COUNT) ? names[skin] : "?";
}

/* Color of snake segment i (0 = head) for a skin. Fever turns every skin into a fast rainbow. */
static Color segment_color(int skin, bool fever, int i, int length, float time)
{
    float t = (length > 1) ? (float)i / (float)(length - 1) : 0.0f;

    if (fever)
        return ColorFromHSV(fmodf((float)i * 14.0f + time * 300.0f, 360.0f), 0.8f, 1.0f);
    if (skin == SKIN_RAINBOW)
        return ColorFromHSV(fmodf((float)i * 16.0f + time * 90.0f, 360.0f), 0.75f, 1.0f);
    if (skin == SKIN_FIRE)
        return mix((Color){ 255, 235, 120, 255 }, (Color){ 190, 25, 20, 255 }, t);
    return mix((Color){ 110, 255, 160, 255 }, (Color){ 0, 130, 120, 255 }, t);
}

/* The Demon Father snake of the final level: purple scales, a gold stripe, red eyes and a crown. */
static void draw_foe(const Game *g, const Layout *l, float time)
{
    float cell = (float)l->cell;

    if (g->boss_kind != 3 || g->foe_len <= 0)
        return;
    for (int i = g->foe_len - 1; i >= 0; i--) {
        float k = (float)i / (float)g->foe_len;
        float size = cell * (0.9f - 0.25f * k * k);
        float cx = (float)(l->ox + g->foe[i].x * l->cell) + cell / 2.0f;
        float cy = (float)(l->oy + g->foe[i].y * l->cell) + cell / 2.0f;
        Color body = (Color){ (unsigned char)(200 - 110 * k), (unsigned char)(80 - 50 * k), (unsigned char)(250 - 110 * k), 255 };
        Rectangle r = { cx - size / 2.0f, cy - size / 2.0f, size, size };

        if (i == 0) {
            BeginBlendMode(BLEND_ADDITIVE);
            DrawCircleV((Vector2){ cx, cy }, cell * (1.0f + 0.1f * sinf(time * 6.0f)), Fade((Color){ 230, 60, 255, 255 }, 0.16f));
            EndBlendMode();
        }
        DrawRectangleRounded((Rectangle){ r.x - 1, r.y - 1, r.width + 2, r.height + 2 }, 0.5f, 6, (Color){ 30, 4, 50, 255 });
        DrawRectangleRounded(r, 0.5f, 6, body);
        DrawRectangle((int)(cx - size * 0.08f), (int)(cy - size * 0.38f), (int)(size * 0.16f), (int)(size * 0.76f), Fade((Color){ 255, 205, 80, 255 }, 0.85f));   /* gold stripe */
        if (i > 0)
            DrawCircle((int)(cx + size * 0.22f), (int)(cy + size * 0.1f), size * 0.07f, Fade((Color){ 30, 4, 50, 255 }, 0.6f));
        if (i == 0) {
            float fx = DIR_VEC[g->foe_dir][0], fy = DIR_VEC[g->foe_dir][1];

            for (int side = -1; side <= 1; side += 2) {                   /* glowing red eyes */
                float ex = cx + fx * cell * 0.12f + (-fy) * (float)side * cell * 0.2f;
                float ey = cy + fy * cell * 0.12f + fx * (float)side * cell * 0.2f;

                DrawCircle((int)ex, (int)ey, cell * 0.12f, (Color){ 255, 70, 70, 255 });
                DrawCircle((int)(ex + fx * cell * 0.03f), (int)(ey + fy * cell * 0.03f), cell * 0.05f, (Color){ 40, 0, 10, 255 });
            }
            boss_draw_crown(cx, cy, cell, (int)g->foe_dir, time);
        }
    }
}

static void draw_snake(const Game *g, const Layout *l, int skin, bool fever, float time)
{
    float cell = (float)l->cell;
    bool ghost = (g->ghost_ticks_left > 0);

    for (int i = g->length - 1; i >= 0; i--) {      /* tail first, head last (on top) */
        Point s = game_segment(g, i);
        Color c = segment_color(skin, fever, i, g->length, time);
        float k = (g->length > 1) ? (float)i / (float)(g->length - 1) : 0.0f;
        float taper = (i == 0) ? 1.0f : 0.92f - 0.22f * k * k;     /* the body gets thinner towards the tail */
        float size = cell * 0.86f * taper;
        float px = (float)(l->ox + s.x * l->cell);
        float py = (float)(l->oy + s.y * l->cell);
        float cx = px + cell / 2.0f, cy = py + cell / 2.0f;
        Rectangle r = { cx - size / 2.0f, cy - size / 2.0f, size, size };
        Color dark = (Color){ (unsigned char)(c.r * 0.55f), (unsigned char)(c.g * 0.55f), (unsigned char)(c.b * 0.55f), c.a };

        if (ghost) {                                /* a ghost is see-through and flickers */
            c = Fade(c, 0.45f + 0.15f * sinf(time * 20.0f + (float)i));
            dark = Fade(dark, 0.45f);
        }
        if (i == 0)
            DrawRectangleRounded((Rectangle){ r.x - 3, r.y - 3, r.width + 6, r.height + 6 }, 0.5f, 6, Fade(c, 0.25f));
        DrawRectangleRounded((Rectangle){ r.x - 1, r.y - 1, r.width + 2, r.height + 2 }, 0.5f, 6, Fade(dark, 0.9f));   /* outline */
        DrawRectangleRounded(r, 0.5f, 6, c);
        DrawRectangleRounded((Rectangle){ r.x + size * 0.12f, r.y + size * 0.1f, size * 0.76f, size * 0.28f }, 0.9f, 4,
                             Fade(WHITE, ghost ? 0.08f : 0.22f));                                                      /* shiny top */
        if (i > 0 && i % 2 == 0)                                                                                        /* scale pattern */
            DrawCircle((int)cx, (int)cy, size * 0.14f, Fade(dark, 0.55f));
        else if (i > 0)
            DrawCircle((int)cx, (int)cy, size * 0.07f, Fade(dark, 0.35f));
        if (i == 0) {
            draw_eyes(g->dir, cx, cy, cell);
            if (!ghost)
                draw_tongue(g->dir, cx, cy, cell, time);
        }
    }
}

/* A soft glow around the snake's head, like the head is a lamp. */
static void draw_head_light(const Game *g, const Layout *l, const Lights *lt, Color c)
{
    Point h = game_segment(g, 0);
    float cx = (float)(l->ox + h.x * l->cell) + (float)l->cell / 2.0f;
    float cy = (float)(l->oy + h.y * l->cell) + (float)l->cell / 2.0f;
    float strength = 0.022f + 0.03f * lt->pulse;

    /* Many faint circles on top of each other look like a smooth glow. */
    BeginBlendMode(BLEND_ADDITIVE);
    for (int k = 0; k < 9; k++)
        DrawCircle((int)cx, (int)cy, (float)l->cell * (0.8f + 0.4f * (float)k), Fade(c, strength));
    EndBlendMode();
}

/* Fever: every segment glows, so the whole snake leaves a trail of light. */
static void draw_fever_trail(const Game *g, const Layout *l, int skin, float time)
{
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < g->length; i++) {
        Point s = game_segment(g, i);
        float cx = (float)(l->ox + s.x * l->cell) + (float)l->cell / 2.0f;
        float cy = (float)(l->oy + s.y * l->cell) + (float)l->cell / 2.0f;

        DrawCircle((int)cx, (int)cy, (float)l->cell * 0.95f,
                   Fade(segment_color(skin, true, i, g->length, time), 0.16f));
    }
    EndBlendMode();
}

/*
 * Beat obstacles. They switch on and off on every beat: spiky red and deadly
 * while ON, a dim outline while OFF. Just before a switch they blink.
 */
static void draw_pulses(const Game *g, const Layout *l, float time, const Beat *beat)
{
    float frac = beat->pos - floorf(beat->pos);
    bool warn = (frac > 0.72f);                       /* the switch is about to happen */

    for (int i = 0; i < g->pulse_count; i++) {
        float cell = (float)l->cell;
        float cx = (float)(l->ox + g->pulses[i].x * l->cell) + cell / 2.0f;
        float cy = (float)(l->oy + g->pulses[i].y * l->cell) + cell / 2.0f;
        float size = cell * 0.74f;

        if (g->pulse_on) {
            BeginBlendMode(BLEND_ADDITIVE);
            DrawCircle((int)cx, (int)cy, cell * (0.7f + 0.2f * (1.0f - frac)), Fade((Color){ 255, 60, 60, 255 }, 0.25f));
            EndBlendMode();
            DrawRectanglePro((Rectangle){ cx, cy, size, size }, (Vector2){ size / 2, size / 2 }, 45.0f, (Color){ 255, 70, 70, 255 });
            DrawRectanglePro((Rectangle){ cx, cy, size, size }, (Vector2){ size / 2, size / 2 }, 0.0f, (Color){ 255, 150, 130, 255 });
            DrawRectanglePro((Rectangle){ cx, cy, size * 0.45f, size * 0.45f }, (Vector2){ size * 0.225f, size * 0.225f }, 0.0f, (Color){ 120, 10, 20, 255 });
        } else {
            float a = warn ? 0.4f + 0.5f * (sinf(time * 40.0f) > 0.0f ? 1.0f : 0.0f) : 0.45f;

            DrawRectanglePro((Rectangle){ cx, cy, size, size }, (Vector2){ size / 2, size / 2 }, 45.0f, Fade((Color){ 255, 90, 90, 255 }, a * 0.35f));
            DrawRectangleLinesEx((Rectangle){ cx - size / 2, cy - size / 2, size, size }, 2.0f, Fade((Color){ 255, 120, 120, 255 }, a));
        }
    }
}

/* ------------------------------------------------------------------------- */
/* Beat bar: stars and planets fly from the right into the hit zone (left)  */
/* ------------------------------------------------------------------------- */

#define BAR_SPEED 240.0f                         /* pixels per second */
#define BAR_RIGHT_X ((float)SCREEN_W - 30.0f)    /* notes appear at the right edge */
#define BAR_SHOW_SEC ((BAR_RIGHT_X - BAR_HIT_X) / BAR_SPEED)   /* how far ahead the notes are shown */

static Color judge_color(int judge)
{
    if (judge == JUDGE_PERFECT) return (Color){ 255, 225, 100, 255 };
    if (judge == JUDGE_GOOD)    return (Color){ 120, 255, 170, 255 };
    if (judge == JUDGE_BAD)     return (Color){ 255, 100, 110, 255 };
    return (Color){ 150, 160, 200, 255 };
}

/* A small four-point star: a note on an ordinary beat. */
static void draw_star_note(Vector2 p, float r, float a, float time)
{
    float spin = time * 1.5f;

    BeginBlendMode(BLEND_ADDITIVE);
    DrawCircleV(p, r * 2.4f, Fade((Color){ 255, 235, 170, 255 }, 0.12f * a));
    EndBlendMode();
    for (int k = 0; k < 2; k++) {
        float ang = spin + (float)k * 0.7854f;               /* two crossed sparkles */
        float len = (k == 0) ? r * 1.7f : r * 1.1f;
        Vector2 d = { cosf(ang) * len, sinf(ang) * len };
        Vector2 e = { -sinf(ang) * len, cosf(ang) * len };

        DrawLineEx((Vector2){ p.x - d.x, p.y - d.y }, (Vector2){ p.x + d.x, p.y + d.y }, 2.0f, Fade((Color){ 255, 240, 190, 255 }, a));
        DrawLineEx((Vector2){ p.x - e.x, p.y - e.y }, (Vector2){ p.x + e.x, p.y + e.y }, 2.0f, Fade((Color){ 255, 240, 190, 255 }, a));
    }
    DrawCircleV(p, r * 0.45f, Fade(WHITE, a));
}

/* A ringed planet: a note on the first beat of a bar. */
static void draw_planet_note(Vector2 p, float r, float a, Color c)
{
    BeginBlendMode(BLEND_ADDITIVE);
    DrawCircleV(p, r * 2.0f, Fade(c, 0.12f * a));
    EndBlendMode();
    DrawCircleV(p, r, Fade(mix(c, (Color){ 20, 10, 40, 255 }, 0.45f), a));
    DrawCircleV((Vector2){ p.x - r * 0.25f, p.y - r * 0.25f }, r * 0.72f, Fade(c, a));
    DrawCircleV((Vector2){ p.x - r * 0.4f, p.y - r * 0.4f }, r * 0.35f, Fade(WHITE, 0.45f * a));
    DrawEllipseLines((int)p.x, (int)p.y, r * 1.9f, r * 0.5f, Fade((Color){ 255, 235, 200, 255 }, 0.8f * a));
}

/*
 * The hit zone (bottom left) looks like an orbit: the wide ellipse is the GOOD
 * window, the narrow one the PERFECT window (their widths come from rhythm.h).
 * Stars and planets fly in from the right; a note is exactly on the beat when
 * it is in the middle of the zone.
 */
static void draw_beat_bar(const Fx *fx, const Rhythm *rh, const Beat *beat, const Lights *lt)
{
    float time = (float)GetTime();
    float hx = BAR_HIT_X;
    float cy = BAR_HIT_Y;
    float good_w = GOOD_WINDOW * BAR_SPEED;
    float perf_w = PERFECT_WINDOW * BAR_SPEED;
    int first = (int)floorf(beat->pos) - 1;
    int count = (int)(BAR_SHOW_SEC / beat->beat_sec) + 3;

    /* the lane the notes fly along, fading out toward the right */
    DrawRectangleGradientH((int)hx, (int)cy - 1, (int)(BAR_RIGHT_X - hx), 2,
                           Fade((Color){ 170, 180, 240, 255 }, 0.40f), Fade((Color){ 170, 180, 240, 255 }, 0.05f));

    /* orbit-shaped hit zone */
    BeginBlendMode(BLEND_ADDITIVE);
    DrawEllipse((int)hx, (int)cy, good_w, 22.0f, Fade((Color){ 120, 255, 170, 255 }, 0.13f));
    DrawEllipse((int)hx, (int)cy, perf_w, 22.0f, Fade((Color){ 255, 225, 100, 255 }, 0.22f + 0.2f * lt->pulse));
    EndBlendMode();
    DrawEllipseLines((int)hx, (int)cy, good_w, 22.0f, Fade((Color){ 120, 255, 170, 255 }, 0.55f));
    DrawEllipseLines((int)hx, (int)cy, perf_w, 22.0f, Fade((Color){ 255, 225, 100, 255 }, 0.75f));
    DrawCircleV((Vector2){ hx + cosf(time * 1.8f) * good_w, cy + sinf(time * 1.8f) * 22.0f }, 2.5f,
                Fade(WHITE, 0.8f));                                     /* a little satellite */

    for (int b = first; b < first + count; b++) {
        float dt = ((float)b - beat->pos) * beat->beat_sec;      /* seconds until this beat */
        float x = hx + dt * BAR_SPEED;
        float a = 1.0f;
        Vector2 p;

        if (dt < -0.2f || dt > BAR_SHOW_SEC)
            continue;
        if (dt > BAR_SHOW_SEC - 0.5f)                            /* fade in at the right edge */
            a = (BAR_SHOW_SEC - dt) / 0.5f;
        if (dt < 0.0f)                                           /* fade out after the zone */
            a = 1.0f + dt / 0.2f;
        if (a < 0.0f)
            a = 0.0f;
        p = (Vector2){ x, cy };
        if (b % 4 == 0)
            draw_planet_note(p, 11.0f, a, ColorFromHSV(fmodf(30.0f + (float)(b / 4) * 67.0f, 360.0f), 0.6f, 1.0f));
        else
            draw_star_note(p, 6.0f, a, time + (float)b);
    }

    /* the hit spot: flashes in the color of the last judgement */
    {
        Color jc = judge_color(fx->judge);
        float k = (fx->judge_timer > 0.0f) ? fx->judge_timer / 0.5f : 0.0f;

        if (k > 0.0f) {
            BeginBlendMode(BLEND_ADDITIVE);
            DrawCircleV((Vector2){ hx, cy }, 16.0f + 14.0f * (1.0f - k), Fade(jc, 0.6f * k));
            EndBlendMode();
        }
    }

    if (fx->judge_timer > 0.0f && fx->judge != JUDGE_NONE) {
        const char *word = (fx->judge == JUDGE_PERFECT) ? "PERFECT!" : (fx->judge == JUDGE_GOOD) ? "GOOD" : "BAD";
        float k = fx->judge_timer / 0.5f;

        if (k > 1.0f)
            k = 1.0f;
        draw_centered(word, (int)hx, (int)(cy - 56.0f - 8.0f * (1.0f - k)), 26, Fade(judge_color(fx->judge), k));
    }
    if (rh->combo >= 2) {
        char text[32];

        snprintf(text, sizeof text, "%d COMBO", rh->combo);
        draw_centered(text, (int)hx + 150, (int)cy - 52, 20, (Color){ 255, 225, 140, 255 });
    }
    if (rh->fever) {                                     /* rainbow FEVER banner */
        char text[32];

        snprintf(text, sizeof text, "FEVER x%d!", FEVER_MULT);
        draw_centered(text, (int)hx + 320, (int)cy - 56, 28, ColorFromHSV(fmodf(GetTime() * 300.0, 360.0), 0.7f, 1.0f));
    } else if (rh->combo >= 2) {
        char text[40];

        snprintf(text, sizeof text, "Fever at %d combo", FEVER_COMBO);
        draw_centered(text, (int)hx + 320, (int)cy - 50, 16, (Color){ 130, 140, 185, 255 });
    }
}

/*
 * Faint space pattern INSIDE the map: drifting stars, a few constellations and
 * a big orbit ring. Alpha is very low so it never competes with the snake.
 */
static void draw_floor_space(const Game *g, const Layout *l, float time, const Lights *lt)
{
    float w = (float)(l->cell * g->width), h = (float)(l->cell * g->height);
    Color c = ColorFromHSV(fmodf(lt->hue + 200.0f, 360.0f), 0.35f, 1.0f);
    Vector2 pt[24];

    BeginScissorMode(l->ox, l->oy, (int)w, (int)h);
    for (int i = 0; i < 24; i++) {          /* slowly drifting points */
        float fx = (float)((i * 197 + 41) % 1000) / 1000.0f;
        float fy = (float)((i * 113 + 29) % 1000) / 1000.0f;
        pt[i].x = (float)l->ox + fmodf(fx * w + time * (3.0f + (float)(i % 4)) + w, w);
        pt[i].y = (float)l->oy + fy * h + sinf(time * 0.3f + (float)i) * 4.0f;
        DrawCircleV(pt[i], (i % 6 == 0) ? 1.8f : 1.1f,
                    Fade(c, 0.17f + 0.08f * sinf(time * 1.5f + (float)i) + 0.06f * lt->pulse));
    }
    for (int k = 0; k < 4; k++)             /* constellations: 4 groups of 6 points */
        for (int i = 0; i < 5; i++) {
            Vector2 a = pt[k * 6 + i], b = pt[k * 6 + i + 1];
            if (fabsf(a.x - b.x) < w * 0.4f)
                DrawLineV(a, b, Fade(c, 0.08f));
        }
    DrawCircleLines((int)((float)l->ox + w * 0.78f), (int)((float)l->oy + h * 0.30f), h * 0.35f, Fade(c, 0.09f));
    DrawCircleLines((int)((float)l->ox + w * 0.78f), (int)((float)l->oy + h * 0.30f), h * 0.20f, Fade(c, 0.07f));
    DrawEllipseLines((int)((float)l->ox + w * 0.25f), (int)((float)l->oy + h * 0.72f),
                     w * 0.30f, h * 0.10f, Fade(c, 0.07f));
    EndScissorMode();
}

void render_game(const Game *g, const Fx *fx, float time, const Lights *lt,
                 const Rhythm *rh, const Beat *beat, int skin)
{
    Layout l = layout_compute(g);
    char hint[96];
    Color glow = ColorFromHSV(lt->hue, 0.85f, 1.0f);
    bool fever = rh->fever && !g->boss_level;      /* the boss level has no rhythm, so no Fever */

    render_background(time, lt);
    if (g->boss_level)                      /* the Demon King's land turns dark red, the Engineer's server room dark teal */
        DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade((g->boss_kind == 3) ? (Color){ 40, 0, 60, 255 } : (g->boss_kind == 2) ? (Color){ 0, 40, 50, 255 } : (Color){ 70, 0, 12, 255 }, 0.45f));

    if (fx->shake > 0.0f) {                 /* screen shake moves only the map */
        l.ox += (int)(sinf(time * 90.0f) * fx->shake * 9.0f);
        l.oy += (int)(cosf(time * 77.0f) * fx->shake * 9.0f);
    }

    /* map frame: the glow breathes with the beat */
    BeginBlendMode(BLEND_ADDITIVE);
    DrawRectangle(l.ox - 14, l.oy - 14, l.cell * g->width + 28, l.cell * g->height + 28,
                  Fade(glow, 0.05f + 0.10f * lt->pulse));
    DrawRectangle(l.ox - 8, l.oy - 8, l.cell * g->width + 16, l.cell * g->height + 16,
                  Fade(glow, 0.12f + 0.25f * lt->pulse));
    EndBlendMode();
    DrawRectangle(l.ox - 6, l.oy - 6, l.cell * g->width + 12, l.cell * g->height + 12, Fade(glow, 0.55f));
    DrawRectangle(l.ox - 3, l.oy - 3, l.cell * g->width + 6, l.cell * g->height + 6, (Color){ 4, 6, 20, 255 });

    for (int y = 0; y < g->height; y++) {   /* checkerboard floor */
        for (int x = 0; x < g->width; x++) {
            Color c = ((x + y) % 2 == 0) ? (Color){ 18, 22, 52, 255 } : (Color){ 23, 28, 62, 255 };
            if (g->boss_level && g->boss_kind == 3)
                c = ((x + y) % 2 == 0) ? (Color){ 30, 12, 46, 255 } : (Color){ 38, 16, 56, 255 };
            else if (g->boss_level && g->boss_kind == 2)
                c = ((x + y) % 2 == 0) ? (Color){ 8, 30, 42, 255 } : (Color){ 10, 38, 52, 255 };
            else if (g->boss_level)
                c = ((x + y) % 2 == 0) ? (Color){ 38, 12, 28, 255 } : (Color){ 46, 15, 34, 255 };
            DrawRectangle(l.ox + x * l.cell, l.oy + y * l.cell, l.cell, l.cell, c);
            {                               /* very light pattern inside every square */
                int cx = l.ox + x * l.cell + l.cell / 2;
                int cy = l.oy + y * l.cell + l.cell / 2;
                Color p = Fade((Color){ 140, 170, 255, 255 }, 0.10f);

                if (((x + y) % 2) == 0) {           /* small dot */
                    DrawCircle(cx, cy, 1.6f, p);
                } else {                            /* tiny plus sign */
                    DrawRectangle(cx - 3, cy, 7, 1, p);
                    DrawRectangle(cx, cy - 3, 1, 7, p);
                }
            }
        }
    }
    if (g->boss_level)
        boss_draw_arena_decor(&l, g, time);
    else
        draw_floor_space(g, &l, time, lt);
    for (int y = 0; y < g->height; y++)
        for (int x = 0; x < g->width; x++)
            draw_cell_contents(g, &l, x, y, time);

    draw_pulses(g, &l, time, beat);
    draw_foe(g, &l, time);
    if (fever)
        draw_fever_trail(g, &l, skin, time);
    draw_snake(g, &l, skin, fever, time);
    draw_head_light(g, &l, lt, segment_color(skin, fever, 0, g->length, time));
    draw_particles(fx);
    draw_hud(g, time);
    if (g->boss_level) {                    /* no beat bar here: show how many swords are left instead */
        if (g->boss_kind == 3)
            boss_draw_final_hint(g, time);
        else if (g->boss_kind == 2)
            boss_draw_word_progress(g, time);
        else
            boss_draw_sword_progress(g->swords_left, g->swords_total, time);
    } else {
        draw_beat_bar(fx, rh, beat, lt);
    }
    {
        char song[64];

        if (g->boss_level)
            snprintf(song, sizeof song, "%s", beat->song);
        else
            snprintf(song, sizeof song, "%s  %d BPM", beat->song, beat->bpm);
        DrawText(song, SCREEN_W - 24 - MeasureText(song, 16), SCREEN_H - 48, 16, (Color){ 170, 180, 220, 255 });
    }

    /* message on the left, key help on the right, so they never overlap */
    snprintf(hint, sizeof hint, "%s", g->message);
    DrawText(hint, 24, SCREEN_H - 26, 20, (Color){ 220, 230, 255, 255 });
    {
        const char *help = g->boss_level ? ((g->boss_kind == 3) ? "Walls and holes are deadly!   P: pause   M: sound"
                                         : (g->boss_kind == 2) ? "Collect ALL the letters!   P: pause   M: sound"
                                                                : "Collect ALL the swords!   P: pause   M: sound")
                                         : "Press the arrows ON THE BEAT   P: pause   M: sound";
        DrawText(help, SCREEN_W - MeasureText(help, 14) - 24, SCREEN_H - 24, 14, (Color){ 120, 130, 170, 255 });
    }
}

/* ------------------------------------------------------------------------- */
/* Menu, overlays, goodbye screen                                            */
/* ------------------------------------------------------------------------- */

static void draw_input_box(int x, int y, const char *label, const char *value, bool active, float time)
{
    Rectangle box = { (float)x, (float)y, 150.0f, 58.0f };
    Color border = active ? (Color){ 0, 230, 255, 255 } : (Color){ 80, 90, 130, 255 };
    char text[8];

    DrawText(label, x, y - 24, 18, (Color){ 170, 180, 220, 255 });
    DrawRectangleRounded(box, 0.2f, 6, (Color){ 8, 10, 30, 255 });
    DrawRectangleLinesEx(box, active ? 3.0f : 2.0f, border);
    snprintf(text, sizeof text, "%s%s", value, (active && fmodf(time, 1.0f) < 0.5f) ? "_" : "");
    DrawText(text, x + 20, y + 11, 36, WHITE);
}

/* A selector box: UP / DOWN change its value (the triangles show it). */
static void draw_selector(int x, int y, int w, const char *label, const char *value, bool active)
{
    Rectangle box = { (float)x, (float)y, (float)w, 36.0f };
    Color border = active ? (Color){ 0, 230, 255, 255 } : (Color){ 80, 90, 130, 255 };

    DrawText(label, x, y - 22, 18, (Color){ 170, 180, 220, 255 });
    DrawRectangleRounded(box, 0.3f, 6, (Color){ 8, 10, 30, 255 });
    DrawRectangleLinesEx(box, active ? 3.0f : 2.0f, border);
    draw_tri((Vector2){ (float)x + 14.0f, (float)y + 13.0f }, (Vector2){ (float)x + 30.0f, (float)y + 13.0f },
             (Vector2){ (float)x + 22.0f, (float)y + 24.0f }, border);                   /* down: previous */
    draw_tri((Vector2){ (float)(x + w) - 30.0f, (float)y + 24.0f }, (Vector2){ (float)(x + w) - 14.0f, (float)y + 24.0f },
             (Vector2){ (float)(x + w) - 22.0f, (float)y + 13.0f }, border);             /* up: next */
    draw_centered(value, x + w / 2, y + 7, 22, WHITE);
}

void render_menu(const char *width_text, const char *height_text, int field,
                 const char *error, int high_score, bool muted_known, bool muted,
                 int song_choice, int skin, int speed, int offset_ms, float time, const Lights *lt)
{
    char text[64];

    render_background(time, lt);

    /* title: the glow behind it flashes on the beat */
    draw_centered("NEON SNAKE", SCREEN_W / 2 + 3, 63, 84, Fade((Color){ 0, 220, 255, 255 }, 0.25f + 0.45f * lt->pulse));
    draw_centered("NEON SNAKE", SCREEN_W / 2, 60, 84, (Color){ 120, 255, 170, 255 });
    draw_centered("Eat food. Dodge obstacles. Survive.", SCREEN_W / 2, 154, 22, (Color){ 190, 200, 240, 255 });

    snprintf(text, sizeof text, "Map width  (%d-%d)", MIN_SIZE, MAX_WIDTH);
    draw_input_box(SCREEN_W / 2 - 290, 230, text, width_text, field == 0, time);
    snprintf(text, sizeof text, "Map height  (%d-%d)", MIN_SIZE, MAX_HEIGHT);
    draw_input_box(SCREEN_W / 2 + 70, 230, text, height_text, field == 1, time);

    draw_selector(100, 322, 300, "Song",
                  (song_choice == 0) ? "Random" : music_song(PLAY_SONG_FIRST + song_choice - 1)->name, field == 2);
    draw_selector(430, 322, 200, "Snake skin", skin_name(skin), field == 3);
    draw_selector(660, 322, 200, "Speed",
                  (speed == SPEED_SLOW) ? "Slow" : (speed == SPEED_FAST) ? "Fast" : "Normal", field == 4);

    if (error != NULL && error[0] != '\0')
        draw_centered(error, SCREEN_W / 2, 366, 20, (Color){ 255, 110, 110, 255 });
    else
        draw_centered("Type numbers   |   TAB or LEFT/RIGHT: switch box   |   UP/DOWN: change   |   ENTER: start",
                      SCREEN_W / 2, 366, 16, (Color){ 140, 150, 190, 255 });

    /* legend */
    DrawCircle(250, 410, 12, (Color){ 255, 70, 100, 255 });
    DrawText("Food: the snake grows", 276, 400, 20, (Color){ 220, 225, 250, 255 });
    DrawRectanglePro((Rectangle){ 250, 450, 21, 21 }, (Vector2){ 10.5f, 10.5f }, time * 90.0f,
                     (Color){ 190, 90, 255, 255 });
    DrawText("?", 246, 441, 18, (Color){ 250, 215, 255, 255 });
    DrawText("Booster food: a random booster", 276, 440, 20, (Color){ 220, 225, 250, 255 });
    DrawText("Speed  Size Reducer  Extra Life  Ghost  Slow-mo", 276, 470, 18, (Color){ 170, 180, 220, 255 });
    DrawRectangleRounded((Rectangle){ 238, 497, 24, 24 }, 0.25f, 4, (Color){ 120, 126, 156, 255 });
    DrawText("Obstacle: avoid it", 276, 498, 20, (Color){ 220, 225, 250, 255 });
    DrawRectanglePro((Rectangle){ 560, 509, 18, 18 }, (Vector2){ 9, 9 }, 45.0f, (Color){ 255, 70, 70, 255 });
    DrawText("Red diamond: deadly only on some beats", 584, 498, 18, (Color){ 220, 225, 250, 255 });

    draw_centered("Move in time with the music! Every key press is rated PERFECT / GOOD / BAD.", SCREEN_W / 2, 530, 18,
                  mix((Color){ 255, 120, 120, 255 }, (Color){ 255, 230, 160, 255 }, lt->pulse));

    snprintf(text, sizeof text, "High score: %d", high_score);
    draw_centered(text, SCREEN_W / 2, 564, 24, (Color){ 255, 215, 90, 255 });
    snprintf(text, sizeof text, "Every %d foods = next level.  Eat %d foods to win.", FOODS_PER_LEVEL, WIN_FOODS);
    draw_centered(text, SCREEN_W / 2, 596, 16, (Color){ 140, 150, 190, 255 });
    draw_centered("Press H for the rules and what every booster does", SCREEN_W / 2, 616, 18,
                  mix((Color){ 120, 255, 200, 255 }, WHITE, lt->pulse));
    if (muted_known)
        DrawText(muted ? "Sound: OFF (M)" : "Sound: ON (M)", SCREEN_W - 150, 16, 16, (Color){ 140, 150, 190, 255 });
    snprintf(text, sizeof text, "Beat offset: %+d ms  ( [ and ] if the beat feels early or late )", offset_ms);
    DrawText(text, 24, 16, 14, (Color){ 120, 130, 170, 255 });
}

/* One line of the help page: a small icon on the left, text on the right. */
static void help_line(int y, const char *title, const char *text, Color color)
{
    DrawText(title, 540, y, 20, color);
    DrawText(text, 540, y + 22, 15, (Color){ 205, 212, 240, 255 });
}

void render_help(float time, const Lights *lt)
{
    char text[96];
    Color gold = { 255, 225, 140, 255 };
    Color body = { 215, 222, 248, 255 };

    render_background(time, lt);
    draw_centered("HOW TO PLAY", SCREEN_W / 2, 24, 48, (Color){ 120, 255, 170, 255 });
    DrawRectangleRounded((Rectangle){ 30.0f, 90.0f, 470.0f, 500.0f }, 0.04f, 8, (Color){ 8, 10, 30, 225 });
    DrawRectangleRounded((Rectangle){ 520.0f, 90.0f, 410.0f, 500.0f }, 0.04f, 8, (Color){ 8, 10, 30, 225 });

    /* left: the rules */
    DrawText("THE RULES", 52, 106, 24, gold);
    DrawText("Move: arrow keys or W A S D.", 52, 146, 18, body);
    DrawText("Press them ON THE BEAT of the music:", 52, 172, 18, body);
    snprintf(text, sizeof text, "PERFECT  within %d ms of the beat", (int)(PERFECT_WINDOW * 1000.0f + 0.5f));
    DrawText(text, 70, 200, 17, judge_color(JUDGE_PERFECT));
    snprintf(text, sizeof text, "GOOD     within %d ms", (int)(GOOD_WINDOW * 1000.0f + 0.5f));
    DrawText(text, 70, 224, 17, judge_color(JUDGE_GOOD));
    DrawText("BAD      anything else (breaks your combo)", 70, 248, 17, judge_color(JUDGE_BAD));
    DrawText("Good timing gives bonus points.", 52, 280, 18, body);
    snprintf(text, sizeof text, "%d good presses in a row = FEVER:", FEVER_COMBO);
    DrawText(text, 52, 312, 18, ColorFromHSV(fmodf(time * 200.0f, 360.0f), 0.6f, 1.0f));
    snprintf(text, sizeof text, "food is worth x%d, rainbow lights.", FEVER_MULT);
    DrawText(text, 70, 336, 17, body);
    DrawText("One BAD press ends Fever.", 70, 358, 17, body);
    DrawText("Eat food to grow. Do not hit walls,", 52, 396, 18, body);
    DrawText("obstacles or your own tail.", 52, 420, 18, body);
    DrawRectanglePro((Rectangle){ 64, 466, 16, 16 }, (Vector2){ 8, 8 }, 45.0f, (Color){ 255, 70, 70, 255 });
    DrawText("Red diamonds switch on and off with", 84, 448, 17, body);
    DrawText("the beat: deadly only while glowing.", 84, 470, 17, body);
    snprintf(text, sizeof text, "Every %d foods = next level (faster,", FOODS_PER_LEVEL);
    DrawText(text, 52, 510, 17, body);
    snprintf(text, sizeof text, "more obstacles). Eat %d foods to win.", WIN_FOODS);
    DrawText(text, 52, 532, 17, body);

    /* right: the boosters */
    DrawText("BOOSTERS", 542, 106, 24, gold);
    DrawText("Purple ? food gives a random booster:", 542, 140, 16, body);
    {
        float rad = 12.0f;
        DrawRectanglePro((Rectangle){ 925, 148, rad * 1.5f, rad * 1.5f }, (Vector2){ rad * 0.75f, rad * 0.75f },
                         time * 90.0f, (Color){ 190, 90, 255, 255 });
    }
    snprintf(text, sizeof text, "Twice as fast for %d moves.", SPEED_BOOST_TICKS);
    help_line(172, "SPEED", text, (Color){ 255, 190, 80, 255 });
    snprintf(text, sizeof text, "Removes %d segments from your tail.", SHRINK_AMOUNT);
    help_line(232, "SIZE REDUCER", text, (Color){ 120, 220, 255, 255 });
    snprintf(text, sizeof text, "+1 life (max %d). A spare life saves you:", MAX_LIVES);
    help_line(292, "EXTRA LIFE", text, (Color){ 255, 100, 140, 255 });
    DrawText("you bounce away instead of dying.", 540, 336, 15, (Color){ 205, 212, 240, 255 });
    snprintf(text, sizeof text, "Pass through obstacles for %d moves.", GHOST_TICKS);
    help_line(372, "GHOST", text, (Color){ 170, 240, 255, 255 });
    snprintf(text, sizeof text, "Half speed for %d moves (same beat).", SLOW_TICKS);
    help_line(432, "SLOW-MO", text, (Color){ 140, 170, 255, 255 });
    DrawText("Booster food and normal food also give", 542, 500, 15, (Color){ 150, 160, 200, 255 });
    DrawText("points times your level.", 542, 520, 15, (Color){ 150, 160, 200, 255 });

    draw_centered("Press H, ENTER or ESC to go back", SCREEN_W / 2, 608, 18,
                  mix((Color){ 120, 255, 200, 255 }, WHITE, lt->pulse));
}

void render_overlay(const char *title, const char *line1, const char *line2, Color accent,
                    const Rhythm *rh)
{
    float h = (rh != NULL) ? 330.0f : 240.0f;
    Rectangle panel = { (float)(SCREEN_W / 2 - 350), (float)SCREEN_H / 2.0f - h / 2.0f, 700.0f, h };
    float top = panel.y;

    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, (Color){ 0, 0, 10, 150 });
    DrawRectangleRounded(panel, 0.08f, 8, (Color){ 10, 12, 34, 240 });
    DrawRectangleLinesEx(panel, 3.0f, accent);
    draw_centered(title, SCREEN_W / 2, (int)top + 28, 60, accent);
    draw_centered(line1, SCREEN_W / 2, (int)top + 120, 24, (Color){ 225, 230, 255, 255 });

    if (rh != NULL) {
        static const char *const names[3] = { "PERFECT", "GOOD", "BAD" };
        static const int kinds[3] = { JUDGE_PERFECT, JUDGE_GOOD, JUDGE_BAD };
        const int counts[3] = { rh->perfect, rh->good, rh->bad };
        int pct[3];
        char text[48];

        rhythm_percents(rh, pct);
        for (int i = 0; i < 3; i++) {
            int cx = SCREEN_W / 2 - 220 + i * 220;

            snprintf(text, sizeof text, "%d%%", pct[i]);
            draw_centered(text, cx, (int)top + 164, 44, judge_color(kinds[i]));
            snprintf(text, sizeof text, "%s  (%d)", names[i], counts[i]);
            draw_centered(text, cx, (int)top + 214, 18, (Color){ 190, 200, 240, 255 });
        }
        snprintf(text, sizeof text, "Best combo %d   Fever x%d   Key presses %d", rh->max_combo, rh->fever_count, rhythm_total(rh));
        draw_centered(text, SCREEN_W / 2, (int)top + 246, 18, (Color){ 150, 160, 205, 255 });
    }
    draw_centered(line2, SCREEN_W / 2, (int)(top + h) - 44, 20, (Color){ 150, 160, 205, 255 });
}

void render_bye(float time, const Lights *lt)
{
    render_background(time, lt);
    draw_centered("Thanks for playing!", SCREEN_W / 2, SCREEN_H / 2 - 40, 56, (Color){ 120, 255, 170, 255 });
    draw_centered("Close this window or refresh the page to play again.", SCREEN_W / 2, SCREEN_H / 2 + 36, 22,
                  (Color){ 190, 200, 240, 255 });
}
