/*
 * boss.c - drawing code for the hidden Demon King level. See boss.h.
 *
 * AI DISCLOSURE: written with the help of Claude (Anthropic). Every picture is
 * built from circles, rectangles, triangles and lines, so the game still needs
 * no image files.
 */
#include "boss.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define BAR_H      90.0f            /* height of the black cinema bars during the story */
#define GROUND_Y   470.0f           /* where the ground is in the story scenes          */

#define SCENE_A_START  BOSS_SCENE_A_START
#define SCENE_B_START  BOSS_SCENE_B_START
#define SCENE_C_START  BOSS_SCENE_C_START
#define SCENE_D_START  BOSS_SCENE_D_START

/* ------------------------------------------------------------------------- */
/* Small helpers                                                             */
/* ------------------------------------------------------------------------- */

static float clamp01(float v)
{
    return (v < 0.0f) ? 0.0f : (v > 1.0f) ? 1.0f : v;
}

static float smooth(float v)                /* ease in and out */
{
    v = clamp01(v);
    return v * v * (3.0f - 2.0f * v);
}

static Color mixc(Color a, Color b, float t)
{
    Color c;

    t = clamp01(t);
    c.r = (unsigned char)((float)a.r + ((float)b.r - (float)a.r) * t);
    c.g = (unsigned char)((float)a.g + ((float)b.g - (float)a.g) * t);
    c.b = (unsigned char)((float)a.b + ((float)b.b - (float)a.b) * t);
    c.a = 255;
    return c;
}

static void centered(const char *text, int cx, int y, int size, Color color)
{
    DrawText(text, cx - MeasureText(text, size) / 2, y, size, color);
}

/* A filled triangle, no matter which way its corners are ordered. */
static void tri(Vector2 a, Vector2 b, Vector2 c, Color color)
{
    float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);

    if (cross > 0.0f)
        DrawTriangle(a, c, b, color);
    else
        DrawTriangle(a, b, c, color);
}

/* A filled quad from four corners in order. */
static void quad(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color color)
{
    tri(a, b, c, color);
    tri(a, c, d, color);
}

/* Text that is typed out letter by letter. `chars` is how many letters are visible. */
static void typed(const char *text, int cx, int y, int size, Color color, int chars)
{
    char buf[128];
    int n = (int)strlen(text);
    int x = cx - MeasureText(text, size) / 2;

    if (chars < 0)
        chars = 0;
    if (chars > n)
        chars = n;
    if (chars > (int)sizeof buf - 1)
        chars = (int)sizeof buf - 1;
    memcpy(buf, text, (size_t)chars);
    buf[chars] = '\0';
    DrawText(buf, x, y, size, color);
}

/* ------------------------------------------------------------------------- */
/* Swords                                                                    */
/* ------------------------------------------------------------------------- */

/* Turn a point given relative to the sword's center (x right, y up is negative) and rotate it. */
static Vector2 sp(float cx, float cy, float ca, float sa, float lx, float ly)
{
    return (Vector2){ cx + lx * ca - ly * sa, cy + lx * sa + ly * ca };
}

void boss_draw_sword(float cx, float cy, float size, float angle_deg, float alpha, float time)
{
    float a = angle_deg * 0.0174533f;
    float ca = cosf(a), sa = sinf(a);
    float s = size;
    float blink = 0.5f + 0.5f * sinf(time * 5.0f + cx * 0.05f);

    if (alpha <= 0.0f)
        return;
    BeginBlendMode(BLEND_ADDITIVE);
    DrawCircleV((Vector2){ cx, cy - s * 0.1f }, s * 0.62f, Fade((Color){ 255, 230, 140, 255 }, (0.025f + 0.025f * blink) * alpha));
    EndBlendMode();

    /* blade: a long thin shape with a pointed tip and a bright edge */
    quad(sp(cx, cy, ca, sa, -s * 0.07f, -s * 0.05f), sp(cx, cy, ca, sa, s * 0.07f, -s * 0.05f),
         sp(cx, cy, ca, sa, s * 0.07f, -s * 0.42f), sp(cx, cy, ca, sa, -s * 0.07f, -s * 0.42f),
         Fade((Color){ 205, 215, 235, 255 }, alpha));
    tri(sp(cx, cy, ca, sa, -s * 0.07f, -s * 0.42f), sp(cx, cy, ca, sa, s * 0.07f, -s * 0.42f),
        sp(cx, cy, ca, sa, 0.0f, -s * 0.62f), Fade((Color){ 205, 215, 235, 255 }, alpha));
    quad(sp(cx, cy, ca, sa, 0.0f, -s * 0.05f), sp(cx, cy, ca, sa, s * 0.07f, -s * 0.05f),
         sp(cx, cy, ca, sa, s * 0.07f, -s * 0.42f), sp(cx, cy, ca, sa, 0.0f, -s * 0.50f),
         Fade((Color){ 255, 255, 255, 255 }, 0.55f * alpha));                  /* shiny half of the blade */
    /* cross guard, grip and pommel */
    quad(sp(cx, cy, ca, sa, -s * 0.22f, -s * 0.05f), sp(cx, cy, ca, sa, s * 0.22f, -s * 0.05f),
         sp(cx, cy, ca, sa, s * 0.22f, s * 0.02f), sp(cx, cy, ca, sa, -s * 0.22f, s * 0.02f),
         Fade((Color){ 255, 200, 70, 255 }, alpha));
    quad(sp(cx, cy, ca, sa, -s * 0.04f, s * 0.02f), sp(cx, cy, ca, sa, s * 0.04f, s * 0.02f),
         sp(cx, cy, ca, sa, s * 0.04f, s * 0.20f), sp(cx, cy, ca, sa, -s * 0.04f, s * 0.20f),
         Fade((Color){ 120, 60, 40, 255 }, alpha));
    DrawCircleV(sp(cx, cy, ca, sa, 0.0f, s * 0.24f), s * 0.06f, Fade((Color){ 255, 200, 70, 255 }, alpha));
    if (blink > 0.85f) {                                                       /* a little sparkle */
        Vector2 p = sp(cx, cy, ca, sa, s * 0.02f, -s * 0.40f);
        DrawLineEx((Vector2){ p.x - s * 0.14f, p.y }, (Vector2){ p.x + s * 0.14f, p.y }, 2.0f, Fade(WHITE, alpha));
        DrawLineEx((Vector2){ p.x, p.y - s * 0.14f }, (Vector2){ p.x, p.y + s * 0.14f }, 2.0f, Fade(WHITE, alpha));
    }
}

/* ------------------------------------------------------------------------- */
/* The Demon King                                                            */
/* ------------------------------------------------------------------------- */

/* s = size of the head in pixels, anger 0..1 makes the eyes and mouth glow. */
static void draw_demon(float cx, float cy, float s, float time, float alpha, float anger)
{
    Color skin  = mixc((Color){ 90, 20, 50, 255 }, (Color){ 150, 25, 40, 255 }, anger);
    Color dark  = (Color){ 30, 6, 24, 255 };
    float jaw = 0.5f + 0.5f * sinf(time * 7.0f);        /* the mouth opens and closes (laughing) */

    if (alpha <= 0.0f)
        return;
    BeginBlendMode(BLEND_ADDITIVE);                     /* red aura */
    for (int k = 0; k < 5; k++)
        DrawCircleV((Vector2){ cx, cy }, s * (1.9f - 0.2f * (float)k), Fade((Color){ 255, 30, 40, 255 }, 0.03f * alpha));
    EndBlendMode();

    /* cloak */
    tri((Vector2){ cx - s * 1.6f, cy + s * 2.2f }, (Vector2){ cx + s * 1.6f, cy + s * 2.2f },
        (Vector2){ cx, cy + s * 0.4f }, Fade(dark, alpha));
    quad((Vector2){ cx - s * 0.9f, cy + s * 0.4f }, (Vector2){ cx + s * 0.9f, cy + s * 0.4f },
         (Vector2){ cx + s * 1.3f, cy + s * 2.2f }, (Vector2){ cx - s * 1.3f, cy + s * 2.2f }, Fade((Color){ 60, 10, 40, 255 }, alpha));
    /* horns */
    tri((Vector2){ cx - s * 0.75f, cy - s * 0.35f }, (Vector2){ cx - s * 0.35f, cy - s * 0.75f },
        (Vector2){ cx - s * 1.25f, cy - s * 1.55f }, Fade((Color){ 235, 225, 200, 255 }, alpha));
    tri((Vector2){ cx + s * 0.75f, cy - s * 0.35f }, (Vector2){ cx + s * 0.35f, cy - s * 0.75f },
        (Vector2){ cx + s * 1.25f, cy - s * 1.55f }, Fade((Color){ 235, 225, 200, 255 }, alpha));
    /* head */
    DrawCircleV((Vector2){ cx, cy }, s, Fade(skin, alpha));
    DrawCircleV((Vector2){ cx - s * 0.3f, cy - s * 0.3f }, s * 0.5f, Fade(mixc(skin, WHITE, 0.12f), alpha));
    /* angry eyes (slanted) */
    for (int side = -1; side <= 1; side += 2) {
        float ex = cx + (float)side * s * 0.42f, ey = cy - s * 0.12f;

        tri((Vector2){ ex - (float)side * s * 0.32f, ey - s * 0.08f }, (Vector2){ ex + (float)side * s * 0.32f, ey - s * 0.3f },
            (Vector2){ ex + (float)side * s * 0.32f, ey + s * 0.2f }, Fade((Color){ 255, 230, 60, 255 }, alpha));
        DrawCircleV((Vector2){ ex + (float)side * s * 0.05f, ey - s * 0.02f }, s * 0.07f, Fade((Color){ 120, 0, 10, 255 }, alpha));
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircleV((Vector2){ ex, ey }, s * (0.30f + 0.10f * anger), Fade((Color){ 255, 80, 30, 255 }, 0.18f * alpha));
        EndBlendMode();
    }
    /* mouth with teeth */
    {
        float my = cy + s * 0.45f, mw = s * 0.62f, mh = s * (0.10f + 0.28f * jaw);

        quad((Vector2){ cx - mw, my }, (Vector2){ cx + mw, my }, (Vector2){ cx + mw * 0.7f, my + mh }, (Vector2){ cx - mw * 0.7f, my + mh },
             Fade((Color){ 20, 0, 10, 255 }, alpha));
        for (int i = 0; i < 5; i++) {
            float tx = cx - mw + (2.0f * mw) * ((float)i + 0.5f) / 5.0f;

            tri((Vector2){ tx - s * 0.07f, my }, (Vector2){ tx + s * 0.07f, my }, (Vector2){ tx, my + s * 0.16f },
                Fade((Color){ 255, 250, 235, 255 }, alpha));
        }
    }
}

void boss_draw_hp_bar(int x, int y, int w, int left, int total, float time)
{
    float k = (total > 0) ? (float)left / (float)total : 0.0f;
    float flash = 0.75f + 0.25f * sinf(time * 8.0f);

    DrawText("DEMON KING", x, y, 14, (Color){ 255, 140, 150, 255 });
    DrawRectangle(x, y + 20, w, 16, (Color){ 40, 10, 24, 255 });
    DrawRectangle(x, y + 20, (int)((float)w * k), 16, Fade((Color){ 230, 40, 60, 255 }, flash));
    DrawRectangle(x, y + 20, (int)((float)w * k), 5, Fade(WHITE, 0.25f));
    DrawRectangleLines(x, y + 20, w, 16, (Color){ 255, 120, 130, 255 });
    for (int i = 1; i < total; i++)                                   /* one notch per sword */
        DrawRectangle(x + (int)((float)w * (float)i / (float)total), y + 20, 1, 16, (Color){ 20, 0, 10, 255 });
}

void boss_draw_arena_decor(const Layout *l, const Game *g, float time)
{
    float w = (float)(l->cell * g->width), h = (float)(l->cell * g->height);
    float cx = (float)l->ox + w * 0.5f, cy = (float)l->oy + h * 0.46f;
    float s = (h < w ? h : w) * 0.20f;

    BeginScissorMode(l->ox, l->oy, (int)w, (int)h);
    draw_demon(cx, cy, s, time * 0.6f, 0.13f, 0.2f + 0.2f * sinf(time * 2.0f));
    for (int i = 0; i < 6; i++) {                                     /* glowing cracks in the ground */
        float a = 0.6f + (float)i * 1.05f;
        Vector2 p0 = { cx + cosf(a) * s * 1.6f, cy + sinf(a) * s * 1.6f };
        Vector2 p1 = { cx + cosf(a + 0.12f) * s * 2.6f, cy + sinf(a + 0.12f) * s * 2.6f };
        Vector2 p2 = { cx + cosf(a - 0.05f) * s * 3.8f, cy + sinf(a - 0.05f) * s * 3.8f };

        DrawLineEx(p0, p1, 2.0f, Fade((Color){ 255, 70, 40, 255 }, 0.20f));
        DrawLineEx(p1, p2, 2.0f, Fade((Color){ 255, 70, 40, 255 }, 0.14f));
    }
    EndScissorMode();
}

/* ------------------------------------------------------------------------- */
/* Story pieces                                                              */
/* ------------------------------------------------------------------------- */

/*
 * The hero of the story: our neon snake, drawn as a chain of circles.
 * mood 0 = happy, 1 = scared (big eyes, shaking), 2 = determined.
 */
static void story_snake(float hx, float hy, int len, float time, float wiggle, int mood)
{
    for (int i = len - 1; i >= 0; i--) {
        float k = (float)i / (float)len;
        float x = hx - (float)i * 17.0f;
        float y = hy + sinf(time * 4.0f - (float)i * 0.55f) * wiggle;
        Color c = mixc((Color){ 110, 255, 160, 255 }, (Color){ 0, 130, 120, 255 }, k);

        if (mood == 1) {
            x += sinf(time * 55.0f + (float)i) * 2.0f;
            y += cosf(time * 61.0f + (float)i) * 2.0f;
        }
        DrawCircleV((Vector2){ x, y }, 12.0f - 3.0f * k, c);
        if (i == 0) {
            float er = (mood == 1) ? 5.5f : 4.0f;

            DrawCircleV((Vector2){ x + 4.0f, y - 5.0f }, er, WHITE);
            DrawCircleV((Vector2){ x + 4.0f, y + 5.0f }, er, WHITE);
            DrawCircleV((Vector2){ x + 5.5f, y - 5.0f }, (mood == 1) ? 1.5f : 2.4f, (Color){ 10, 20, 30, 255 });
            DrawCircleV((Vector2){ x + 5.5f, y + 5.0f }, (mood == 1) ? 1.5f : 2.4f, (Color){ 10, 20, 30, 255 });
            if (mood == 2) {                                           /* angry eyebrows */
                DrawLineEx((Vector2){ x - 1.0f, y - 11.0f }, (Vector2){ x + 9.0f, y - 7.0f }, 2.5f, (Color){ 10, 20, 30, 255 });
                DrawLineEx((Vector2){ x - 1.0f, y + 11.0f }, (Vector2){ x + 9.0f, y + 7.0f }, 2.5f, (Color){ 10, 20, 30, 255 });
            }
            if (mood == 1)                                             /* a sweat drop */
                DrawCircleV((Vector2){ x - 8.0f, y - 14.0f - fmodf(time * 20.0f, 8.0f) }, 2.5f, (Color){ 150, 220, 255, 255 });
        }
    }
}

/* Sky, sun, clouds and hills. darkness 0 = sunny meadow, 1 = the Demon King's night. */
static void story_scenery(float t, float darkness)
{
    Color top = mixc((Color){ 90, 170, 255, 255 }, (Color){ 18, 0, 22, 255 }, darkness);
    Color bot = mixc((Color){ 255, 215, 170, 255 }, (Color){ 90, 8, 30, 255 }, darkness);

    DrawRectangleGradientV(0, 0, SCREEN_W, SCREEN_H, top, bot);
    if (darkness < 0.95f) {                                           /* the sun sinks as it gets dark */
        float sy = 150.0f + darkness * 260.0f;

        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircleV((Vector2){ 790.0f, sy }, 90.0f, Fade((Color){ 255, 220, 120, 255 }, 0.12f * (1.0f - darkness)));
        EndBlendMode();
        DrawCircleV((Vector2){ 790.0f, sy }, 46.0f, Fade((Color){ 255, 235, 150, 255 }, 1.0f - darkness));
    }
    for (int i = 0; i < 4; i++) {                                     /* clouds drift to the left */
        float x = fmodf((float)(i * 290) - t * (12.0f + (float)i * 4.0f) + 1200.0f, 1200.0f) - 120.0f;
        float y = 130.0f + (float)(i % 2) * 50.0f + (float)i * 12.0f;
        Color cc = mixc((Color){ 255, 255, 255, 255 }, (Color){ 70, 20, 50, 255 }, darkness);

        DrawEllipse((int)x, (int)y, 60.0f, 20.0f, Fade(cc, 0.85f));
        DrawEllipse((int)x + 35, (int)y - 10, 40.0f, 18.0f, Fade(cc, 0.85f));
    }
    Color h1 = mixc((Color){ 60, 170, 110, 255 }, (Color){ 40, 8, 40, 255 }, darkness);
    Color h2 = mixc((Color){ 40, 140, 90, 255 }, (Color){ 25, 4, 28, 255 }, darkness);
    DrawCircle(120, 700, 300.0f, h1);
    DrawCircle(640, 760, 340.0f, h1);
    DrawCircle(980, 690, 280.0f, h1);
    DrawRectangle(0, (int)GROUND_Y + 28, SCREEN_W, SCREEN_H, h2);
}

/* A jagged lightning bolt from the top of the screen to (x, y). */
static void lightning(float x, float y)
{
    Vector2 p = { x + 40.0f, 0.0f };

    for (int i = 1; i <= 7; i++) {
        Vector2 q = { x + ((i % 2) ? -26.0f : 24.0f) * (1.0f - (float)i / 8.0f), y * (float)i / 7.0f };

        DrawLineEx(p, q, 5.0f, Fade((Color){ 255, 250, 200, 255 }, 0.9f));
        DrawLineEx(p, q, 2.0f, WHITE);
        p = q;
    }
}

/* ------------------------------------------------------------------------- */
/* The opening                                                               */
/* ------------------------------------------------------------------------- */

/* Phase 1: the screen shakes, red alarm rings pulse and WARNING! flashes. */
static void draw_warning(float t)
{
    float shake = 8.0f * (1.0f - t / BOSS_WARNING_SEC);
    Camera2D cam = { 0 };
    float pulse = 0.5f + 0.5f * sinf(t * 12.0f);

    cam.offset = (Vector2){ sinf(t * 70.0f) * shake, cosf(t * 83.0f) * shake };
    cam.zoom = 1.0f;

    ClearBackground((Color){ 8, 0, 6, 255 });
    BeginMode2D(cam);
    DrawRectangle(-20, -20, SCREEN_W + 40, SCREEN_H + 40, Fade((Color){ 200, 0, 20, 255 }, 0.12f + 0.22f * pulse));
    for (int i = 0; i < 6; i++) {                                     /* alarm rings spreading out */
        float r = fmodf(t * 320.0f + (float)i * 120.0f, 720.0f);

        DrawCircleLines(SCREEN_W / 2, SCREEN_H / 2, r, Fade((Color){ 255, 50, 50, 255 }, 1.0f - r / 720.0f));
        DrawCircleLines(SCREEN_W / 2, SCREEN_H / 2, r + 1.0f, Fade((Color){ 255, 50, 50, 255 }, 0.6f * (1.0f - r / 720.0f)));
    }
    /* hazard stripes along the top and the bottom, sliding sideways */
    for (int band = 0; band < 2; band++) {
        float y0 = (band == 0) ? 90.0f : (float)SCREEN_H - 150.0f;
        float shift = fmodf(t * 160.0f * ((band == 0) ? 1.0f : -1.0f), 80.0f);

        DrawRectangle(0, (int)y0, SCREEN_W, 60, (Color){ 20, 0, 0, 255 });
        for (int i = -2; i < SCREEN_W / 80 + 3; i++) {
            float x = (float)i * 80.0f + shift;

            quad((Vector2){ x, y0 + 60.0f }, (Vector2){ x + 40.0f, y0 + 60.0f },
                 (Vector2){ x + 70.0f, y0 }, (Vector2){ x + 30.0f, y0 }, (Color){ 255, 200, 0, 255 });
        }
    }
    if (sinf(t * 14.0f) > -0.35f) {                                   /* blinking banner */
        centered("WARNING!", SCREEN_W / 2 + 4, SCREEN_H / 2 - 56, 110, (Color){ 60, 0, 0, 255 });
        centered("WARNING!", SCREEN_W / 2, SCREEN_H / 2 - 60, 110, (Color){ 255, 60, 60, 255 });
    }
    if (t > 0.8f)
        centered("A DARK PRESENCE APPROACHES...", SCREEN_W / 2, SCREEN_H / 2 + 70, 28, (Color){ 255, 200, 200, 255 });
    EndMode2D();
}

/* Scene A: a happy snake collects food in a sunny meadow. */
static void draw_scene_a(float t)
{
    float p = clamp01(t / (SCENE_B_START - SCENE_A_START));
    float hx = -40.0f + p * 1080.0f;
    float hy = 420.0f + sinf(hx * 0.02f) * 22.0f;

    story_scenery(t, 0.0f);
    for (int i = 0; i < 6; i++) {                                     /* the food it is collecting */
        float fx = 190.0f + (float)i * 150.0f;
        float fy = 420.0f + sinf(fx * 0.02f) * 22.0f;
        float since = (hx - fx) / 400.0f;                             /* seconds since it was eaten (roughly) */

        if (hx < fx)
            DrawCircleV((Vector2){ fx, fy }, 9.0f + sinf(t * 6.0f + (float)i) * 1.5f, (Color){ 255, 70, 100, 255 });
        else if (since < 0.35f)
            DrawCircleLines((int)fx, (int)fy, 10.0f + since * 120.0f, Fade((Color){ 255, 220, 120, 255 }, 1.0f - since / 0.35f));
    }
    story_snake(hx, hy, 9, t, 3.0f, 0);
}

/* Scene B: the sky turns dark, a sign says whose land this is. */
static void draw_scene_b(float t)
{
    float dark = smooth(t / 2.5f) * 0.85f;
    float x = -60.0f + smooth(t / 1.6f) * 400.0f;                    /* slides in, then stops */

    story_scenery(t + 20.0f, dark);
    if (t > 2.4f) {                                                   /* the ground starts to glow red */
        float k = clamp01((t - 2.4f) / 1.0f);

        for (int i = 0; i < 7; i++) {
            float a = 2.6f + (float)i * 0.42f;

            DrawLineEx((Vector2){ 640.0f, GROUND_Y + 40.0f },
                       (Vector2){ 640.0f + cosf(a) * 380.0f * k, GROUND_Y + 40.0f + fabsf(sinf(a)) * 110.0f * k },
                       3.0f, Fade((Color){ 255, 70, 40, 255 }, 0.7f * k));
        }
    }
    /* sign post */
    DrawRectangle(630, 340, 14, 160, (Color){ 70, 40, 30, 255 });
    DrawRectangle(520, 290, 240, 90, (Color){ 90, 55, 40, 255 });
    DrawRectangleLines(520, 290, 240, 90, (Color){ 40, 20, 15, 255 });
    centered("DEMON KING'S", 640, 302, 24, (Color){ 255, 80, 70, 255 });
    centered("LAND", 640, 332, 36, (Color){ 255, 80, 70, 255 });
    DrawCircleV((Vector2){ 640.0f, 268.0f }, 16.0f, (Color){ 235, 230, 215, 255 });   /* a skull on top of the sign */
    DrawCircleV((Vector2){ 633.0f, 266.0f }, 4.0f, (Color){ 20, 10, 20, 255 });
    DrawCircleV((Vector2){ 647.0f, 266.0f }, 4.0f, (Color){ 20, 10, 20, 255 });
    DrawRectangle(634, 276, 12, 8, (Color){ 235, 230, 215, 255 });

    story_snake(x, 440.0f, 9, t, (t < 1.6f) ? 3.0f : 0.0f, (t < 1.6f) ? 0 : 1);
    if (t > 1.8f) {                                                   /* the snake is shocked */
        float k = clamp01((t - 1.8f) / 0.3f);

        centered("?!", (int)x + 8, 360 - (int)(8.0f * k), 44, Fade((Color){ 255, 230, 90, 255 }, k));
    }
    if (t > 2.1f && t < 2.4f) {                                       /* lightning flashes */
        lightning(300.0f, 470.0f);
        DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(WHITE, 0.55f * (1.0f - (t - 2.1f) / 0.3f)));
    }
    if (t > 3.4f && t < 3.7f) {
        lightning(900.0f, 430.0f);
        DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(WHITE, 0.6f * (1.0f - (t - 3.4f) / 0.3f)));
    }
}

/* Scene C: the Demon King rises and laughs. */
static void draw_scene_c(float t)
{
    float rise = smooth(t / 1.6f);
    float size = 40.0f + 66.0f * rise;                                /* head size grows as he rises */
    float dy = 560.0f - 270.0f * rise;

    story_scenery(t + 40.0f, 0.92f);
    BeginBlendMode(BLEND_ADDITIVE);
    DrawCircleV((Vector2){ 640.0f, 300.0f }, 260.0f * rise, Fade((Color){ 255, 30, 30, 255 }, 0.12f));
    EndBlendMode();
    draw_demon(640.0f, dy, size, t, 1.0f, rise);
    story_snake(210.0f, 470.0f, 9, t, 0.0f, 1);                       /* trembling in front of him */

    if (t > 1.2f) {                                                   /* speech bubble */
        const char *line = "HA HA HA! Nobody leaves my land alive!";
        float k = clamp01((t - 1.2f) / 0.3f);

        DrawRectangleRounded((Rectangle){ 190.0f, 108.0f, 580.0f, 56.0f }, 0.3f, 6, Fade((Color){ 20, 0, 12, 255 }, 0.9f * k));
        DrawRectangleLinesEx((Rectangle){ 190.0f, 108.0f, 580.0f, 56.0f }, 2.0f, Fade((Color){ 255, 80, 70, 255 }, k));
        typed(line, 480, 124, 26, (Color){ 255, 220, 210, 255 }, (int)((t - 1.5f) * 22.0f));
    }
}

/* Scene D: swords fall from the sky and stick in the ground. */
static void draw_scene_d(float t)
{
    story_scenery(t + 60.0f, 0.92f);
    draw_demon(640.0f, 250.0f, 95.0f, t, 0.35f, 0.7f);                /* he is still watching */
    story_snake(150.0f, 470.0f, 9, t, 0.0f, (t > 2.5f) ? 2 : 1);

    for (int i = 0; i < BOSS_SWORDS; i++) {
        float ts = 0.3f + (float)i * BOSS_SWORD_DELAY;                           /* when this sword starts to fall */
        float x = 270.0f + (float)i * 84.0f;
        float land = 420.0f + (float)((i * 37) % 60);                 /* where its tip meets the ground */
        float k = clamp01((t - ts) / 0.45f);

        if (t < ts)
            continue;
        if (k < 1.0f) {
            float y = -100.0f + (land - 20.0f + 100.0f) * k * k;      /* speeds up as it falls */

            boss_draw_sword(x, y, 96.0f, 180.0f, 1.0f, t);
        } else {
            float since = t - ts - 0.45f;
            float wobble = sinf(since * 30.0f) * 6.0f * expf(-since * 6.0f);

            boss_draw_sword(x, land - 20.0f, 96.0f, 180.0f + wobble, 1.0f, t);
            if (since < 0.4f) {                                       /* dust and sparks where it lands */
                DrawCircleLines((int)x, (int)land + 28, 8.0f + since * 90.0f, Fade((Color){ 255, 230, 160, 255 }, 1.0f - since / 0.4f));
                DrawCircleLines((int)x, (int)land + 28, 4.0f + since * 60.0f, Fade(WHITE, 0.8f * (1.0f - since / 0.4f)));
            }
        }
    }
    if (t > 3.0f) {
        float k = clamp01((t - 3.0f) / 0.5f);

        centered("COLLECT ALL THE SWORDS", SCREEN_W / 2, 120, 44, Fade((Color){ 255, 225, 120, 255 }, k));
        centered("TO DEFEAT THE DEMON KING!", SCREEN_W / 2, 170, 36, Fade((Color){ 255, 120, 110, 255 }, k));
    }
}

/* The caption in the bottom cinema bar. */
static void draw_caption(float t)
{
    const char *line = NULL;
    float local = 0.0f;

    if (t >= SCENE_D_START) {
        line = "Swords fell from the sky. Only they can stop him!";
        local = t - SCENE_D_START;
    } else if (t >= SCENE_C_START) {
        line = "The Demon King awakes...";
        local = t - SCENE_C_START;
    } else if (t >= SCENE_B_START) {
        line = "...but it slipped into the Demon King's land!";
        local = t - SCENE_B_START;
    } else {
        line = "Our snake was happily collecting food...";
        local = t - SCENE_A_START;
    }
    typed(line, SCREEN_W / 2, SCREEN_H - 66, 28, WHITE, (int)(local * 26.0f));
}

void boss_draw_intro(float t)
{
    if (t < BOSS_WARNING_SEC - 0.8f) {
        draw_warning(t);
        return;
    }
    if (t < BOSS_WARNING_SEC) {                                       /* end of the warning: the cinema bars slide in */
        draw_warning(t);
        float k = smooth((t - (BOSS_WARNING_SEC - 0.8f)) / 0.8f);

        DrawRectangle(0, 0, SCREEN_W, (int)(BAR_H * k), BLACK);
        DrawRectangle(0, SCREEN_H - (int)(BAR_H * k), SCREEN_W, (int)(BAR_H * k) + 1, BLACK);
        return;
    }

    if (t < SCENE_B_START)
        draw_scene_a(t - SCENE_A_START);
    else if (t < SCENE_C_START)
        draw_scene_b(t - SCENE_B_START);
    else if (t < SCENE_D_START)
        draw_scene_c(t - SCENE_C_START);
    else
        draw_scene_d(t - SCENE_D_START);

    /* fade in from black at the start of the film and cross-fade between scenes */
    {
        float fade = 0.0f;
        float marks[3] = { SCENE_B_START, SCENE_C_START, SCENE_D_START };

        fade = 1.0f - clamp01((t - BOSS_WARNING_SEC) / 0.5f);
        for (int i = 0; i < 3; i++)
            if (t > marks[i] && t < marks[i] + 0.4f)
                fade = 1.0f - (t - marks[i]) / 0.4f;
        if (fade > 0.0f)
            DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, fade));
    }
    DrawRectangle(0, 0, SCREEN_W, (int)BAR_H, BLACK);                 /* cinema bars */
    DrawRectangle(0, SCREEN_H - (int)BAR_H, SCREEN_W, (int)BAR_H + 1, BLACK);
    draw_caption(t);
    if (t > SCENE_D_START + 3.8f && sinf(t * 8.0f) > -0.2f)
        centered("Press ENTER to fight!", SCREEN_W / 2, 30, 30, (Color){ 255, 225, 120, 255 });
    else if (t > BOSS_WARNING_SEC + 1.0f)
        centered("ENTER: skip", SCREEN_W - 80, 36, 16, (Color){ 150, 150, 170, 255 });
}

/* ------------------------------------------------------------------------- */
/* The end of the boss level                                                 */
/* ------------------------------------------------------------------------- */

void boss_draw_end(float t, bool won)
{
    float panel_k = smooth((t - 0.6f) / 0.5f);
    char text[64];

    if (won) {
        float fade = 1.0f - clamp01(t / 2.2f);

        DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade((Color){ 255, 235, 160, 255 }, 0.7f * (1.0f - clamp01(t / 0.6f))));
        DrawRectangle(0, 0, SCREEN_W, SCREEN_H, (Color){ 0, 0, 10, 140 });
        /* the Demon King shakes, flashes and crumbles away */
        draw_demon(SCREEN_W / 2 + sinf(t * 60.0f) * 8.0f * fade, 250.0f, 90.0f * (0.6f + 0.4f * fade), t * 2.0f, fade, 1.0f);
        for (int i = 0; i < BOSS_SWORDS; i++) {                        /* the swords circle around the winner */
            float a = t * 1.6f + (float)i * 6.2832f / (float)BOSS_SWORDS;
            float r = 110.0f + 50.0f * clamp01(t / 1.2f);

            boss_draw_sword(SCREEN_W / 2 + cosf(a) * r * 1.5f, 285.0f + sinf(a) * r * 0.55f, 62.0f,
                            a * 57.2958f + 90.0f, clamp01(t / 0.8f), t);
        }
        centered("DEMON KING DEFEATED!", SCREEN_W / 2, 410, 54, Fade((Color){ 255, 225, 100, 255 }, panel_k));
        snprintf(text, sizeof text, "+%d bonus points and +1 heart", BOSS_REWARD);
        centered(text, SCREEN_W / 2, 478, 24, Fade((Color){ 190, 255, 210, 255 }, panel_k));
    } else {
        DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade((Color){ 20, 0, 6, 255 }, 0.7f * clamp01(t / 0.6f)));
        draw_demon(SCREEN_W / 2, 230.0f, 100.0f + 6.0f * sinf(t * 7.0f), t, clamp01(t / 0.8f), 1.0f);
        centered("THE DEMON KING LAUGHS...", SCREEN_W / 2, 400, 48, Fade((Color){ 255, 90, 90, 255 }, panel_k));
        centered("You retreat to the meadow. Your run goes on.", SCREEN_W / 2, 466, 24, Fade((Color){ 230, 200, 210, 255 }, panel_k));
    }
    if (t > BOSS_END_MIN_SEC && sinf(t * 6.0f) > -0.3f)
        centered("ENTER: back to the game", SCREEN_W / 2, 548, 22, (Color){ 220, 225, 255, 255 });
}
