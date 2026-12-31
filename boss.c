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

#define TOP_BAR   64.0f             /* black cinema bars during a story         */
#define BOT_BAR  140.0f             /* the bottom bar holds the dialogue box    */
#define GROUND_Y 450.0f             /* where the ground is in the story scenes  */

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

/* True if `at` lies in the time span (t0, t1]. */
static bool crossed(float t0, float t1, float at)
{
    return t0 < at && t1 >= at;
}


/* ------------------------------------------------------------------------- */
/* The Demon King                                                            */
/* ------------------------------------------------------------------------- */

/* A curved horn: three thick line pieces that get thinner towards the tip. */
static void draw_horn(float bx, float by, float side, float s, float alpha)
{
    Vector2 p0 = { bx, by };
    Vector2 p1 = { bx + side * s * 0.45f, by - s * 0.55f };
    Vector2 p2 = { bx + side * s * 0.62f, by - s * 1.2f };
    Vector2 p3 = { bx + side * s * 0.42f, by - s * 1.85f };
    Color bone = Fade((Color){ 236, 226, 200, 255 }, alpha);
    Color ridge = Fade((Color){ 140, 120, 96, 255 }, alpha);

    DrawLineEx(p0, p1, s * 0.34f, bone);
    DrawLineEx(p1, p2, s * 0.25f, bone);
    DrawLineEx(p2, p3, s * 0.12f, bone);
    DrawCircleV(p1, s * 0.17f, bone);
    DrawCircleV(p2, s * 0.125f, bone);
    for (int i = 1; i <= 3; i++) {                                    /* rings along the horn */
        Vector2 a = { p0.x + (p1.x - p0.x) * (float)i / 4.0f, p0.y + (p1.y - p0.y) * (float)i / 4.0f };
        DrawLineEx((Vector2){ a.x - s * 0.15f, a.y + s * 0.04f }, (Vector2){ a.x + s * 0.15f, a.y - s * 0.04f }, 2.0f, ridge);
    }
}

/*
 * The Demon King, from the head (size s) down to his cape, shoulder armour,
 * a staff with a burning orb and clawed hands.
 *   anger     0..1 how red he is
 *   flash     0..1 white hit flash
 *   crack     0..1 glowing cracks across his body
 *   dissolve  0..1 he turns to ash from the top downwards
 */
static void draw_demon_king(float cx, float cy, float s, float time, float alpha,
                            float anger, float flash, float crack, float dissolve)
{
    Color skin = mixc((Color){ 100, 24, 56, 255 }, (Color){ 170, 30, 46, 255 }, anger);
    Color skin_dark = mixc(skin, (Color){ 20, 0, 16, 255 }, 0.45f);
    Color armor = (Color){ 42, 10, 38, 255 };
    Color armor2 = (Color){ 78, 20, 58, 255 };
    Color gold = (Color){ 255, 205, 80, 255 };
    float jaw = 0.5f + 0.5f * sinf(time * 7.0f);                      /* laughing */
    float cut_y = cy - 2.6f * s + dissolve * 5.4f * s;

    if (alpha <= 0.0f || dissolve >= 1.0f)
        return;

    BeginBlendMode(BLEND_ADDITIVE);                                   /* red aura */
    for (int k = 0; k < 5; k++)
        DrawCircleV((Vector2){ cx, cy + s * 0.5f }, s * (2.5f - 0.3f * (float)k), Fade((Color){ 255, 30, 40, 255 }, 0.028f * alpha));
    EndBlendMode();
    if (dissolve > 0.0f)
        BeginScissorMode((int)(cx - 3.5f * s), (int)cut_y, (int)(7.0f * s), (int)(5.4f * s * (1.0f - dissolve)) + 1);

    /* cape: red lining behind, dark cloth in front, with a high spiked collar */
    quad((Vector2){ cx - 2.1f * s, cy + 2.8f * s }, (Vector2){ cx + 2.1f * s, cy + 2.8f * s },
         (Vector2){ cx + 1.45f * s, cy + 0.3f * s }, (Vector2){ cx - 1.45f * s, cy + 0.3f * s }, Fade((Color){ 130, 12, 34, 255 }, alpha));
    quad((Vector2){ cx - 1.7f * s, cy + 2.8f * s }, (Vector2){ cx + 1.7f * s, cy + 2.8f * s },
         (Vector2){ cx + 1.1f * s, cy + 0.4f * s }, (Vector2){ cx - 1.1f * s, cy + 0.4f * s }, Fade((Color){ 36, 8, 30, 255 }, alpha));
    for (int side = -1; side <= 1; side += 2) {
        float f = (float)side;

        tri((Vector2){ cx + f * 1.5f * s, cy + 0.7f * s }, (Vector2){ cx + f * 0.8f * s, cy + 0.1f * s },
            (Vector2){ cx + f * 2.0f * s, cy - 1.2f * s }, Fade((Color){ 58, 12, 44, 255 }, alpha));
        tri((Vector2){ cx + f * 1.25f * s, cy + 0.6f * s }, (Vector2){ cx + f * 0.8f * s, cy + 0.2f * s },
            (Vector2){ cx + f * 1.5f * s, cy - 0.6f * s }, Fade((Color){ 150, 16, 40, 255 }, alpha));
    }
    /* chest armour with a glowing gem and plate lines */
    quad((Vector2){ cx - 1.0f * s, cy + 0.75f * s }, (Vector2){ cx + 1.0f * s, cy + 0.75f * s },
         (Vector2){ cx + 0.8f * s, cy + 2.6f * s }, (Vector2){ cx - 0.8f * s, cy + 2.6f * s }, Fade(armor2, alpha));
    for (int i = 0; i < 3; i++)
        DrawLineEx((Vector2){ cx - (0.92f - 0.07f * (float)i) * s, cy + (1.7f + 0.3f * (float)i) * s },
                   (Vector2){ cx + (0.92f - 0.07f * (float)i) * s, cy + (1.7f + 0.3f * (float)i) * s }, 2.0f, Fade(armor, alpha));
    DrawCircleV((Vector2){ cx, cy + 1.25f * s }, s * 0.24f, Fade(gold, alpha));
    DrawCircleV((Vector2){ cx, cy + 1.25f * s }, s * 0.16f, Fade((Color){ 230, 30, 50, 255 }, alpha));
    BeginBlendMode(BLEND_ADDITIVE);
    DrawCircleV((Vector2){ cx, cy + 1.25f * s }, s * (0.35f + 0.06f * sinf(time * 5.0f)), Fade((Color){ 255, 60, 60, 255 }, 0.25f * alpha));
    EndBlendMode();

    /* shoulder armour with spikes, arms and claws */
    for (int side = -1; side <= 1; side += 2) {
        float f = (float)side;
        Vector2 sh = { cx + f * 1.3f * s, cy + 0.95f * s };
        Vector2 hand = { cx + f * 1.75f * s, cy + ((side < 0) ? 2.0f : 1.35f) * s };

        DrawLineEx(sh, hand, s * 0.34f, Fade(armor, alpha));
        DrawCircleV(hand, s * 0.22f, Fade(skin, alpha));
        for (int c = -1; c <= 1; c++)                                 /* claws */
            tri((Vector2){ hand.x + (float)c * s * 0.1f - s * 0.04f, hand.y + s * 0.1f },
                (Vector2){ hand.x + (float)c * s * 0.1f + s * 0.04f, hand.y + s * 0.1f },
                (Vector2){ hand.x + (float)c * s * 0.14f, hand.y + s * 0.42f }, Fade((Color){ 240, 230, 210, 255 }, alpha));
        DrawCircleV(sh, s * 0.58f, Fade(armor2, alpha));
        DrawCircleV(sh, s * 0.42f, Fade(armor, alpha));
        DrawCircleV(sh, s * 0.18f, Fade(gold, alpha));
        tri((Vector2){ sh.x - s * 0.14f, sh.y - s * 0.45f }, (Vector2){ sh.x + s * 0.14f, sh.y - s * 0.45f },
            (Vector2){ sh.x + f * s * 0.05f, sh.y - s * 1.15f }, Fade((Color){ 200, 190, 170, 255 }, alpha));
        tri((Vector2){ sh.x + f * s * 0.3f, sh.y - s * 0.3f }, (Vector2){ sh.x + f * s * 0.5f, sh.y - s * 0.05f },
            (Vector2){ sh.x + f * s * 0.95f, sh.y - s * 0.7f }, Fade((Color){ 200, 190, 170, 255 }, alpha));
    }
    /* staff in his right hand with a burning orb */
    {
        Vector2 base = { cx + 1.75f * s, cy + 2.9f * s };
        Vector2 top = { cx + 1.75f * s, cy - 0.9f * s };

        DrawLineEx(base, top, s * 0.12f, Fade((Color){ 70, 44, 36, 255 }, alpha));
        BeginBlendMode(BLEND_ADDITIVE);
        for (int k = 0; k < 4; k++)
            DrawCircleV((Vector2){ top.x, top.y - s * 0.25f }, s * (0.62f - 0.12f * (float)k), Fade((Color){ 190, 70, 255, 255 }, 0.12f * alpha));
        EndBlendMode();
        DrawCircleV((Vector2){ top.x, top.y - s * 0.25f }, s * 0.26f, Fade((Color){ 170, 60, 250, 255 }, alpha));
        DrawCircleV((Vector2){ top.x - s * 0.07f, top.y - s * 0.32f }, s * 0.09f, Fade(WHITE, 0.7f * alpha));
        for (int f = 0; f < 3; f++) {                                 /* flames flicker around the orb */
            float fl = 0.6f + 0.4f * sinf(time * 11.0f + (float)f * 2.0f);

            tri((Vector2){ top.x + ((float)f - 1.0f) * s * 0.16f - s * 0.07f, top.y - s * 0.4f },
                (Vector2){ top.x + ((float)f - 1.0f) * s * 0.16f + s * 0.07f, top.y - s * 0.4f },
                (Vector2){ top.x + ((float)f - 1.0f) * s * 0.2f, top.y - s * (0.7f + 0.3f * fl) }, Fade((Color){ 220, 120, 255, 255 }, 0.85f * alpha));
        }
    }

    /* ears and horns */
    for (int side = -1; side <= 1; side += 2) {
        float f = (float)side;

        tri((Vector2){ cx + f * s * 0.9f, cy - s * 0.2f }, (Vector2){ cx + f * s * 1.55f, cy - s * 0.65f },
            (Vector2){ cx + f * s * 0.88f, cy + s * 0.35f }, Fade(skin_dark, alpha));
        draw_horn(cx + f * s * 0.55f, cy - s * 0.62f, f, s, alpha);
    }
    /* head */
    DrawCircleV((Vector2){ cx, cy }, s, Fade(skin, alpha));
    DrawCircleV((Vector2){ cx, cy + s * 0.55f }, s * 0.7f, Fade(skin, alpha));
    DrawCircleV((Vector2){ cx - s * 0.32f, cy - s * 0.38f }, s * 0.5f, Fade(mixc(skin, WHITE, 0.14f), alpha));
    DrawCircleV((Vector2){ cx, cy - s * 0.6f }, s * 0.14f, Fade(gold, alpha));                    /* forehead gem */
    DrawCircleV((Vector2){ cx, cy - s * 0.6f }, s * 0.09f, Fade((Color){ 255, 40, 60, 255 }, alpha));
    for (int side = -1; side <= 1; side += 2) {
        float f = (float)side;
        float ex = cx + f * s * 0.45f, ey = cy - s * 0.1f;

        DrawLineEx((Vector2){ cx + f * s * 0.85f, cy - s * 0.58f }, (Vector2){ cx + f * s * 0.08f, cy - s * 0.2f },
                   s * 0.2f, Fade((Color){ 36, 4, 22, 255 }, alpha));                          /* heavy angry brow */
        tri((Vector2){ ex - f * s * 0.3f, ey - s * 0.04f }, (Vector2){ ex + f * s * 0.3f, ey - s * 0.2f },
            (Vector2){ ex + f * s * 0.3f, ey + s * 0.2f }, Fade((Color){ 255, 232, 70, 255 }, alpha));
        DrawEllipse((int)(ex + f * s * 0.06f), (int)ey, s * 0.035f, s * 0.13f, Fade((Color){ 120, 0, 10, 255 }, alpha));   /* slit pupil */
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircleV((Vector2){ ex, ey }, s * (0.32f + 0.1f * anger), Fade((Color){ 255, 80, 30, 255 }, 0.18f * alpha));
        EndBlendMode();
        DrawEllipse((int)(cx + f * s * 0.07f), (int)(cy + s * 0.24f), s * 0.035f, s * 0.05f, Fade((Color){ 30, 0, 12, 255 }, alpha));   /* nostrils */
        for (int k = 0; k < 3; k++)                                                            /* cheek scars */
            DrawLineEx((Vector2){ cx + f * s * (0.7f + 0.05f * (float)k), cy + s * (0.1f + 0.1f * (float)k) },
                       (Vector2){ cx + f * s * (0.9f + 0.05f * (float)k), cy + s * (0.2f + 0.1f * (float)k) }, 2.0f,
                       Fade((Color){ 40, 4, 20, 255 }, 0.8f * alpha));
    }
    /* mouth: fangs on top, tusks below */
    {
        float my = cy + s * 0.5f, mw = s * 0.66f, mh = s * (0.12f + 0.3f * jaw);

        quad((Vector2){ cx - mw, my }, (Vector2){ cx + mw, my }, (Vector2){ cx + mw * 0.75f, my + mh }, (Vector2){ cx - mw * 0.75f, my + mh },
             Fade((Color){ 24, 0, 12, 255 }, alpha));
        DrawEllipse((int)cx, (int)(my + mh * 0.8f), mw * 0.4f, mh * 0.28f, Fade((Color){ 200, 40, 70, 255 }, alpha));
        for (int i = 0; i < 6; i++) {
            float tx = cx - mw + (2.0f * mw) * ((float)i + 0.5f) / 6.0f;
            float ln = (i == 0 || i == 5) ? 0.3f : 0.14f;

            tri((Vector2){ tx - s * 0.06f, my }, (Vector2){ tx + s * 0.06f, my }, (Vector2){ tx, my + s * ln }, Fade((Color){ 255, 250, 235, 255 }, alpha));
        }
        for (int side = -1; side <= 1; side += 2)
            tri((Vector2){ cx + (float)side * mw * 0.85f - s * 0.06f, my + mh }, (Vector2){ cx + (float)side * mw * 0.85f + s * 0.06f, my + mh },
                (Vector2){ cx + (float)side * mw * 0.92f, my + mh - s * 0.3f }, Fade((Color){ 240, 232, 205, 255 }, alpha));
    }
    /* glowing cracks that grow with `crack` */
    if (crack > 0.0f) {
        int n = 2 + (int)(crack * 10.0f);

        BeginBlendMode(BLEND_ADDITIVE);
        for (int i = 0; i < n; i++) {
            Vector2 p0 = { cx + (float)(((i * 37) % 11) - 5) * s * 0.17f, cy + (float)(((i * 53) % 13) - 4) * s * 0.3f };
            Vector2 p1 = { p0.x + cosf((float)i * 1.9f) * s * 0.5f, p0.y + sinf((float)i * 1.9f) * s * 0.5f };
            Vector2 p2 = { p1.x + cosf((float)i * 2.7f) * s * 0.35f, p1.y + sinf((float)i * 2.7f) * s * 0.35f };

            DrawLineEx(p0, p1, 5.0f, Fade((Color){ 255, 120, 30, 255 }, 0.35f * alpha));
            DrawLineEx(p1, p2, 4.0f, Fade((Color){ 255, 120, 30, 255 }, 0.35f * alpha));
            DrawLineEx(p0, p1, 2.0f, Fade((Color){ 255, 240, 160, 255 }, alpha));
            DrawLineEx(p1, p2, 2.0f, Fade((Color){ 255, 240, 160, 255 }, alpha));
        }
        EndBlendMode();
    }
    for (int i = 0; i < 7; i++) {                                     /* embers drifting up */
        float u = fmodf(time * 0.35f + (float)i * 0.143f, 1.0f);

        DrawCircleV((Vector2){ cx + sinf((float)i * 3.1f + time) * s * 1.4f, cy + 2.4f * s - u * 4.4f * s }, 2.0f + (float)(i % 3),
                    Fade((Color){ 255, 150, 60, 255 }, (1.0f - u) * 0.8f * alpha));
    }
    if (flash > 0.0f) {
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircleV((Vector2){ cx, cy + s * 0.6f }, s * 2.6f, Fade(WHITE, 0.55f * flash));
        EndBlendMode();
    }
    if (dissolve > 0.0f) {
        EndScissorMode();
        for (int i = 0; i < 46; i++) {                                /* ash flying off the edge that moves down */
            float r1 = (float)((i * 7919) % 1000) / 1000.0f;
            float r2 = (float)((i * 104729) % 1000) / 1000.0f;
            float life = fmodf(time * 0.9f + r2, 1.0f);

            DrawCircleV((Vector2){ cx + (r1 - 0.5f) * 5.6f * s + sinf(time * 3.0f + (float)i) * 6.0f, cut_y - life * 1.6f * s },
                        1.5f + 2.5f * r2, Fade(mixc((Color){ 255, 160, 60, 255 }, (Color){ 90, 70, 70, 255 }, life), (1.0f - life) * 0.9f));
        }
    }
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
/* The Demon Engineer (the Demon King's older brother) and his code world    */
/* ------------------------------------------------------------------------- */

/* Falling code, like in the movies: columns of letters and digits. */
static void code_rain(float t, float strength)
{
    static const char SET[] = "01{}[]<>/;=+*#$&01";
    int n = (int)sizeof SET - 1;

    for (int col = 0; col < 32; col++) {
        float speed = 70.0f + (float)((col * 37) % 90);
        float head = fmodf(t * speed + (float)(col * 97), (float)SCREEN_H + 300.0f) - 150.0f;

        for (int r = 0; r < 12; r++) {
            char buf[2];
            float k = 1.0f - (float)r / 12.0f;
            Color c = (r == 0) ? (Color){ 220, 255, 230, 255 } : (Color){ 40, 230, 130, 255 };

            buf[0] = SET[(col * 7 + r * 13 + (int)(t * 3.0f)) % n];
            buf[1] = '\0';
            DrawText(buf, col * 31 + 8, (int)(head - (float)r * 20.0f), 18, Fade(c, 0.5f * k * strength));
        }
    }
}

/* The dark "inside of a computer" scenery: gradient, code rain, a glowing grid floor. */
static void engineer_scenery(float t, float strength)
{
    float vx = (float)SCREEN_W / 2.0f, vy = GROUND_Y - 80.0f;

    DrawRectangleGradientV(0, 0, SCREEN_W, SCREEN_H, (Color){ 3, 8, 28, 255 }, (Color){ 6, 46, 66, 255 });
    code_rain(t, strength);
    DrawRectangle(0, (int)GROUND_Y + 28, SCREEN_W, SCREEN_H, (Color){ 5, 16, 36, 255 });
    DrawRectangle(0, (int)GROUND_Y + 28, SCREEN_W, 3, Fade((Color){ 60, 230, 255, 255 }, 0.8f));
    for (int k = 1; k <= 6; k++) {                                    /* grid lines going away */
        float y = GROUND_Y + 28.0f + (float)(k * k) * 3.2f;

        DrawLineEx((Vector2){ 0, y }, (Vector2){ SCREEN_W, y }, 1.0f, Fade((Color){ 60, 230, 255, 255 }, 0.28f));
    }
    for (int i = -6; i <= 6; i++) {
        float x1 = vx + (float)i * 150.0f;

        DrawLineEx((Vector2){ vx + (float)i * 40.0f, GROUND_Y + 28.0f }, (Vector2){ x1, SCREEN_H }, 1.0f, Fade((Color){ 60, 230, 255, 255 }, 0.22f));
    }
    (void)vy;
}

/* A small code window: title bar, colored lines that scroll, a blinking cursor. */
static void code_window(float x, float y, float w, float h, float t, float alpha)
{
    DrawRectangle((int)x, (int)y, (int)w, (int)h, Fade((Color){ 4, 20, 40, 255 }, 0.85f * alpha));
    DrawRectangleLines((int)x, (int)y, (int)w, (int)h, Fade((Color){ 60, 230, 255, 255 }, alpha));
    DrawRectangle((int)x, (int)y, (int)w, 12, Fade((Color){ 60, 230, 255, 255 }, 0.7f * alpha));
    for (int i = 0; i < 6; i++) {
        float ph = fmodf(t * 0.8f + (float)i * 0.31f, 1.0f);
        float lw = w * (0.25f + 0.5f * (float)((i * 53) % 10) / 10.0f);
        Color c = (i % 3 == 0) ? (Color){ 255, 170, 80, 255 } : (i % 3 == 1) ? (Color){ 120, 255, 160, 255 } : (Color){ 150, 190, 255, 255 };

        DrawRectangle((int)(x + 8.0f + (float)(i % 2) * 10.0f), (int)(y + 20.0f + (float)i * (h - 28.0f) / 6.0f), (int)(lw * (0.6f + 0.4f * ph)), 4, Fade(c, 0.85f * alpha));
    }
    if (sinf(t * 7.0f) > 0.0f)
        DrawRectangle((int)(x + 8.0f), (int)(y + h - 12.0f), 6, 8, Fade(WHITE, alpha));
}

/*
 * The Demon Engineer: a red demon in a hoodie, headphones, round glasses, horns,
 * typing on a floating keyboard, with a code window and a coffee mug floating next to him.
 *   anger 0..1, flash 0..1 white flash, glitch 0..1 digital noise, dissolve 0..1 turns into pixels top-down
 */
static void draw_engineer(float cx, float cy, float s, float time, float alpha,
                          float anger, float flash, float glitch, float dissolve)
{
    Color skin = mixc((Color){ 150, 34, 62, 255 }, (Color){ 200, 36, 52, 255 }, anger);
    Color skin_dark = mixc(skin, (Color){ 20, 0, 16, 255 }, 0.45f);
    Color hood = (Color){ 26, 38, 86, 255 };
    Color hood2 = (Color){ 46, 64, 128, 255 };
    Color cyan = (Color){ 60, 230, 255, 255 };
    float cut_y = cy - 2.6f * s + dissolve * 5.4f * s;
    float bob = sinf(time * 18.0f);

    if (alpha <= 0.0f || dissolve >= 1.0f)
        return;

    BeginBlendMode(BLEND_ADDITIVE);                                   /* cyan aura */
    for (int k = 0; k < 5; k++)
        DrawCircleV((Vector2){ cx, cy + s * 0.5f }, s * (2.5f - 0.3f * (float)k), Fade(cyan, 0.03f * alpha));
    EndBlendMode();

    /* the things next to him do not dissolve with a scissor, they fade instead */
    code_window(cx - 3.3f * s, cy - 0.2f * s, 2.0f * s, 1.5f * s, time, alpha * (1.0f - dissolve));
    {
        float mx = cx + 2.45f * s, my = cy + 1.6f * s + sinf(time * 2.0f) * 4.0f;
        float a = alpha * (1.0f - dissolve);

        DrawRectangle((int)(mx - s * 0.3f), (int)(my - s * 0.3f), (int)(s * 0.6f), (int)(s * 0.65f), Fade(WHITE, a));
        DrawRectangle((int)(mx - s * 0.3f), (int)(my - s * 0.3f), (int)(s * 0.6f), (int)(s * 0.12f), Fade((Color){ 110, 60, 40, 255 }, a));
        DrawCircleLines((int)(mx + s * 0.36f), (int)(my + s * 0.02f), s * 0.17f, Fade(WHITE, a));
        for (int i = 0; i < 3; i++) {                                 /* steam */
            float u = fmodf(time * 0.6f + (float)i * 0.33f, 1.0f);

            DrawCircleV((Vector2){ mx + sinf(time * 3.0f + (float)i * 2.0f) * s * 0.1f + ((float)i - 1.0f) * s * 0.14f, my - s * 0.35f - u * s * 0.9f },
                        3.0f, Fade(WHITE, 0.45f * (1.0f - u) * a));
        }
    }
    if (dissolve > 0.0f)
        BeginScissorMode((int)(cx - 4.0f * s), (int)cut_y, (int)(8.0f * s), (int)(5.4f * s * (1.0f - dissolve)) + 1);

    /* hood behind the head, then the hoodie body */
    DrawCircleV((Vector2){ cx, cy + s * 0.25f }, s * 1.35f, Fade(hood, alpha));
    quad((Vector2){ cx - 1.55f * s, cy + 0.9f * s }, (Vector2){ cx + 1.55f * s, cy + 0.9f * s },
         (Vector2){ cx + 1.9f * s, cy + 2.9f * s }, (Vector2){ cx - 1.9f * s, cy + 2.9f * s }, Fade(hood, alpha));
    DrawCircleV((Vector2){ cx - 1.45f * s, cy + 1.1f * s }, s * 0.55f, Fade(hood, alpha));
    DrawCircleV((Vector2){ cx + 1.45f * s, cy + 1.1f * s }, s * 0.55f, Fade(hood, alpha));
    tri((Vector2){ cx - 0.55f * s, cy + 0.8f * s }, (Vector2){ cx + 0.55f * s, cy + 0.8f * s }, (Vector2){ cx, cy + 1.7f * s }, Fade(skin_dark, alpha));
    quad((Vector2){ cx - 0.9f * s, cy + 2.2f * s }, (Vector2){ cx + 0.9f * s, cy + 2.2f * s },
         (Vector2){ cx + 1.1f * s, cy + 2.9f * s }, (Vector2){ cx - 1.1f * s, cy + 2.9f * s }, Fade(hood2, alpha));      /* pocket */
    for (int side = -1; side <= 1; side += 2) {                       /* drawstrings with beads */
        float x = cx + (float)side * s * 0.3f;

        DrawLineEx((Vector2){ x, cy + 1.05f * s }, (Vector2){ x, cy + 1.95f * s }, 3.0f, Fade(WHITE, alpha));
        DrawCircleV((Vector2){ x, cy + 1.97f * s }, s * 0.06f, Fade(cyan, alpha));
    }
    {
        const char *logo = "</>";
        int fs = (int)(s * 0.3f);

        DrawText(logo, (int)(cx - MeasureText(logo, fs) / 2), (int)(cy + 2.35f * s), fs, Fade(cyan, alpha));
    }
    /* arms and hands typing on a floating holographic keyboard */
    for (int side = -1; side <= 1; side += 2) {
        float f = (float)side;
        Vector2 sh = { cx + f * 1.45f * s, cy + 1.2f * s };
        Vector2 hand = { cx + f * 0.7f * s, cy + 2.55f * s + ((side < 0) ? bob : -bob) * s * 0.04f };

        DrawLineEx(sh, hand, s * 0.42f, Fade(hood, alpha));
        DrawCircleV(hand, s * 0.2f, Fade(skin, alpha));
    }
    BeginBlendMode(BLEND_ADDITIVE);
    for (int row = 0; row < 3; row++)
        for (int k = 0; k < 12; k++) {
            bool lit = (((int)(time * 9.0f) + k * 5 + row * 3) % 7) == 0;

            DrawRectangle((int)(cx - 1.35f * s + (float)k * s * 0.225f + (float)row * s * 0.04f), (int)(cy + 2.72f * s + (float)row * s * 0.1f),
                          (int)(s * 0.17f), (int)(s * 0.065f), Fade(lit ? WHITE : cyan, (lit ? 0.9f : 0.35f) * alpha));
        }
    EndBlendMode();

    /* ears, small horns, headphones */
    for (int side = -1; side <= 1; side += 2) {
        float f = (float)side;

        tri((Vector2){ cx + f * s * 0.9f, cy - s * 0.1f }, (Vector2){ cx + f * s * 1.5f, cy - s * 0.55f },
            (Vector2){ cx + f * s * 0.88f, cy + s * 0.4f }, Fade(skin_dark, alpha));
        draw_horn(cx + f * s * 0.5f, cy - s * 0.7f, f, s * 0.75f, alpha);
    }
    DrawCircleV((Vector2){ cx, cy }, s, Fade(skin, alpha));
    DrawCircleV((Vector2){ cx, cy + s * 0.55f }, s * 0.7f, Fade(skin, alpha));
    DrawCircleV((Vector2){ cx - s * 0.32f, cy - s * 0.38f }, s * 0.5f, Fade(mixc(skin, WHITE, 0.14f), alpha));
    for (int i = 0; i < 14; i++) {                                    /* the arc of the headphones over the head */
        float a0 = 3.14159f * (1.0f + (float)i / 14.0f), a1 = 3.14159f * (1.0f + (float)(i + 1) / 14.0f);

        DrawLineEx((Vector2){ cx + cosf(a0) * s * 1.08f, cy + 0.05f * s + sinf(a0) * s * 1.1f },
                   (Vector2){ cx + cosf(a1) * s * 1.08f, cy + 0.05f * s + sinf(a1) * s * 1.1f }, s * 0.14f, Fade((Color){ 40, 44, 60, 255 }, alpha));
    }
    for (int side = -1; side <= 1; side += 2) {
        DrawCircleV((Vector2){ cx + (float)side * s * 1.07f, cy + s * 0.1f }, s * 0.34f, Fade((Color){ 40, 44, 60, 255 }, alpha));
        DrawCircleV((Vector2){ cx + (float)side * s * 1.07f, cy + s * 0.1f }, s * 0.22f, Fade(cyan, 0.8f * alpha));
    }
    /* round glasses with a code reflection, tired glowing eyes behind them */
    for (int side = -1; side <= 1; side += 2) {
        float f = (float)side;
        float ex = cx + f * s * 0.42f, ey = cy - s * 0.08f;

        DrawCircleV((Vector2){ ex, ey }, s * 0.36f, Fade((Color){ 16, 18, 30, 255 }, alpha));
        DrawCircleV((Vector2){ ex, ey }, s * 0.31f, Fade((Color){ 20, 70, 90, 255 }, alpha));
        DrawCircleV((Vector2){ ex, ey }, s * 0.17f, Fade((Color){ 255, 190, 60, 255 }, alpha));
        DrawEllipse((int)ex, (int)ey, s * 0.04f, s * 0.14f, Fade((Color){ 60, 0, 10, 255 }, alpha));
        for (int k = 0; k < 3; k++)                                   /* tiny code lines in the glass */
            DrawRectangle((int)(ex - s * 0.24f), (int)(ey - s * 0.2f + (float)k * s * 0.07f), (int)(s * (0.12f + 0.08f * (float)((k + (int)(time * 4.0f)) % 3))), 2, Fade(cyan, 0.6f * alpha));
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircleV((Vector2){ ex, ey }, s * 0.4f, Fade(cyan, 0.12f * alpha));
        EndBlendMode();
        DrawLineEx((Vector2){ cx + f * s * 0.9f, cy - s * 0.52f - f * anger * s * 0.08f }, (Vector2){ cx + f * s * 0.1f, cy - s * 0.4f + f * anger * s * 0.08f },
                   s * 0.12f, Fade((Color){ 36, 4, 22, 255 }, alpha));                           /* eyebrows */
        DrawLineEx((Vector2){ ex - s * 0.28f, ey + s * 0.4f }, (Vector2){ ex + s * 0.28f, ey + s * 0.4f }, 3.0f, Fade(skin_dark, 0.8f * alpha));   /* eye bags */
    }
    DrawLineEx((Vector2){ cx - s * 0.1f, cy - s * 0.1f }, (Vector2){ cx + s * 0.1f, cy - s * 0.1f }, 4.0f, Fade((Color){ 16, 18, 30, 255 }, alpha));   /* bridge */
    for (int i = 0; i < 12; i++)                                      /* stubble */
        DrawCircleV((Vector2){ cx + (float)(((i * 37) % 13) - 6) * s * 0.07f, cy + s * (0.7f + 0.05f * (float)(i % 4)) }, 1.5f, Fade(skin_dark, alpha));
    {   /* a smug smirk, higher on one side, with one fang */
        Vector2 a = { cx - s * 0.35f, cy + s * 0.58f }, b = { cx, cy + s * 0.68f }, c = { cx + s * 0.4f, cy + s * 0.5f };

        DrawLineEx(a, b, 4.0f, Fade((Color){ 24, 0, 12, 255 }, alpha));
        DrawLineEx(b, c, 4.0f, Fade((Color){ 24, 0, 12, 255 }, alpha));
        tri((Vector2){ cx + s * 0.18f, cy + s * 0.64f }, (Vector2){ cx + s * 0.3f, cy + s * 0.58f }, (Vector2){ cx + s * 0.24f, cy + s * 0.8f }, Fade(WHITE, alpha));
    }
    if (glitch > 0.0f) {                                              /* digital noise: shifted colored bars */
        int n = 4 + (int)(glitch * 12.0f);

        BeginBlendMode(BLEND_ADDITIVE);
        for (int i = 0; i < n; i++) {
            float r1 = (float)((i * 7919 + (int)(time * 14.0f) * 131) % 1000) / 1000.0f;
            float r2 = (float)((i * 104729 + (int)(time * 14.0f) * 17) % 1000) / 1000.0f;

            DrawRectangle((int)(cx - 2.2f * s + r2 * s), (int)(cy - 1.5f * s + r1 * 4.2f * s), (int)(s * (1.0f + 2.5f * r2)), 3 + (int)(r1 * 8.0f),
                          Fade((i % 2) ? (Color){ 255, 40, 200, 255 } : cyan, (0.15f + 0.35f * glitch) * alpha));
        }
        EndBlendMode();
    }
    if (flash > 0.0f) {
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircleV((Vector2){ cx, cy + s * 0.6f }, s * 2.6f, Fade(WHITE, 0.55f * flash));
        EndBlendMode();
    }
    if (dissolve > 0.0f) {
        EndScissorMode();
        for (int i = 0; i < 60; i++) {                                /* he turns into square pixels */
            float r1 = (float)((i * 7919) % 1000) / 1000.0f;
            float r2 = (float)((i * 104729) % 1000) / 1000.0f;
            float life = fmodf(time * 0.9f + r2, 1.0f);
            float sz = 3.0f + 5.0f * r2;

            DrawRectangle((int)(cx + (r1 - 0.5f) * 5.6f * s), (int)(cut_y - life * 1.8f * s), (int)sz, (int)sz,
                          Fade((i % 2) ? cyan : (Color){ 120, 255, 160, 255 }, (1.0f - life) * 0.9f));
        }
    }
}

/* One letter tile: a glowing keyboard key with a letter. */
void boss_draw_letter(float cx, float cy, float size, char ch, float alpha, float time)
{
    char buf[2] = { ch, '\0' };
    int fs = (int)(size * 0.66f);
    Color cyan = (Color){ 60, 230, 255, 255 };
    float pulse = 0.6f + 0.4f * sinf(time * 4.0f + cx * 0.05f);

    BeginBlendMode(BLEND_ADDITIVE);
    DrawCircleV((Vector2){ cx, cy }, size * 0.85f, Fade(cyan, 0.10f * pulse * alpha));
    EndBlendMode();
    DrawRectangle((int)(cx - size * 0.45f), (int)(cy - size * 0.45f), (int)(size * 0.9f), (int)(size * 0.9f), Fade((Color){ 6, 24, 48, 255 }, 0.92f * alpha));
    DrawRectangleLinesEx((Rectangle){ cx - size * 0.45f, cy - size * 0.45f, size * 0.9f, size * 0.9f }, 2.0f, Fade(cyan, alpha));
    DrawRectangle((int)(cx - size * 0.38f), (int)(cy - size * 0.40f), (int)(size * 0.76f), (int)(size * 0.12f), Fade(WHITE, 0.14f * alpha));
    DrawText(buf, (int)(cx - (float)MeasureText(buf, fs) / 2.0f), (int)(cy - (float)fs / 2.0f), fs, Fade((Color){ 190, 255, 215, 255 }, alpha));
}

void boss_draw_crown(float cx, float cy, float size, int dir, float time)
{
    Color gold = (Color){ 255, 205, 70, 255 };
    float fx = (dir == DIR_LEFT) ? -1.0f : (dir == DIR_RIGHT) ? 1.0f : 0.0f;
    float fy = (dir == DIR_UP) ? -1.0f : (dir == DIR_DOWN) ? 1.0f : 0.0f;
    float px = cx - fx * size * 0.12f, py = cy - size * 0.38f - fy * size * 0.12f;      /* crown sits on top of the head */
    float w = size * 0.5f;

    quad((Vector2){ px - w, py + size * 0.1f }, (Vector2){ px + w, py + size * 0.1f }, (Vector2){ px + w, py - size * 0.06f }, (Vector2){ px - w, py - size * 0.06f }, gold);
    for (int i = 0; i < 3; i++)
        tri((Vector2){ px - w + (float)i * w * 0.66f, py - size * 0.06f }, (Vector2){ px - w + (float)i * w * 0.66f + w * 0.66f, py - size * 0.06f },
            (Vector2){ px - w + (float)i * w * 0.66f + w * 0.33f, py - size * 0.3f }, gold);
    DrawCircleV((Vector2){ px, py + size * 0.02f }, size * 0.05f, (Color){ 240, 40, 70, 255 });
    BeginBlendMode(BLEND_ADDITIVE);
    DrawCircleV((Vector2){ px, py }, size * (0.45f + 0.05f * sinf(time * 5.0f)), Fade((Color){ 255, 200, 60, 255 }, 0.12f));
    EndBlendMode();
}

void boss_draw_final_hint(const Game *g, float time)
{
    char text[64];
    float pulse = 0.65f + 0.35f * sinf(time * 5.0f);

    DrawRectangle(24, SCREEN_H - 70, 22, 22, (Color){ 2, 0, 8, 255 });
    DrawRectangleLines(24, SCREEN_H - 70, 22, 22, Fade((Color){ 220, 80, 255, 255 }, 0.9f));
    DrawText("= void: falling in means defeat", 56, SCREEN_H - 68, 16, (Color){ 200, 170, 230, 255 });
    snprintf(text, sizeof text, "CATCH THE DEMON FATHER!  (%d cells vanished)", g->holes);
    DrawText(text, 330, SCREEN_H - 68, 18, Fade((Color){ 255, 150, 220, 255 }, pulse));
}

void boss_draw_word_progress(const Game *g, float time)
{
    for (int i = 0; i < BOSS2_LETTERS; i++)
        boss_draw_letter(40.0f + (float)i * 44.0f, (float)SCREEN_H - 56.0f, 36.0f, BOSS2_WORD[i], g->letter_got[i] ? 0.22f : 1.0f, time);
}


/* ------------------------------------------------------------------------- */
/* The Demon Father (the real boss) and his world                            */
/* ------------------------------------------------------------------------- */

/*
 * The Demon Father: bigger than his sons, a purple demon with four horns, a gold crown,
 * a long white beard, black and gold armour, a flaming cape and a trident.
 *   anger 0..1, flash 0..1 white flash, dissolve 0..1 turns him to smoke from the top
 */
static void draw_demon_father(float cx, float cy, float s, float time, float alpha,
                              float anger, float flash, float dissolve)
{
    Color skin = mixc((Color){ 84, 24, 110, 255 }, (Color){ 130, 24, 100, 255 }, anger);
    Color skin_dark = mixc(skin, (Color){ 14, 0, 20, 255 }, 0.5f);
    Color armor = (Color){ 24, 14, 34, 255 };
    Color gold = (Color){ 255, 200, 60, 255 };
    Color gold_dark = (Color){ 170, 120, 30, 255 };
    float cut_y = cy - 3.0f * s + dissolve * 6.2f * s;
    float sway = sinf(time * 1.5f) * s * 0.04f;

    if (alpha <= 0.0f || dissolve >= 1.0f)
        return;

    BeginBlendMode(BLEND_ADDITIVE);                                   /* purple-red aura */
    for (int k = 0; k < 6; k++)
        DrawCircleV((Vector2){ cx, cy + s * 0.7f }, s * (3.2f - 0.4f * (float)k), Fade((Color){ 200, 40, 200, 255 }, 0.03f * alpha));
    EndBlendMode();
    if (dissolve > 0.0f)
        BeginScissorMode((int)(cx - 5.0f * s), (int)cut_y, (int)(10.0f * s), (int)(6.2f * s * (1.0f - dissolve)) + 1);

    /* huge cape with flame edges */
    quad((Vector2){ cx - 2.9f * s, cy + 3.2f * s }, (Vector2){ cx + 2.9f * s, cy + 3.2f * s },
         (Vector2){ cx + 1.9f * s, cy + 0.2f * s }, (Vector2){ cx - 1.9f * s, cy + 0.2f * s }, Fade((Color){ 20, 4, 30, 255 }, alpha));
    quad((Vector2){ cx - 2.3f * s, cy + 3.2f * s }, (Vector2){ cx + 2.3f * s, cy + 3.2f * s },
         (Vector2){ cx + 1.4f * s, cy + 0.4f * s }, (Vector2){ cx - 1.4f * s, cy + 0.4f * s }, Fade((Color){ 120, 10, 40, 255 }, alpha));
    for (int i = 0; i < 9; i++) {                                     /* flames along the bottom of the cape */
        float fx = cx - 2.9f * s + (float)i * 0.725f * s;
        float fl = 0.6f + 0.4f * sinf(time * 9.0f + (float)i * 1.7f);

        tri((Vector2){ fx, cy + 3.2f * s }, (Vector2){ fx + 0.7f * s, cy + 3.2f * s }, (Vector2){ fx + 0.35f * s, cy + (3.2f - 0.9f * fl) * s },
            Fade((Color){ 255, 120, 40, 255 }, 0.85f * alpha));
    }
    for (int side = -1; side <= 1; side += 2) {                       /* high spiked collar */
        float f = (float)side;

        tri((Vector2){ cx + f * 1.6f * s, cy + 0.9f * s }, (Vector2){ cx + f * 0.8f * s, cy + 0.1f * s },
            (Vector2){ cx + f * 2.2f * s, cy - 1.5f * s }, Fade((Color){ 40, 10, 50, 255 }, alpha));
    }
    /* body armour: chest, belt, gem */
    quad((Vector2){ cx - 1.25f * s, cy + 0.8f * s }, (Vector2){ cx + 1.25f * s, cy + 0.8f * s },
         (Vector2){ cx + 1.0f * s, cy + 3.0f * s }, (Vector2){ cx - 1.0f * s, cy + 3.0f * s }, Fade(armor, alpha));
    DrawLineEx((Vector2){ cx - 1.2f * s, cy + 0.85f * s }, (Vector2){ cx - 0.98f * s, cy + 3.0f * s }, 4.0f, Fade(gold, alpha));
    DrawLineEx((Vector2){ cx + 1.2f * s, cy + 0.85f * s }, (Vector2){ cx + 0.98f * s, cy + 3.0f * s }, 4.0f, Fade(gold, alpha));
    quad((Vector2){ cx - 1.0f * s, cy + 2.35f * s }, (Vector2){ cx + 1.0f * s, cy + 2.35f * s },
         (Vector2){ cx + 0.98f * s, cy + 2.6f * s }, (Vector2){ cx - 0.98f * s, cy + 2.6f * s }, Fade(gold_dark, alpha));
    DrawCircleV((Vector2){ cx, cy + 1.55f * s }, s * 0.3f, Fade(gold, alpha));
    DrawCircleV((Vector2){ cx, cy + 1.55f * s }, s * 0.2f, Fade((Color){ 240, 30, 70, 255 }, alpha));
    BeginBlendMode(BLEND_ADDITIVE);
    DrawCircleV((Vector2){ cx, cy + 1.55f * s }, s * (0.45f + 0.08f * sinf(time * 4.0f)), Fade((Color){ 255, 60, 80, 255 }, 0.28f * alpha));
    EndBlendMode();
    /* shoulder armour with big spikes, arms, fists */
    for (int side = -1; side <= 1; side += 2) {
        float f = (float)side;
        Vector2 sh = { cx + f * 1.55f * s, cy + 1.1f * s };
        Vector2 hand = { cx + f * 1.95f * s, cy + 2.3f * s };

        DrawLineEx(sh, hand, s * 0.5f, Fade(armor, alpha));
        DrawCircleV(hand, s * 0.28f, Fade(skin, alpha));
        DrawCircleV(sh, s * 0.78f, Fade(gold_dark, alpha));
        DrawCircleV(sh, s * 0.64f, Fade(armor, alpha));
        DrawCircleV(sh, s * 0.26f, Fade(gold, alpha));
        for (int k = 0; k < 3; k++) {
            float a = -1.9f + (float)k * 0.55f + ((side > 0) ? 0.5f : -0.5f);

            tri((Vector2){ sh.x + cosf(a - 0.2f) * s * 0.6f, sh.y + sinf(a - 0.2f) * s * 0.6f }, (Vector2){ sh.x + cosf(a + 0.2f) * s * 0.6f, sh.y + sinf(a + 0.2f) * s * 0.6f },
                (Vector2){ sh.x + cosf(a) * s * 1.35f, sh.y + sinf(a) * s * 1.35f }, Fade((Color){ 210, 200, 180, 255 }, alpha));
        }
    }
    /* trident in his right hand */
    {
        Vector2 base = { cx + 2.45f * s, cy + 3.3f * s }, top = { cx + 2.45f * s, cy - 1.2f * s };

        DrawLineEx(base, top, s * 0.14f, Fade((Color){ 60, 40, 40, 255 }, alpha));
        DrawLineEx((Vector2){ top.x - s * 0.4f, top.y + s * 0.1f }, (Vector2){ top.x + s * 0.4f, top.y + s * 0.1f }, s * 0.1f, Fade(gold, alpha));
        for (int k = -1; k <= 1; k++)
            tri((Vector2){ top.x + (float)k * s * 0.4f - s * 0.07f, top.y + s * 0.1f }, (Vector2){ top.x + (float)k * s * 0.4f + s * 0.07f, top.y + s * 0.1f },
                (Vector2){ top.x + (float)k * s * 0.4f, top.y - s * ((k == 0) ? 0.75f : 0.55f) }, Fade(gold, alpha));
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircleV((Vector2){ top.x, top.y - s * 0.3f }, s * (0.6f + 0.08f * sinf(time * 7.0f)), Fade((Color){ 255, 80, 200, 255 }, 0.14f * alpha));
        EndBlendMode();
    }
    /* head: two big horns, two small horns, pointed ears */
    for (int side = -1; side <= 1; side += 2) {
        float f = (float)side;

        tri((Vector2){ cx + f * s * 0.95f, cy - s * 0.25f + sway }, (Vector2){ cx + f * s * 1.7f, cy - s * 0.7f + sway },
            (Vector2){ cx + f * s * 0.9f, cy + s * 0.35f + sway }, Fade(skin_dark, alpha));
        draw_horn(cx + f * s * 0.5f, cy - s * 0.78f + sway, f, s * 1.25f, alpha);
        draw_horn(cx + f * s * 0.9f, cy - s * 0.4f + sway, f, s * 0.7f, alpha);
    }
    DrawCircleV((Vector2){ cx, cy + sway }, s * 1.05f, Fade(skin, alpha));
    DrawCircleV((Vector2){ cx, cy + s * 0.55f + sway }, s * 0.78f, Fade(skin, alpha));
    DrawCircleV((Vector2){ cx - s * 0.35f, cy - s * 0.4f + sway }, s * 0.5f, Fade(mixc(skin, WHITE, 0.14f), alpha));
    /* crown */
    {
        float cyb = cy - s * 0.82f + sway;

        quad((Vector2){ cx - s * 0.8f, cyb + s * 0.22f }, (Vector2){ cx + s * 0.8f, cyb + s * 0.22f },
             (Vector2){ cx + s * 0.8f, cyb - s * 0.12f }, (Vector2){ cx - s * 0.8f, cyb - s * 0.12f }, Fade(gold, alpha));
        for (int k = 0; k < 5; k++) {
            float fx = cx - s * 0.8f + (float)k * s * 0.4f;

            tri((Vector2){ fx - s * 0.2f, cyb - s * 0.12f }, (Vector2){ fx + s * 0.2f, cyb - s * 0.12f }, (Vector2){ fx, cyb - s * ((k % 2 == 0) ? 0.62f : 0.42f) }, Fade(gold, alpha));
            DrawCircleV((Vector2){ fx, cyb + s * 0.05f }, s * 0.06f, Fade((Color){ 240, 30, 70, 255 }, alpha));
        }
    }
    /* eyes: white hot with red fire, a scar across the left one, heavy brows */
    for (int side = -1; side <= 1; side += 2) {
        float f = (float)side;
        float ex = cx + f * s * 0.45f, ey = cy - s * 0.05f + sway;

        DrawLineEx((Vector2){ cx + f * s * 0.95f, cy - s * 0.5f + sway - f * anger * s * 0.06f }, (Vector2){ cx + f * s * 0.08f, cy - s * 0.2f + sway + f * anger * s * 0.06f },
                   s * 0.22f, Fade((Color){ 24, 4, 30, 255 }, alpha));
        tri((Vector2){ ex - f * s * 0.32f, ey - s * 0.02f }, (Vector2){ ex + f * s * 0.32f, ey - s * 0.2f }, (Vector2){ ex + f * s * 0.32f, ey + s * 0.2f },
            Fade((Color){ 255, 245, 220, 255 }, alpha));
        DrawEllipse((int)(ex + f * s * 0.06f), (int)ey, s * 0.04f, s * 0.13f, Fade((Color){ 200, 0, 30, 255 }, alpha));
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircleV((Vector2){ ex, ey }, s * (0.34f + 0.1f * anger), Fade((Color){ 255, 50, 50, 255 }, 0.22f * alpha));
        EndBlendMode();
    }
    DrawLineEx((Vector2){ cx - s * 0.75f, cy - s * 0.42f + sway }, (Vector2){ cx - s * 0.2f, cy + s * 0.2f + sway }, 4.0f, Fade((Color){ 255, 120, 120, 255 }, 0.8f * alpha));   /* scar */
    /* long white beard with braids and gold rings, a mustache */
    {
        Color beard = (Color){ 240, 238, 235, 255 };

        tri((Vector2){ cx - s * 0.85f, cy + s * 0.35f + sway }, (Vector2){ cx + s * 0.85f, cy + s * 0.35f + sway }, (Vector2){ cx, cy + s * 1.9f + sway }, Fade(beard, alpha));
        tri((Vector2){ cx - s * 0.6f, cy + s * 0.5f + sway }, (Vector2){ cx + s * 0.6f, cy + s * 0.5f + sway }, (Vector2){ cx, cy + s * 1.7f + sway }, Fade(mixc(beard, (Color){ 150, 150, 170, 255 }, 0.25f), alpha));
        for (int side = -1; side <= 1; side += 2) {                   /* mustache */
            float f = (float)side;

            DrawLineEx((Vector2){ cx, cy + s * 0.42f + sway }, (Vector2){ cx + f * s * 0.6f, cy + s * 0.55f + sway }, s * 0.14f, Fade(beard, alpha));
            DrawLineEx((Vector2){ cx + f * s * 0.6f, cy + s * 0.55f + sway }, (Vector2){ cx + f * s * 0.75f, cy + s * 0.78f + sway }, s * 0.1f, Fade(beard, alpha));
        }
        for (int k = 0; k < 2; k++)                                   /* two gold rings on the beard */
            DrawRectangle((int)(cx - s * (0.32f - 0.12f * (float)k)), (int)(cy + s * (1.1f + 0.35f * (float)k) + sway), (int)(s * (0.64f - 0.24f * (float)k)), (int)(s * 0.09f), Fade(gold, alpha));
        DrawRectangle((int)(cx - s * 0.22f), (int)(cy + s * 0.5f + sway), (int)(s * 0.44f), (int)(s * 0.1f), Fade((Color){ 40, 0, 16, 255 }, alpha));   /* mouth under the mustache */
    }
    for (int i = 0; i < 9; i++) {                                     /* embers drifting up */
        float u = fmodf(time * 0.35f + (float)i * 0.111f, 1.0f);

        DrawCircleV((Vector2){ cx + sinf((float)i * 2.3f + time) * s * 1.8f, cy + 3.0f * s - u * 5.5f * s }, 2.0f + (float)(i % 3), Fade((Color){ 255, 130, 80, 255 }, (1.0f - u) * 0.8f * alpha));
    }
    if (flash > 0.0f) {
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircleV((Vector2){ cx, cy + s * 0.7f }, s * 3.0f, Fade(WHITE, 0.55f * flash));
        EndBlendMode();
    }
    if (dissolve > 0.0f) {
        EndScissorMode();
        for (int i = 0; i < 40; i++) {                                /* he turns into dark smoke */
            float r1 = (float)((i * 7919) % 1000) / 1000.0f;
            float r2 = (float)((i * 104729) % 1000) / 1000.0f;
            float life = fmodf(time * 0.8f + r2, 1.0f);

            DrawCircleV((Vector2){ cx + (r1 - 0.5f) * 6.0f * s, cut_y - life * 2.0f * s }, s * (0.15f + 0.3f * life), Fade(mixc((Color){ 150, 40, 170, 255 }, (Color){ 30, 10, 40, 255 }, life), (1.0f - life) * 0.55f));
        }
    }
}

/* The sky and ground of the final level: black-purple clouds, lightning, a floor that glows through cracks. */
static void father_scenery(float t, float lightning_strength)
{
    DrawRectangleGradientV(0, 0, SCREEN_W, SCREEN_H, (Color){ 6, 0, 16, 255 }, (Color){ 64, 4, 46, 255 });
    for (int i = 0; i < 5; i++) {                                     /* heavy clouds */
        float x = fmodf((float)(i * 260) - t * (10.0f + (float)i * 3.0f) + 1300.0f, 1300.0f) - 150.0f;

        DrawEllipse((int)x, 110 + (i % 2) * 40, 150.0f, 34.0f, Fade((Color){ 20, 4, 34, 255 }, 0.95f));
        DrawEllipse((int)x + 70, 96 + (i % 2) * 40, 100.0f, 28.0f, Fade((Color){ 28, 6, 44, 255 }, 0.95f));
    }
    if (lightning_strength > 0.0f && fmodf(t, 3.2f) > 3.05f)
        DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(WHITE, 0.30f * lightning_strength));
    DrawRectangle(0, (int)GROUND_Y + 28, SCREEN_W, SCREEN_H, (Color){ 18, 6, 28, 255 });
    DrawRectangle(0, (int)GROUND_Y + 28, SCREEN_W, 3, Fade((Color){ 255, 70, 70, 255 }, 0.8f));
    for (int i = 0; i < 9; i++) {                                     /* glowing cracks in the ground */
        float x = 40.0f + (float)i * 115.0f;
        float p = 0.5f + 0.5f * sinf(t * 2.0f + (float)i);

        DrawLineEx((Vector2){ x, GROUND_Y + 30.0f }, (Vector2){ x + 20.0f, GROUND_Y + 50.0f }, 2.0f, Fade((Color){ 255, 90, 50, 255 }, 0.5f * p));
        DrawLineEx((Vector2){ x + 20.0f, GROUND_Y + 50.0f }, (Vector2){ x + 6.0f, GROUND_Y + 66.0f }, 2.0f, Fade((Color){ 255, 90, 50, 255 }, 0.4f * p));
    }
}

/* The floor of tiles: during the opening some of them crack and fall away (about 12 of 100). */
static void tile_floor(float pt, float t)
{
    for (int row = 0; row < 3; row++)
        for (int col = 0; col < 16; col++) {
            int hsh = (col * 37 + row * 91 + 17) % 100;
            bool vanishes = (hsh < 14);
            float td = 0.3f + (float)((col * 53 + row * 29) % 100) / 100.0f * 2.4f;     /* when this tile falls */
            float x = 12.0f + (float)col * 58.5f, y = GROUND_Y + 6.0f + (float)row * 14.0f;
            float k = vanishes ? clamp01((pt - td) / 0.6f) : 0.0f;
            Color c = ((col + row) % 2) ? (Color){ 60, 26, 84, 255 } : (Color){ 48, 20, 70, 255 };

            if (vanishes && pt > td - 0.35f)
                DrawRectangle((int)x - 1, (int)y - 1, 58, 14, (Color){ 4, 0, 10, 255 });            /* the dark void under the tile */
            if (k >= 1.0f)
                continue;
            if (vanishes && pt > td - 0.35f && pt <= td) {                                          /* cracking: shake and glow red */
                x += sinf(t * 90.0f) * 1.5f;
                c = mixc(c, (Color){ 255, 80, 60, 255 }, 0.5f);
            }
            DrawRectangle((int)x, (int)(y + k * 90.0f), 56, 12, Fade(c, 1.0f - k));
            DrawRectangle((int)x, (int)(y + k * 90.0f), 56, 2, Fade(WHITE, 0.15f * (1.0f - k)));
        }
}

/* ------------------------------------------------------------------------- */
/* Arena decoration, HP bar, sword icons                                     */
/* ------------------------------------------------------------------------- */

void boss_draw_hp_bar(int x, int y, int w, const char *label, int left, int total, float time)
{
    float k = (total > 0) ? (float)left / (float)total : 0.0f;
    float flash = 0.75f + 0.25f * sinf(time * 8.0f);

    DrawText(label, x, y, 14, (Color){ 255, 140, 150, 255 });
    DrawRectangle(x, y + 20, w, 16, (Color){ 40, 10, 24, 255 });
    DrawRectangle(x, y + 20, (int)((float)w * k), 16, Fade((Color){ 230, 40, 60, 255 }, flash));
    DrawRectangle(x, y + 20, (int)((float)w * k), 5, Fade(WHITE, 0.25f));
    DrawRectangleLines(x, y + 20, w, 16, (Color){ 255, 120, 130, 255 });
    for (int i = 1; i < total; i++)                                   /* one notch per sword */
        DrawRectangle(x + (int)((float)w * (float)i / (float)total), y + 20, 1, 16, (Color){ 20, 0, 10, 255 });
}

void boss_draw_sword_progress(int left, int total, float time)
{
    for (int i = 0; i < total; i++) {
        bool collected = (i < total - left);

        boss_draw_sword(48.0f + (float)i * 48.0f, (float)SCREEN_H - 54.0f, 42.0f, 0.0f, collected ? 0.22f : 1.0f, time);
    }
}

void boss_draw_arena_decor(const Layout *l, const Game *g, float time)
{
    float w = (float)(l->cell * g->width), h = (float)(l->cell * g->height);
    float cx = (float)l->ox + w * 0.5f, cy = (float)l->oy + h * 0.44f;
    float s = (h < w ? h : w) * 0.17f;

    BeginScissorMode(l->ox, l->oy, (int)w, (int)h);
    if (g->boss_kind == 3) {                                          /* the Demon Father watches from the dark */
        draw_demon_father(cx, cy + s * 0.2f, s * 0.9f, time * 0.5f, 0.09f, 0.6f, 0.0f, 0.0f);
        for (int i = 0; i < 14; i++) {                                /* embers floating up */
            float u = fmodf(time * (0.10f + 0.03f * (float)(i % 4)) + (float)i * 0.071f, 1.0f);

            DrawCircleV((Vector2){ (float)l->ox + (float)((i * 151) % 1000) / 1000.0f * w, (float)l->oy + h * (1.0f - u) }, 2.0f + (float)(i % 3), Fade((Color){ 255, 120, 90, 255 }, 0.35f * (1.0f - u)));
        }
        EndScissorMode();
        return;
    }
    if (g->boss_kind == 2) {                                          /* the Demon Engineer's server room */
        draw_engineer(cx, cy, s, time * 0.6f, 0.14f, 0.3f, 0.0f, 0.0f, 0.0f);
        for (int col = 0; col < g->width; col++) {
            float u = fmodf(time * (0.12f + 0.04f * (float)(col % 4)) + (float)col * 0.37f, 1.0f);
            char buf[2] = { "01{};<>/"[(col * 5 + (int)(time * 2.0f)) % 8], '\0' };

            DrawText(buf, l->ox + col * l->cell + l->cell / 3, (int)((float)l->oy + u * h), 16, Fade((Color){ 60, 255, 160, 255 }, 0.22f * (1.0f - u)));
        }
        EndScissorMode();
        return;
    }
    draw_demon_king(cx, cy, s, time * 0.6f, 0.14f, 0.2f + 0.2f * sinf(time * 2.0f), 0.0f, 0.0f, 0.0f);
    for (int i = 0; i < 6; i++) {                                     /* glowing cracks in the ground */
        float a = 0.6f + (float)i * 1.05f;
        Vector2 p0 = { cx + cosf(a) * s * 1.8f, cy + sinf(a) * s * 1.8f };
        Vector2 p1 = { cx + cosf(a + 0.12f) * s * 2.8f, cy + sinf(a + 0.12f) * s * 2.8f };
        Vector2 p2 = { cx + cosf(a - 0.05f) * s * 4.0f, cy + sinf(a - 0.05f) * s * 4.0f };

        DrawLineEx(p0, p1, 2.0f, Fade((Color){ 255, 70, 40, 255 }, 0.20f));
        DrawLineEx(p1, p2, 2.0f, Fade((Color){ 255, 70, 40, 255 }, 0.14f));
    }
    EndScissorMode();
}

/* ------------------------------------------------------------------------- */
/* The hero snake of the story scenes (a side view)                          */
/* ------------------------------------------------------------------------- */

#define MOOD_HAPPY  0
#define MOOD_SCARED 1
#define MOOD_ANGRY  2
#define MOOD_HURT   3

/*
 * The head is at (hx, hy) and the body trails to the left. Every body piece has a dark
 * outline, a green body, a light belly stripe and a diamond pattern on the back.
 */
static void story_snake_ex(float hx, float hy, int len, float time, float wiggle, int mood, int pal, bool crown)
{
    bool father = (pal == 1);              /* the Demon Father as a snake: purple, red eyes, gold crown */
    Color dark = father ? (Color){ 40, 6, 70, 255 } : (Color){ 6, 70, 78, 255 };
    Color ink = (Color){ 10, 20, 30, 255 };

    for (int i = len - 1; i >= 1; i--) {
        float k = (float)i / (float)len;
        float r = 13.0f - 7.0f * k;
        float x = hx - (float)i * 14.0f;
        float y = hy + sinf(time * 4.0f - (float)i * 0.55f) * wiggle;
        Color body = father ? mixc((Color){ 190, 90, 250, 255 }, (Color){ 70, 10, 120, 255 }, k)
                            : mixc((Color){ 90, 245, 150, 255 }, (Color){ 0, 150, 130, 255 }, k);

        if (mood == MOOD_SCARED) {
            x += sinf(time * 55.0f + (float)i) * 1.6f;
            y += cosf(time * 61.0f + (float)i) * 1.6f;
        }
        DrawCircleV((Vector2){ x, y }, r + 2.0f, dark);
        DrawCircleV((Vector2){ x, y }, r, body);
        DrawEllipse((int)x, (int)(y + r * 0.45f), r * 0.75f, r * 0.38f, Fade(father ? (Color){ 255, 215, 120, 255 } : (Color){ 230, 255, 190, 255 }, 0.9f));       /* belly */
        if (i % 2 == 0) {                                                                                                      /* diamond on the back */
            tri((Vector2){ x - r * 0.45f, y - r * 0.15f }, (Vector2){ x + r * 0.45f, y - r * 0.15f }, (Vector2){ x, y - r * 0.85f }, Fade(dark, 0.7f));
            tri((Vector2){ x - r * 0.3f, y - r * 0.35f }, (Vector2){ x + r * 0.3f, y - r * 0.35f }, (Vector2){ x, y + r * 0.05f }, Fade(dark, 0.5f));
        }
    }
    {   /* head */
        float x = hx, y = hy + sinf(time * 4.0f) * wiggle;
        float er = (mood == MOOD_SCARED) ? 6.5f : 5.0f;
        Color head = father ? (Color){ 200, 110, 255, 255 } : (Color){ 110, 255, 165, 255 };
        float flick = fmodf(time * 2.2f, 1.0f);

        if (mood == MOOD_SCARED) {
            x += sinf(time * 55.0f) * 1.6f;
            y += cosf(time * 61.0f) * 1.6f;
        }
        if (flick > 0.55f) {                                                                 /* forked tongue */
            float tl = 14.0f * sinf((flick - 0.55f) / 0.45f * 3.14159f);

            DrawLineEx((Vector2){ x + 24.0f, y + 4.0f }, (Vector2){ x + 24.0f + tl, y + 4.0f }, 2.0f, (Color){ 255, 60, 90, 255 });
            DrawLineEx((Vector2){ x + 24.0f + tl, y + 4.0f }, (Vector2){ x + 28.0f + tl, y + 1.0f }, 2.0f, (Color){ 255, 60, 90, 255 });
            DrawLineEx((Vector2){ x + 24.0f + tl, y + 4.0f }, (Vector2){ x + 28.0f + tl, y + 7.0f }, 2.0f, (Color){ 255, 60, 90, 255 });
        }
        DrawEllipse((int)(x + 8.0f), (int)(y + 2.0f), 21.0f, 15.0f, dark);                   /* snout */
        DrawEllipse((int)(x + 8.0f), (int)(y + 2.0f), 19.0f, 13.0f, head);
        DrawEllipse((int)(x + 10.0f), (int)(y + 8.0f), 14.0f, 5.0f, Fade(father ? (Color){ 255, 215, 120, 255 } : (Color){ 230, 255, 190, 255 }, 0.9f));
        DrawCircleV((Vector2){ x + 22.0f, y + 1.0f }, 1.6f, ink);                            /* nostril */
        DrawCircleV((Vector2){ x + 3.0f, y - 8.0f }, 3.0f, Fade(dark, 0.6f));                /* head markings */
        DrawCircleV((Vector2){ x - 4.0f, y - 6.0f }, 2.2f, Fade(dark, 0.6f));
        DrawCircleV((Vector2){ x + 7.0f, y - 3.0f }, er + 1.5f, ink);                        /* eye */
        DrawCircleV((Vector2){ x + 7.0f, y - 3.0f }, er, father ? (Color){ 255, 90, 90, 255 } : WHITE);
        DrawCircleV((Vector2){ x + 9.0f, y - 3.0f }, (mood == MOOD_SCARED) ? 1.8f : 3.0f, ink);
        DrawCircleV((Vector2){ x + 10.0f, y - 4.2f }, 1.0f, WHITE);
        if (mood == MOOD_ANGRY)
            DrawLineEx((Vector2){ x, y - 12.0f }, (Vector2){ x + 14.0f, y - 7.0f }, 3.0f, ink);
        if (mood == MOOD_HURT)                                                              /* dizzy eye */
            DrawLineEx((Vector2){ x + 3.0f, y - 7.0f }, (Vector2){ x + 11.0f, y + 1.0f }, 2.5f, ink);
        if (mood == MOOD_HAPPY)
            DrawCircleV((Vector2){ x + 3.0f, y + 6.0f }, 3.0f, Fade((Color){ 255, 120, 140, 255 }, 0.6f));   /* blush */
        if (mood == MOOD_SCARED)
            DrawCircleV((Vector2){ x - 8.0f, y - 18.0f - fmodf(time * 20.0f, 8.0f) }, 2.5f, (Color){ 150, 220, 255, 255 });   /* sweat */
        if (crown || father) {                                                              /* a small gold crown */
            Color gold = (Color){ 255, 205, 70, 255 };
            float cy0 = y - 13.0f;

            quad((Vector2){ x - 6.0f, cy0 + 4.0f }, (Vector2){ x + 12.0f, cy0 + 4.0f }, (Vector2){ x + 12.0f, cy0 - 3.0f }, (Vector2){ x - 6.0f, cy0 - 3.0f }, gold);
            for (int i = 0; i < 3; i++)
                tri((Vector2){ x - 6.0f + (float)i * 9.0f, cy0 - 3.0f }, (Vector2){ x - 0.0f + (float)i * 9.0f - 3.0f + 3.0f, cy0 - 3.0f },
                    (Vector2){ x - 3.0f + (float)i * 9.0f, cy0 - 11.0f }, gold);
            DrawCircleV((Vector2){ x + 3.0f, cy0 + 0.5f }, 1.8f, (Color){ 230, 40, 60, 255 });
        }
    }
}

static void story_snake(float hx, float hy, int len, float time, float wiggle, int mood)
{
    story_snake_ex(hx, hy, len, time, wiggle, mood, 0, false);
}

/* ------------------------------------------------------------------------- */
/* Scenery shared by the story scenes                                        */
/* ------------------------------------------------------------------------- */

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
    {
        Color h1 = mixc((Color){ 60, 170, 110, 255 }, (Color){ 40, 8, 40, 255 }, darkness);
        Color h2 = mixc((Color){ 40, 140, 90, 255 }, (Color){ 25, 4, 28, 255 }, darkness);

        DrawCircle(120, 700, 300.0f, h1);
        DrawCircle(640, 760, 340.0f, h1);
        DrawCircle(980, 690, 280.0f, h1);
        DrawRectangle(0, (int)GROUND_Y + 28, SCREEN_W, SCREEN_H, h2);
        for (int i = 0; i < 26; i++) {                                /* tufts of grass */
            float gx = (float)((i * 97) % SCREEN_W);

            DrawLineEx((Vector2){ gx, GROUND_Y + 30.0f }, (Vector2){ gx - 3.0f, GROUND_Y + 20.0f }, 2.0f, mixc(h1, WHITE, 0.15f));
            DrawLineEx((Vector2){ gx, GROUND_Y + 30.0f }, (Vector2){ gx + 4.0f, GROUND_Y + 21.0f }, 2.0f, mixc(h1, WHITE, 0.15f));
        }
    }
}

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

/* A red apple on the ground. */
static void apple(float x, float y, float alpha)
{
    DrawCircleV((Vector2){ x, y }, 9.0f, Fade((Color){ 220, 40, 50, 255 }, alpha));
    DrawCircleV((Vector2){ x - 3.0f, y - 3.0f }, 3.0f, Fade(WHITE, 0.5f * alpha));
    DrawLineEx((Vector2){ x, y - 8.0f }, (Vector2){ x + 3.0f, y - 14.0f }, 2.0f, Fade((Color){ 90, 60, 30, 255 }, alpha));
}

/* The warning sign with a skull at the border of the Demon King's land. */
static void danger_sign(float x, float y, float t)
{
    DrawRectangle((int)x - 4, (int)y, 8, 80, (Color){ 70, 40, 30, 255 });
    DrawRectangle((int)x - 64, (int)y - 70, 128, 80, (Color){ 40, 24, 20, 255 });
    DrawRectangle((int)x - 58, (int)y - 64, 116, 68, (Color){ 120, 20, 30, 255 });
    DrawCircleV((Vector2){ x, y - 40.0f }, 20.0f, (Color){ 240, 235, 220, 255 });
    DrawRectangle((int)x - 11, (int)y - 26, 22, 14, (Color){ 240, 235, 220, 255 });
    DrawCircleV((Vector2){ x - 8.0f, y - 42.0f }, 6.0f, (Color){ 20, 0, 10, 255 });
    DrawCircleV((Vector2){ x + 8.0f, y - 42.0f }, 6.0f, (Color){ 20, 0, 10, 255 });
    tri((Vector2){ x, y - 36.0f }, (Vector2){ x - 3.0f, y - 30.0f }, (Vector2){ x + 3.0f, y - 30.0f }, (Color){ 20, 0, 10, 255 });
    for (int i = 0; i < 4; i++)
        DrawLineEx((Vector2){ x - 9.0f + (float)i * 6.0f, y - 25.0f }, (Vector2){ x - 9.0f + (float)i * 6.0f, y - 14.0f }, 1.5f, (Color){ 20, 0, 10, 255 });
    if (sinf(t * 9.0f) > 0.0f) {
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircleV((Vector2){ x, y - 30.0f }, 90.0f, Fade((Color){ 255, 30, 30, 255 }, 0.12f));
        EndBlendMode();
    }
}

/* ------------------------------------------------------------------------- */
/* The WARNING animation                                                     */
/* ------------------------------------------------------------------------- */

void boss_draw_warning(float t, int boss)
{
    float shake = 8.0f * (1.0f - t / BOSS_WARNING_SEC);
    Camera2D cam = { 0 };
    float pulse = 0.5f + 0.5f * sinf(t * 12.0f);
    Color main = (boss == 3) ? (Color){ 220, 70, 255, 255 } : (boss == 2) ? (Color){ 60, 230, 255, 255 } : (Color){ 255, 60, 60, 255 };
    Color dim = (boss == 3) ? (Color){ 40, 0, 60, 255 } : (boss == 2) ? (Color){ 0, 40, 60, 255 } : (Color){ 60, 0, 0, 255 };

    cam.offset = (Vector2){ sinf(t * 70.0f) * shake, cosf(t * 83.0f) * shake };
    cam.zoom = 1.0f;

    ClearBackground((boss == 2) ? (Color){ 0, 6, 12, 255 } : (Color){ 8, 0, 6, 255 });
    BeginMode2D(cam);
    if (boss == 2)
        code_rain(t, 1.0f);
    DrawRectangle(-20, -20, SCREEN_W + 40, SCREEN_H + 40, Fade((boss == 3) ? (Color){ 150, 0, 200, 255 } : (boss == 2) ? (Color){ 0, 160, 200, 255 } : (Color){ 200, 0, 20, 255 }, 0.12f + 0.22f * pulse));
    for (int i = 0; i < 6; i++) {                                     /* alarm rings spreading out */
        float r = fmodf(t * 320.0f + (float)i * 120.0f, 720.0f);

        DrawCircleLines(SCREEN_W / 2, SCREEN_H / 2, r, Fade(main, 1.0f - r / 720.0f));
        DrawCircleLines(SCREEN_W / 2, SCREEN_H / 2, r + 1.0f, Fade(main, 0.6f * (1.0f - r / 720.0f)));
    }
    for (int band = 0; band < 2; band++) {                            /* hazard stripes sliding sideways */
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
        centered("WARNING!", SCREEN_W / 2 + 4, SCREEN_H / 2 - 56, 110, dim);
        centered("WARNING!", SCREEN_W / 2, SCREEN_H / 2 - 60, 110, main);
    }
    if (t > 0.8f)
        centered((boss == 3) ? "THE TRUE BOSS HAS ARRIVED. THERE IS NO TURNING BACK." : (boss == 2) ? "ANOTHER PRESENCE... AND THIS ONE CAN CODE." : "A DARK PRESENCE APPROACHES...",
                 SCREEN_W / 2, SCREEN_H / 2 + 70, 28, (Color){ 255, 220, 220, 255 });
    EndMode2D();
}

/* ------------------------------------------------------------------------- */
/* The stories: one line of text per page                                    */
/* ------------------------------------------------------------------------- */

typedef struct {
    const char *speaker;            /* NULL = the narrator */
    const char *text;
} Page;

static const Page INTRO_PAGES[] = {
    { NULL, "A sunny day. Our little snake is happily collecting food." },
    { NULL, "But it wandered too far... and the sky suddenly turned dark." },
    { NULL, "DANGER! This is the Demon King's land!" },
    { "DEMON KING", "WHO DARES TO ENTER MY LAND?!" },
    { NULL, "Eight holy swords fall from the sky. Only they can hurt him!" },
    { NULL, "Collect ALL the swords and defeat the Demon King!" }
};
static const Page WIN_PAGES[] = {
    { NULL, "The last sword is yours! All eight swords begin to glow..." },
    { NULL, "They rise into the air and fly straight at the Demon King!" },
    { "DEMON KING", "IMPOSSIBLE! Defeated... by a tiny snake?!" },
    { NULL, "The Demon King turns to ash, and the darkness fades away." },
    { NULL, "The sun shines again. You are the hero!  +100 points, +1 life" }
};
static const Page LOSE_PAGES[] = {
    { NULL, "The Demon King's fire was too strong..." },
    { "DEMON KING", "HAHAHA! Run away, little snake!" },
    { NULL, "But a true hero never gives up. Try again!" }
};

static const Page INTRO2_PAGES[] = {
    { NULL, "Another rumble shakes the ground... something even bigger is awake." },
    { NULL, "A huge glowing window rises out of the floor. Code rains from the sky." },
    { "DEMON ENGINEER", "So you made it this far, little snake. You met my little brother, right?" },
    { "DEMON ENGINEER", "But to clear this game, you have to get past ME first." },
    { "DEMON ENGINEER", "My weapon is eleven letters: P-R-O-G-R-A-M-M-I-N-G!" },
    { NULL, "Collect ALL the letters of PROGRAMMING and defeat the Demon Engineer!" }
};
static const Page WIN2_PAGES[] = {
    { NULL, "The last letter is yours! P-R-O-G-R-A-M-M-I-N-G is complete!" },
    { NULL, "The letters fly into his screen and the program starts to compile..." },
    { "DEMON ENGINEER", "IMPOSSIBLE! A perfect build... on the first try?!" },
    { NULL, "The Demon Engineer crashes, turns into pixels and disappears." },
    { NULL, "You cleared the whole game! You are a programming legend.  +150 points, +1 life" }
};
static const Page LOSE2_PAGES[] = {
    { NULL, "The Demon Engineer's bugs were too nasty..." },
    { "DEMON ENGINEER", "Syntax error! Go and practice some more, little snake." },
    { NULL, "A true programmer never gives up. Debug and try again!" }
};

static const Page INTRO3_PAGES[] = {
    { NULL, "The Demon Engineer is gone... and the sky turns pitch black." },
    { NULL, "The ground cracks open. Something enormous is rising up..." },
    { "DEMON FATHER", "You have some nerve, daring to bully my sons!" },
    { "DEMON FATHER", "Today I will teach you a lesson you will NEVER forget!" },
    { NULL, "The ground starts to vanish! Tiles crumble into the dark void." },
    { NULL, "The Demon Father, the real boss, turns himself into a snake!" },
    { NULL, "Catch him to win. Touch a wall or a hole, and it is over!" },
    { NULL, "This is the FINAL level. Good luck, little snake!" }
};
static const Page WIN3_PAGES[] = {
    { NULL, "The snake lunges and catches the Demon Father!" },
    { "DEMON FATHER", "Impossible... beaten by a tiny snake? ...Hmph. You are strong." },
    { NULL, "The Demon King and the Demon Engineer run to their father's side." },
    { "DEMON FATHER", "You have earned my respect. You are the strongest snake in the world!" },
    { NULL, "You cleared EVERY level of Neon Snake!" },
    { NULL, "CONGRATULATIONS! Thank you for playing!  +300 points" }
};
static const Page LOSE3_PAGES[] = {
    { NULL, "Oh no... the snake lost its footing and fell into the Demon Father's trap." },
    { "DEMON FATHER", "Hmph. Is that all you have, little snake?" },
    { NULL, "But a true hero never gives up. Every great snake fails a few times!" },
    { NULL, "KEEP TRYING! You are so close. Play again and catch him!" }
};

static const Page *pages_of(StoryKind kind, int *count)
{
    switch (kind) {
    case STORY_INTRO:
        *count = (int)(sizeof INTRO_PAGES / sizeof INTRO_PAGES[0]);
        return INTRO_PAGES;
    case STORY_WIN:
        *count = (int)(sizeof WIN_PAGES / sizeof WIN_PAGES[0]);
        return WIN_PAGES;
    case STORY2_INTRO:
        *count = (int)(sizeof INTRO2_PAGES / sizeof INTRO2_PAGES[0]);
        return INTRO2_PAGES;
    case STORY2_WIN:
        *count = (int)(sizeof WIN2_PAGES / sizeof WIN2_PAGES[0]);
        return WIN2_PAGES;
    case STORY2_LOSE:
        *count = (int)(sizeof LOSE2_PAGES / sizeof LOSE2_PAGES[0]);
        return LOSE2_PAGES;
    case STORY3_INTRO:
        *count = (int)(sizeof INTRO3_PAGES / sizeof INTRO3_PAGES[0]);
        return INTRO3_PAGES;
    case STORY3_WIN:
        *count = (int)(sizeof WIN3_PAGES / sizeof WIN3_PAGES[0]);
        return WIN3_PAGES;
    case STORY3_LOSE:
        *count = (int)(sizeof LOSE3_PAGES / sizeof LOSE3_PAGES[0]);
        return LOSE3_PAGES;
    default:
        *count = (int)(sizeof LOSE_PAGES / sizeof LOSE_PAGES[0]);
        return LOSE_PAGES;
    }
}

int boss_story_pages(StoryKind kind)
{
    int n;

    pages_of(kind, &n);
    return n;
}

int boss_story_text_len(StoryKind kind, int page)
{
    int n;
    const Page *p = pages_of(kind, &n);

    return (page >= 0 && page < n) ? (int)strlen(p[page].text) : 0;
}

bool boss_skip_hit(int mx, int my)
{
    return mx >= BOSS_SKIP_X && mx <= BOSS_SKIP_X + BOSS_SKIP_W && my >= BOSS_SKIP_Y && my <= BOSS_SKIP_Y + BOSS_SKIP_H;
}

/* When the 8 swords land in the opening: sword i touches the ground at this page time. */
#define SWORD_LAND(i) (0.3f + (float)(i) * 0.32f + 0.45f)

int boss_story_cue(StoryKind kind, int page, float t0, float t1)
{
    if (kind == STORY_INTRO) {
        if (page == 3 && crossed(t0, t1, 1.0f))
            return BOSS_CUE_ROAR;
        if (page == 4)
            for (int i = 0; i < BOSS_SWORDS; i++)
                if (crossed(t0, t1, SWORD_LAND(i)))
                    return BOSS_CUE_SWORD;
    } else if (kind == STORY_WIN) {
        if (page == 1 && crossed(t0, t1, 1.5f))
            return BOSS_CUE_SLASH;
        if (page == 2 && crossed(t0, t1, 0.3f))
            return BOSS_CUE_SLASH;
        if (page == 2 && crossed(t0, t1, 0.9f))
            return BOSS_CUE_ROAR;
        if (page == 4 && crossed(t0, t1, 0.1f))
            return BOSS_CUE_VICTORY;
    } else if (kind == STORY2_INTRO) {
        if (page == 2 && crossed(t0, t1, 0.2f))
            return BOSS_CUE_GLITCH;
        if (page == 4)
            for (int i = 0; i < BOSS2_LETTERS; i++)
                if (crossed(t0, t1, 0.2f + 0.25f * (float)i))
                    return BOSS_CUE_KEY;
    } else if (kind == STORY2_WIN) {
        if (page == 0 && crossed(t0, t1, 1.0f))
            return BOSS_CUE_KEY;
        if (page == 1 && crossed(t0, t1, 2.8f))
            return BOSS_CUE_VICTORY;
        if (page == 2 && (crossed(t0, t1, 0.1f) || crossed(t0, t1, 1.0f)))
            return BOSS_CUE_GLITCH;
        if (page == 3 && crossed(t0, t1, 0.2f))
            return BOSS_CUE_GLITCH;
        if (page == 4 && crossed(t0, t1, 0.1f))
            return BOSS_CUE_VICTORY;
    } else if (kind == STORY3_INTRO) {
        if (page == 1 && crossed(t0, t1, 1.0f))
            return BOSS_CUE_ROAR;
        if (page == 3 && crossed(t0, t1, 0.2f))
            return BOSS_CUE_ROAR;
        if (page == 4 && (crossed(t0, t1, 0.4f) || crossed(t0, t1, 1.0f) || crossed(t0, t1, 1.6f) || crossed(t0, t1, 2.2f)))
            return BOSS_CUE_GLITCH;
        if (page == 5 && crossed(t0, t1, 0.5f))
            return BOSS_CUE_GLITCH;
    } else if (kind == STORY3_WIN) {
        if (page == 0 && crossed(t0, t1, 1.1f))
            return BOSS_CUE_SLASH;
        if (page == 4 && crossed(t0, t1, 0.1f))
            return BOSS_CUE_VICTORY;
        if (page == 5 && crossed(t0, t1, 0.1f))
            return BOSS_CUE_VICTORY;
    } else if (kind == STORY3_LOSE) {
        if (page == 0 && crossed(t0, t1, 1.2f))
            return BOSS_CUE_GLITCH;
        if (page == 3 && crossed(t0, t1, 0.1f))
            return BOSS_CUE_VICTORY;
    } else if (kind == STORY2_LOSE) {
        if (page == 0 && crossed(t0, t1, 0.2f))
            return BOSS_CUE_GLITCH;
    } else {
        if (page == 0 && crossed(t0, t1, 0.2f))
            return BOSS_CUE_ROAR;
    }
    return BOSS_CUE_NONE;
}

/* ------------------------------------------------------------------------- */
/* The story scenes                                                          */
/* ------------------------------------------------------------------------- */

/* The eight swords stand in the ground in a row; `shown` of them are already there. */
static void swords_in_ground(float pt, bool falling, float time)
{
    for (int i = 0; i < BOSS_SWORDS; i++) {
        float x = 330.0f + (float)i * 80.0f;
        float y = GROUND_Y - 14.0f;

        if (falling) {
            float ts = 0.3f + (float)i * 0.32f;                       /* when this sword starts to fall */
            float k = clamp01((pt - ts) / 0.45f);

            if (pt < ts)
                continue;
            y = -60.0f + (GROUND_Y - 14.0f + 60.0f) * k * k;
            if (k >= 1.0f && pt - SWORD_LAND(i) < 0.3f) {             /* a ring of dust where it lands */
                float u = (pt - SWORD_LAND(i)) / 0.3f;

                DrawEllipseLines((int)x, (int)GROUND_Y + 30, 10.0f + 40.0f * u, 5.0f + 10.0f * u, Fade(WHITE, 1.0f - u));
            }
            if (k < 1.0f)
                DrawLineEx((Vector2){ x, y - 90.0f }, (Vector2){ x, y }, 3.0f, Fade((Color){ 255, 240, 180, 255 }, 0.4f));  /* light trail */
        }
        boss_draw_sword(x, y, 64.0f, 180.0f, 1.0f, time);              /* point down: stuck in the ground */
    }
}

static void scene_intro(int page, float pt, float T)
{
    float dark = (page == 0) ? 0.0f : (page == 1) ? 0.7f * smooth(pt / 2.0f) : (page == 2) ? 0.8f : 1.0f;
    float shake = (page == 3 && pt > 1.0f && pt < 2.2f) ? 6.0f * (1.0f - (pt - 1.0f) / 1.2f) : 0.0f;
    Camera2D cam = { 0 };

    cam.zoom = 1.0f;
    cam.offset = (Vector2){ sinf(T * 80.0f) * shake, cosf(T * 90.0f) * shake };
    story_scenery(T, dark);
    BeginMode2D(cam);

    if (page == 0) {                                                  /* the snake slides in and eats apples */
        float x = -150.0f + 520.0f * smooth(pt / 2.2f);

        for (int i = 0; i < 3; i++) {
            float ax = 420.0f + (float)i * 110.0f;

            if (x + 26.0f < ax)
                apple(ax, GROUND_Y + 18.0f, 1.0f);
        }
        story_snake(x, GROUND_Y, 11, T, 5.0f, MOOD_HAPPY);
    } else if (page == 1) {
        if (fmodf(pt, 1.6f) > 1.45f)                                  /* lightning flash */
            DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(WHITE, 0.35f));
        if (pt > 0.9f)
            lightning(640.0f, GROUND_Y + 20.0f);
        story_snake(370.0f, GROUND_Y, 11, T, 3.0f, (pt > 1.2f) ? MOOD_SCARED : MOOD_HAPPY);
    } else if (page == 2) {
        danger_sign(700.0f, GROUND_Y - 30.0f, T);
        story_snake(360.0f, GROUND_Y, 11, T, 1.0f, MOOD_SCARED);
        if (fmodf(pt, 0.8f) < 0.5f)
            centered("!", 360, (int)GROUND_Y - 120, 70, (Color){ 255, 70, 70, 255 });
    } else {
        float rise = (page == 3) ? smooth(pt / 1.2f) : 1.0f;
        float dy = (1.0f - rise) * 330.0f;

        if (page >= 4)
            swords_in_ground(pt, page == 4, T);
        draw_demon_king(740.0f, 275.0f + dy, 52.0f, T, 1.0f, 0.7f + 0.3f * sinf(T * 3.0f), 0.0f, 0.0f, 0.0f);
        if (page == 3 && pt > 1.0f)                                    /* shock waves of the roar */
            for (int k = 0; k < 3; k++) {
                float u = fmodf((pt - 1.0f) * 1.3f + (float)k * 0.33f, 1.0f);

                DrawCircleLines(740, 230, 60.0f + 300.0f * u, Fade((Color){ 255, 80, 60, 255 }, 1.0f - u));
            }
        story_snake(210.0f, GROUND_Y, 11, T, (page == 3) ? 1.0f : 3.0f, (page == 3) ? MOOD_SCARED : MOOD_ANGRY);
    }
    EndMode2D();
}

static void scene_win(int page, float pt, float T)
{
    float dark = (page <= 2) ? 0.9f : (page == 3) ? 0.9f - 0.7f * smooth(pt / 3.5f) : 0.0f;
    float hero_x = (page == 4) ? 480.0f : 250.0f;

    story_scenery(T, dark);
    if (page == 4) {                                                  /* sun rays and confetti */
        BeginBlendMode(BLEND_ADDITIVE);
        for (int i = 0; i < 12; i++) {
            float a = (float)i * 0.5236f + T * 0.2f;

            DrawLineEx((Vector2){ 790.0f, 200.0f }, (Vector2){ 790.0f + cosf(a) * 800.0f, 200.0f + sinf(a) * 800.0f }, 14.0f, Fade((Color){ 255, 230, 140, 255 }, 0.06f));
        }
        EndBlendMode();
        for (int i = 0; i < 40; i++) {
            float u = fmodf(T * (0.25f + 0.05f * (float)(i % 5)) + (float)i * 0.173f, 1.0f);
            Color cc = (i % 3 == 0) ? (Color){ 255, 90, 120, 255 } : (i % 3 == 1) ? (Color){ 255, 220, 80, 255 } : (Color){ 90, 220, 255, 255 };

            DrawRectanglePro((Rectangle){ (float)((i * 71) % SCREEN_W), -20.0f + u * 540.0f, 8.0f, 4.0f }, (Vector2){ 0, 0 }, T * 200.0f + (float)i * 40.0f, cc);
        }
    }
    if (page <= 3) {
        float demon_alpha = 1.0f;
        float diss = 0.0f, flash = 0.0f, crack = 0.0f;
        float dx = 720.0f, dy = 275.0f;

        if (page == 1) {
            crack = clamp01((pt - 1.6f) / 1.0f) * 0.5f;
            flash = (pt > 1.5f) ? 0.5f + 0.5f * sinf(pt * 30.0f) : 0.0f;
        } else if (page == 2) {
            crack = 0.5f + 0.5f * clamp01((pt - 0.4f) / 0.5f);
            flash = (pt < 1.1f && pt > 0.3f) ? 1.0f - (pt - 0.3f) / 0.8f : 0.0f;
            dx += sinf(pt * 70.0f) * 5.0f;
        } else if (page == 3) {
            crack = 1.0f;
            diss = clamp01(pt / 3.0f);
        }
        draw_demon_king(dx, dy, 52.0f, T, demon_alpha, 1.0f, flash, crack, diss);
    }
    if (page == 0) {                                                  /* the eight swords circle around the snake */
        float glow = clamp01(pt / 1.5f);

        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircleV((Vector2){ hero_x, GROUND_Y - 40.0f }, 60.0f + 120.0f * glow, Fade((Color){ 120, 190, 255, 255 }, 0.12f * glow));
        EndBlendMode();
        for (int i = 0; i < BOSS_SWORDS; i++) {
            float a = T * 1.6f + (float)i * 0.7854f;
            float r = 120.0f * smooth(pt / 1.2f);
            float x = hero_x + cosf(a) * r, y = GROUND_Y - 60.0f + sinf(a) * r * 0.45f;

            boss_draw_sword(x, y, 52.0f, a * 57.2958f + 90.0f, 1.0f, T);
        }
    } else if (page == 1) {                                           /* the swords fly at the Demon King */
        float u = smooth(pt / 1.4f);

        for (int i = 0; i < BOSS_SWORDS; i++) {
            float a0 = (float)i * 0.7854f + T * 1.6f;
            float sx = hero_x + cosf(a0) * 120.0f, sy = GROUND_Y - 60.0f + sinf(a0) * 54.0f;
            float tx = 720.0f + cosf((float)i * 0.7854f) * 90.0f * (1.0f - clamp01((pt - 1.4f) / 0.6f) * 0.6f);
            float ty = 275.0f + sinf((float)i * 0.7854f) * 110.0f * (1.0f - clamp01((pt - 1.4f) / 0.6f) * 0.6f);
            float x = sx + (tx - sx) * u, y = sy + (ty - sy) * u;
            float ang = atan2f(tx - sx, -(ty - sy)) * 57.2958f;

            DrawLineEx((Vector2){ sx + (x - sx) * 0.5f, sy + (y - sy) * 0.5f }, (Vector2){ x, y }, 4.0f, Fade((Color){ 200, 230, 255, 255 }, 0.25f));
            boss_draw_sword(x, y, 52.0f, ang, 1.0f, T);
        }
    } else if (page == 2) {                                           /* the finishing cut, one huge diagonal slash */
        float u = clamp01((pt - 0.3f) / 0.25f);

        if (pt > 0.3f && pt < 1.4f) {
            float fade = (pt < 0.55f) ? 1.0f : clamp01(1.0f - (pt - 0.55f) / 0.85f);
            Vector2 a = { 120.0f, 120.0f }, b = { 120.0f + 800.0f * u, 120.0f + 360.0f * u };

            BeginBlendMode(BLEND_ADDITIVE);
            DrawLineEx(a, b, 46.0f, Fade((Color){ 120, 180, 255, 255 }, 0.35f * fade));
            DrawLineEx(a, b, 20.0f, Fade((Color){ 200, 230, 255, 255 }, 0.7f * fade));
            DrawLineEx(a, b, 7.0f, Fade(WHITE, fade));
            EndBlendMode();
        }
        if (pt > 0.3f && pt < 0.65f)
            DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(WHITE, 0.55f * (1.0f - (pt - 0.3f) / 0.35f)));
    } else if (page == 3) {                                           /* the swords fall back to the ground, the snake watches */
        for (int i = 0; i < BOSS_SWORDS; i++)
            boss_draw_sword(330.0f + (float)i * 80.0f, GROUND_Y - 14.0f - 400.0f * (1.0f - smooth(pt / 1.5f)) , 52.0f, 180.0f, 1.0f - 0.5f * smooth(pt / 3.0f), T);
    }
    story_snake(hero_x, GROUND_Y, 11, T, (page == 4) ? 6.0f : 2.0f, (page == 4) ? MOOD_HAPPY : (page == 3) ? MOOD_HAPPY : MOOD_ANGRY);
    if (page == 4)                                                    /* the hero holds one sword up */
        boss_draw_sword(hero_x + 18.0f, GROUND_Y - 80.0f + sinf(T * 3.0f) * 4.0f, 70.0f, 15.0f, 1.0f, T);
}

static void scene_lose(int page, float pt, float T)
{
    float dark = (page == 2) ? 0.55f - 0.25f * smooth(pt / 3.0f) : 1.0f;
    float hx = (page == 0) ? 250.0f : (page == 1) ? 250.0f - 40.0f * smooth(pt / 2.0f) : 300.0f;

    story_scenery(T, dark);
    if (page <= 1) {
        float shake = (page == 0 && pt < 1.0f) ? 6.0f : 0.0f;
        Camera2D cam = { 0 };

        cam.zoom = 1.0f;
        cam.offset = (Vector2){ sinf(T * 80.0f) * shake, cosf(T * 90.0f) * shake };
        BeginMode2D(cam);
        draw_demon_king(720.0f, 270.0f, 56.0f, T, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f);
        for (int i = 0; i < 4; i++) {                                 /* fire balls rolling towards the snake */
            float u = fmodf(T * 0.7f + (float)i * 0.25f, 1.0f);
            float x = 640.0f - 460.0f * u, y = 330.0f + 120.0f * u + sinf(T * 8.0f + (float)i) * 6.0f;

            BeginBlendMode(BLEND_ADDITIVE);
            DrawCircleV((Vector2){ x, y }, 30.0f, Fade((Color){ 255, 90, 20, 255 }, 0.2f));
            EndBlendMode();
            DrawCircleV((Vector2){ x, y }, 12.0f, (Color){ 255, 150, 40, 255 });
            DrawCircleV((Vector2){ x, y }, 6.0f, (Color){ 255, 240, 160, 255 });
        }
        EndMode2D();
    }
    story_snake(hx, GROUND_Y, 11, T, (page == 1) ? 7.0f : 2.0f, (page == 2) ? MOOD_ANGRY : MOOD_HURT);
}

/* ------------------------------------------------------------------------- */
/* Scenes of the second boss: the Demon Engineer                             */
/* ------------------------------------------------------------------------- */

/* Where the letters of PROGRAMMING float in the opening (they look random, but are fixed). */
static const float LET_POS[11][2] = {
    { 140, 150 }, { 520, 120 }, { 300, 340 }, { 860, 120 }, { 420, 230 }, { 90, 300 },
    { 650, 330 }, { 230, 200 }, { 780, 300 }, { 560, 220 }, { 360, 110 }
};

#define ENG_X 740.0f
#define ENG_Y 275.0f
#define ENG_S 50.0f

static void rainbow_word(float cy, float size, float time)
{
    for (int i = 0; i < BOSS2_LETTERS; i++)
        boss_draw_letter((float)SCREEN_W / 2.0f + ((float)i - 5.0f) * (size * 1.2f), cy, size, BOSS2_WORD[i], 1.0f, time);
}

static void scene_intro2(int page, float pt, float T)
{
    float shake = (page == 0) ? 4.0f : (page == 2 && pt < 1.2f) ? 5.0f * (1.0f - pt / 1.2f) : 0.0f;
    Camera2D cam = { 0 };

    cam.zoom = 1.0f;
    cam.offset = (Vector2){ sinf(T * 80.0f) * shake, cosf(T * 90.0f) * shake };
    engineer_scenery(T, (page == 0) ? 0.5f : 1.0f);
    BeginMode2D(cam);

    if (page == 0) {                                                  /* the ground trembles, bits of rock fall */
        for (int i = 0; i < 8; i++) {
            float u = fmodf(T * 0.8f + (float)i * 0.131f, 1.0f);

            DrawRectangle(80 + i * 115, (int)(60.0f + u * 420.0f), 8, 8, Fade((Color){ 60, 120, 150, 255 }, 1.0f - u));
        }
    } else if (page == 1) {                                           /* a big code window rises out of the floor */
        float k = smooth(pt / 1.4f);
        float h = 280.0f * k;

        code_window(560.0f, GROUND_Y + 20.0f - h, 360.0f, h, T, 1.0f);
        if (k > 0.8f)
            centered("BOOTING...", 740, (int)(GROUND_Y - 200.0f), 26, Fade((Color){ 120, 255, 200, 255 }, 0.9f));
    } else {
        float rise = (page == 2) ? smooth(pt / 1.2f) : 1.0f;
        float glitch = (page == 2) ? 1.0f - rise : 0.12f + 0.1f * sinf(T * 3.0f);

        draw_engineer(ENG_X, ENG_Y + (1.0f - rise) * 330.0f, ENG_S, T, (page == 2) ? clamp01(pt / 0.5f) : 1.0f,
                      0.35f + 0.25f * ((page >= 3) ? 1.0f : 0.0f), 0.0f, glitch, 0.0f);
        if (page == 4 || page == 5) {                                  /* the letters of PROGRAMMING fly out of his screen */
            for (int i = 0; i < BOSS2_LETTERS; i++) {
                float ts = (page == 4) ? 0.2f + 0.25f * (float)i : -10.0f;
                float k = (page == 4) ? smooth((pt - ts) / 0.7f) : 1.0f;
                float x = 590.0f + (LET_POS[i % 11][0] - 590.0f) * k;
                float y = 300.0f + (LET_POS[i % 11][1] - 300.0f) * k + ((k >= 1.0f) ? sinf(T * 2.0f + (float)i) * 6.0f : 0.0f);

                if (page == 4 && pt < ts)
                    continue;
                boss_draw_letter(x, y, 52.0f, BOSS2_WORD[i], clamp01(k * 2.0f), T);
            }
        }
    }
    EndMode2D();
    story_snake((page == 0) ? 330.0f : 250.0f, GROUND_Y, 11, T, (page == 5) ? 3.0f : 1.0f,
                (page == 5) ? MOOD_ANGRY : MOOD_SCARED);
}

static void scene_win2(int page, float pt, float T)
{
    float strength = (page <= 2) ? 1.0f : (page == 3) ? 1.0f - clamp01(pt / 3.0f) : 0.0f;
    float shake = (page == 2 && pt < 1.4f) ? 6.0f * (1.0f - pt / 1.4f) : 0.0f;
    Camera2D cam = { 0 };

    cam.zoom = 1.0f;
    cam.offset = (Vector2){ sinf(T * 80.0f) * shake, cosf(T * 90.0f) * shake };
    if (page == 4) {                                                  /* the whole game is cleared: sun, confetti, rainbow word */
        story_scenery(T, 0.0f);
        for (int i = 0; i < 50; i++) {
            float u = fmodf(T * (0.25f + 0.05f * (float)(i % 5)) + (float)i * 0.173f, 1.0f);
            Color cc = (i % 3 == 0) ? (Color){ 255, 90, 120, 255 } : (i % 3 == 1) ? (Color){ 255, 220, 80, 255 } : (Color){ 90, 220, 255, 255 };

            DrawRectanglePro((Rectangle){ (float)((i * 71) % SCREEN_W), -20.0f + u * 540.0f, 8.0f, 4.0f }, (Vector2){ 0, 0 }, T * 200.0f + (float)i * 40.0f, cc);
        }
        rainbow_word(150.0f, 54.0f, T);
        {
            float sc = 1.0f + 0.05f * sinf(T * 4.0f);
            int fs = (int)(70.0f * sc);

            centered("GAME CLEAR!", SCREEN_W / 2 + 3, 233, fs, (Color){ 90, 40, 0, 255 });
            centered("GAME CLEAR!", SCREEN_W / 2, 230, fs, (Color){ 255, 225, 90, 255 });
        }
        story_snake(480.0f, GROUND_Y, 11, T, 6.0f, MOOD_HAPPY);
        return;
    }
    engineer_scenery(T, strength);
    if (page == 3) {                                                  /* the light of the sun slowly comes back */
        float k = 0.92f * smooth(pt / 3.0f);

        DrawRectangleGradientV(0, 0, SCREEN_W, SCREEN_H, Fade((Color){ 110, 190, 255, 255 }, k), Fade((Color){ 255, 215, 170, 255 }, k));
    }
    BeginMode2D(cam);
    {
        float anger = 1.0f, flash = 0.0f, glitch = 0.0f, diss = 0.0f;

        if (page == 0) {
            anger = 0.5f;
        } else if (page == 1) {
            glitch = 0.2f + 0.5f * clamp01((pt - 1.0f) / 2.0f);
        } else if (page == 2) {
            glitch = 1.0f;
            flash = (pt > 0.1f && pt < 0.5f) ? 1.0f - (pt - 0.1f) / 0.4f : 0.0f;
        } else {
            glitch = 0.6f;
            diss = clamp01(pt / 3.0f);
        }
        draw_engineer(ENG_X, ENG_Y, ENG_S, T, 1.0f, anger, flash, glitch, diss);
    }
    if (page == 0) {                                                  /* the letters circle around the snake, then line up as PROGRAMMING */
        float u = smooth((pt - 1.0f) / 1.2f);

        for (int i = 0; i < BOSS2_LETTERS; i++) {
            float a = T * 1.8f + (float)i * 0.571f;
            float ox = 250.0f + cosf(a) * 130.0f, oy = GROUND_Y - 80.0f + sinf(a) * 60.0f;
            float lx = (float)SCREEN_W / 2.0f + ((float)i - 5.0f) * 66.0f, ly = 150.0f;

            boss_draw_letter(ox + (lx - ox) * u, oy + (ly - oy) * u, 48.0f, BOSS2_WORD[i], 1.0f, T);
        }
    } else if (page == 1) {                                           /* the word is compiled: a progress bar, then BUILD SUCCESSFUL */
        float prog = clamp01((pt - 0.8f) / 2.0f);

        for (int i = 0; i < BOSS2_LETTERS; i++) {
            float lx = (float)SCREEN_W / 2.0f + ((float)i - 5.0f) * 66.0f, ly = 150.0f;
            float k = smooth((pt - 0.2f - 0.1f * (float)i) / 0.6f);

            boss_draw_letter(lx + (590.0f - lx) * k, ly + (310.0f - ly) * k, 48.0f * (1.0f - 0.6f * k), BOSS2_WORD[i], 1.0f - 0.7f * k, T);
        }
        DrawRectangle(300, 372, 300, 20, (Color){ 4, 20, 40, 255 });
        DrawRectangle(300, 372, (int)(300.0f * prog), 20, (Color){ 60, 230, 140, 255 });
        DrawRectangleLines(300, 372, 300, 20, (Color){ 60, 230, 255, 255 });
        if (prog < 1.0f)
            DrawText("COMPILING...", 300, 350, 20, (Color){ 120, 255, 200, 255 });
        else
            DrawText("BUILD SUCCESSFUL", 300, 350, 20, (Color){ 120, 255, 160, 255 });
    } else if (page == 2) {
        if (sinf(T * 12.0f) > -0.3f) {
            centered("ERROR 404", SCREEN_W / 2 + 3, 123, 64, (Color){ 60, 0, 10, 255 });
            centered("ERROR 404", SCREEN_W / 2, 120, 64, (Color){ 255, 60, 80, 255 });
            centered("BOSS NOT FOUND", SCREEN_W / 2, 188, 30, (Color){ 255, 160, 170, 255 });
        }
    }
    EndMode2D();
    story_snake(250.0f, GROUND_Y, 11, T, 2.0f, (page == 3) ? MOOD_HAPPY : MOOD_ANGRY);
}

/* A red error popup flying through the scene. */
static void error_popup(float x, float y, float w, float h, float alpha)
{
    DrawRectangle((int)x, (int)y, (int)w, (int)h, Fade((Color){ 230, 230, 240, 255 }, alpha));
    DrawRectangle((int)x, (int)y, (int)w, 18, Fade((Color){ 200, 30, 50, 255 }, alpha));
    DrawText("X", (int)(x + w - 14.0f), (int)y + 2, 14, Fade(WHITE, alpha));
    DrawText("SYNTAX ERROR", (int)(x + 12.0f), (int)(y + h * 0.5f), 18, Fade((Color){ 190, 20, 40, 255 }, alpha));
    DrawText("missing ';'", (int)(x + 12.0f), (int)(y + h * 0.5f + 22.0f), 14, Fade((Color){ 40, 40, 60, 255 }, alpha));
}

static void scene_lose2(int page, float pt, float T)
{
    (void)pt;
    if (page == 2)
        story_scenery(T, 0.55f - 0.25f * smooth(pt / 3.0f));
    else
        engineer_scenery(T, 1.0f);
    if (page <= 1) {
        draw_engineer(ENG_X, ENG_Y, 54.0f, T, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f);
        for (int i = 0; i < 3; i++) {                                 /* error popups flying at the snake */
            float u = fmodf(T * 0.55f + (float)i * 0.33f, 1.0f);

            error_popup(600.0f - 420.0f * u + (float)i * 14.0f, 330.0f - 110.0f * sinf(u * 3.14159f) + (float)i * 24.0f, 150.0f, 80.0f, 0.95f);
        }
    }
    story_snake((page == 1) ? 210.0f + 6.0f * sinf(T * 20.0f) : 250.0f, GROUND_Y, 11, T, (page == 1) ? 6.0f : 2.0f, (page == 2) ? MOOD_ANGRY : MOOD_HURT);
}

/* ------------------------------------------------------------------------- */
/* Scenes of the final boss: the Demon Father                                */
/* ------------------------------------------------------------------------- */

#define FATHER_X 730.0f
#define FATHER_Y 262.0f
#define FATHER_S 48.0f

/* A burst of colored sparks (fireworks). */
static void fireworks(float t)
{
    for (int k = 0; k < 6; k++) {
        float u = fmodf(t * 0.6f + (float)k * 0.17f, 1.0f);
        float cx = 120.0f + (float)((k * 173) % 760), cy = 100.0f + (float)((k * 97) % 180);
        Color cc = (k % 3 == 0) ? (Color){ 255, 90, 120, 255 } : (k % 3 == 1) ? (Color){ 255, 220, 80, 255 } : (Color){ 100, 230, 255, 255 };

        for (int i = 0; i < 18; i++) {
            float a = (float)i * 0.349f;
            float r = 20.0f + 120.0f * u;

            DrawCircleV((Vector2){ cx + cosf(a) * r, cy + sinf(a) * r + 30.0f * u * u }, 3.0f * (1.0f - u) + 1.0f, Fade(cc, 1.0f - u));
        }
    }
}

static void scene_intro3(int page, float pt, float T)
{
    float shake = (page == 2 && pt < 1.4f) ? 7.0f * (1.0f - pt / 1.4f) : (page == 1 && pt > 1.0f) ? 3.0f : 0.0f;
    Camera2D cam = { 0 };

    cam.zoom = 1.0f;
    cam.offset = (Vector2){ sinf(T * 80.0f) * shake, cosf(T * 90.0f) * shake };
    father_scenery(T, (page <= 1) ? 1.0f : 0.5f);
    if (page >= 4)
        tile_floor((page == 4) ? pt : 99.0f, T);
    BeginMode2D(cam);

    if (page == 1) {                                                  /* a huge silhouette rises, then he is lit up */
        float rise = smooth(pt / 2.5f);

        draw_demon_father(FATHER_X, FATHER_Y + (1.0f - rise) * 360.0f, FATHER_S + 6.0f, T, 0.25f + 0.75f * clamp01((pt - 1.5f) / 1.0f), 0.4f, 0.0f, 0.0f);
    } else if (page == 2 || page == 3) {
        draw_demon_father(FATHER_X, FATHER_Y, FATHER_S + 6.0f, T, 1.0f, (page == 3) ? 1.0f : 0.7f, 0.0f, 0.0f);
        if (page == 3)
            for (int k = 0; k < 3; k++) {                             /* shock waves */
                float u = fmodf(pt * 1.1f + (float)k * 0.33f, 1.0f);

                DrawCircleLines((int)FATHER_X, (int)FATHER_Y, 80.0f + 320.0f * u, Fade((Color){ 255, 80, 200, 255 }, 1.0f - u));
            }
    } else if (page >= 5) {
        /* he shrinks into smoke and a snake appears; later the snake slithers around */
        float k = (page == 5) ? clamp01(pt / 1.6f) : 1.0f;
        float fs = (FATHER_S + 6.0f) * (1.0f - 0.7f * smooth(k));

        if (k < 1.0f)
            draw_demon_father(FATHER_X, FATHER_Y + 150.0f * smooth(k), fs, T, 1.0f - smooth(k), 1.0f, 0.0f, 0.0f);
        for (int i = 0; i < 12 && page == 5; i++) {                   /* purple smoke puffs */
            float u = fmodf(pt * 1.2f + (float)i * 0.083f, 1.0f);

            DrawCircleV((Vector2){ FATHER_X + sinf((float)i * 2.1f) * 90.0f * u, GROUND_Y - 40.0f - 120.0f * u }, 10.0f + 26.0f * u, Fade((Color){ 140, 40, 170, 255 }, 0.4f * (1.0f - u)));
        }
        if (k > 0.45f)
            story_snake_ex(FATHER_X + 120.0f + ((page >= 6) ? 40.0f * sinf(T * 1.4f) : 0.0f), GROUND_Y + 8.0f, 12, T, 7.0f, MOOD_ANGRY, 1, true);
    }
    EndMode2D();
    if (page == 4 && pt > 0.3f)
        centered("The floor is vanishing!", SCREEN_W / 2, 130, 30, Fade((Color){ 255, 140, 160, 255 }, 0.6f + 0.4f * sinf(T * 8.0f)));
    story_snake_ex(220.0f, GROUND_Y, 11, T, (page >= 6) ? 3.0f : 1.0f, (page >= 6) ? MOOD_ANGRY : MOOD_SCARED, 0, false);
}

static void scene_win3(int page, float pt, float T)
{
    float day = (page <= 1) ? 1.0f : (page == 2) ? 0.5f : 0.0f;                 /* darkness: 1 = black sky, 0 = sunny day */
    float hero_x = (page == 0) ? 300.0f + 270.0f * smooth(pt / 1.2f) : (page >= 4) ? 470.0f : 250.0f;

    if (day > 0.9f)
        father_scenery(T, 0.5f);
    else
        story_scenery(T, (page == 2) ? 0.35f - 0.35f * smooth(pt / 3.0f) : 0.0f);
    if (page == 0) {                                                  /* the snake catches the Demon Father snake */
        story_snake_ex(740.0f + 5.0f * sinf(T * 20.0f), GROUND_Y + 8.0f, 12, T, 8.0f, MOOD_HURT, 1, true);
        if (pt > 1.1f) {
            float u = clamp01((pt - 1.1f) / 0.4f);

            BeginBlendMode(BLEND_ADDITIVE);
            for (int i = 0; i < 14; i++)
                DrawLineEx((Vector2){ 640.0f, GROUND_Y - 10.0f }, (Vector2){ 640.0f + cosf((float)i * 0.449f) * 90.0f * u, GROUND_Y - 10.0f + sinf((float)i * 0.449f) * 90.0f * u }, 4.0f, Fade((Color){ 255, 240, 140, 255 }, 1.0f - u * 0.7f));
            EndBlendMode();
            centered("CAUGHT!", 640, (int)GROUND_Y - 150, 54, (Color){ 255, 230, 90, 255 });
        }
    } else if (page == 1) {                                           /* he changes back and kneels in front of the winner */
        float k = smooth(pt / 1.0f);

        draw_demon_father(FATHER_X, FATHER_Y + 50.0f, FATHER_S * (0.4f + 0.45f * k), T, k, 0.1f, (pt < 1.0f) ? 1.0f - pt : 0.0f, 0.0f);
    } else if (page == 2 || page == 3) {                              /* the whole demon family */
        draw_demon_king(480.0f, 300.0f, 30.0f, T, 1.0f, 0.1f, 0.0f, 0.0f, 0.0f);
        draw_engineer(640.0f, 300.0f, 30.0f, T, 1.0f, 0.1f, 0.0f, 0.0f, 0.0f);
        draw_demon_father(820.0f, 290.0f, 33.0f, T, 1.0f, 0.1f, 0.0f, 0.0f);
    } else {                                                          /* the final celebration */
        fireworks(T);
        draw_demon_king(150.0f, 330.0f, 24.0f, T, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f);
        draw_engineer(300.0f, 330.0f, 24.0f, T, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f);
        draw_demon_father(810.0f, 330.0f, 26.0f, T, 1.0f, 0.0f, 0.0f, 0.0f);
        for (int i = 0; i < 40; i++) {
            float u = fmodf(T * (0.25f + 0.05f * (float)(i % 5)) + (float)i * 0.173f, 1.0f);
            Color cc = (i % 3 == 0) ? (Color){ 255, 90, 120, 255 } : (i % 3 == 1) ? (Color){ 255, 220, 80, 255 } : (Color){ 90, 220, 255, 255 };

            DrawRectanglePro((Rectangle){ (float)((i * 71) % SCREEN_W), -20.0f + u * 540.0f, 8.0f, 4.0f }, (Vector2){ 0, 0 }, T * 200.0f + (float)i * 40.0f, cc);
        }
        if (page == 5) {
            float sc = 1.0f + 0.04f * sinf(T * 4.0f);

            centered("CONGRATULATIONS!", SCREEN_W / 2 + 3, 123, (int)(66.0f * sc), (Color){ 90, 40, 0, 255 });
            centered("CONGRATULATIONS!", SCREEN_W / 2, 120, (int)(66.0f * sc), (Color){ 255, 225, 90, 255 });
            centered("ALL LEVELS CLEARED", SCREEN_W / 2 + 2, 198, 28, (Color){ 20, 30, 70, 255 });
            centered("ALL LEVELS CLEARED", SCREEN_W / 2, 196, 28, WHITE);
        }
    }
    if (page != 0)
        story_snake_ex(hero_x, GROUND_Y, 11, T, (page >= 4) ? 6.0f : 2.0f, (page >= 2) ? MOOD_HAPPY : MOOD_ANGRY, 0, page >= 4);
    else
        story_snake_ex(hero_x - 120.0f, GROUND_Y + 8.0f, 11, T, 3.0f, MOOD_ANGRY, 0, false);
}

static void scene_lose3(int page, float pt, float T)
{
    float day = (page <= 1) ? 1.0f : (page == 2) ? 0.6f - 0.3f * smooth(pt / 3.0f) : 0.25f - 0.25f * smooth(pt / 3.0f);

    if (page <= 1) {
        father_scenery(T, 0.5f);
        tile_floor(99.0f, T);
        draw_demon_father(FATHER_X, FATHER_Y, FATHER_S + 4.0f, T, 1.0f, 0.9f, 0.0f, 0.0f);
        if (page == 0) {                                              /* the snake is falling into a hole */
            float k = smooth(pt / 1.6f);

            DrawEllipse(250, (int)GROUND_Y + 40, 70.0f, 16.0f, (Color){ 2, 0, 6, 255 });
            DrawEllipseLines(250, (int)GROUND_Y + 40, 70.0f + 4.0f * sinf(T * 6.0f), 16.0f, (Color){ 190, 60, 220, 255 });
            story_snake_ex(250.0f, GROUND_Y + 40.0f * k, 11, T, 6.0f, MOOD_HURT, 0, false);
            return;
        }
        story_snake_ex(250.0f + 5.0f * sinf(T * 20.0f), GROUND_Y, 11, T, 5.0f, MOOD_HURT, 0, false);
        return;
    }
    story_scenery(T, day);
    if (page == 3) {                                                  /* cheer up: stars burst around a snake with a headband */
        float hop = fabsf(sinf(T * 4.0f)) * 36.0f;

        for (int i = 0; i < 14; i++) {
            float a = (float)i * 0.449f + T * 0.5f, r = 120.0f + 30.0f * sinf(T * 3.0f + (float)i);
            Vector2 c = { 480.0f + cosf(a) * r * 1.5f, 250.0f + sinf(a) * r * 0.7f };

            tri((Vector2){ c.x, c.y - 9.0f }, (Vector2){ c.x - 6.0f, c.y + 5.0f }, (Vector2){ c.x + 6.0f, c.y + 5.0f }, Fade((Color){ 255, 225, 90, 255 }, 0.9f));
            tri((Vector2){ c.x, c.y + 9.0f }, (Vector2){ c.x - 6.0f, c.y - 5.0f }, (Vector2){ c.x + 6.0f, c.y - 5.0f }, Fade((Color){ 255, 225, 90, 255 }, 0.9f));
        }
        centered("KEEP TRYING!", SCREEN_W / 2 + 3, 103, 64, (Color){ 90, 40, 0, 255 });
        centered("KEEP TRYING!", SCREEN_W / 2, 100, 64, (Color){ 255, 225, 90, 255 });
        story_snake_ex(480.0f, GROUND_Y - hop, 11, T, 6.0f, MOOD_HAPPY, 0, false);
        DrawLineEx((Vector2){ 474.0f, GROUND_Y - hop - 13.0f }, (Vector2){ 500.0f, GROUND_Y - hop - 14.0f }, 5.0f, (Color){ 235, 60, 70, 255 });         /* headband */
        DrawLineEx((Vector2){ 474.0f, GROUND_Y - hop - 13.0f }, (Vector2){ 462.0f, GROUND_Y - hop - 6.0f }, 3.0f, (Color){ 235, 60, 70, 255 });
        return;
    }
    story_snake_ex(300.0f, GROUND_Y, 11, T, 2.0f, (page == 2) ? MOOD_ANGRY : MOOD_HURT, 0, false);
}

/* ------------------------------------------------------------------------- */
/* Whole page: scene + black bars + dialogue box + SKIP button               */
/* ------------------------------------------------------------------------- */

void boss_draw_story(StoryKind kind, int page, float pt, float total, int chars)
{
    int n;
    const Page *p = pages_of(kind, &n);
    const Page *pg;
    int len, show;
    char buf[160];
    bool done, hover;
    int box_y = SCREEN_H - (int)BOT_BAR;

    if (page < 0 || page >= n)
        return;
    pg = &p[page];
    len = (int)strlen(pg->text);
    show = (chars < len) ? chars : len;
    done = (show >= len);

    if (kind == STORY_INTRO)
        scene_intro(page, pt, total);
    else if (kind == STORY_WIN)
        scene_win(page, pt, total);
    else if (kind == STORY_LOSE)
        scene_lose(page, pt, total);
    else if (kind == STORY2_INTRO)
        scene_intro2(page, pt, total);
    else if (kind == STORY2_WIN)
        scene_win2(page, pt, total);
    else if (kind == STORY2_LOSE)
        scene_lose2(page, pt, total);
    else if (kind == STORY3_INTRO)
        scene_intro3(page, pt, total);
    else if (kind == STORY3_WIN)
        scene_win3(page, pt, total);
    else
        scene_lose3(page, pt, total);

    /* cinema bars + dialogue box */
    DrawRectangle(0, 0, SCREEN_W, (int)TOP_BAR, BLACK);
    DrawRectangle(0, box_y, SCREEN_W, (int)BOT_BAR, Fade(BLACK, 0.92f));
    DrawRectangle(0, box_y, SCREEN_W, 3, (Color){ 255, 80, 90, 255 });
    if (pg->speaker != NULL) {
        int tw = MeasureText(pg->speaker, 22);

        DrawRectangle(40, box_y - 18, tw + 28, 34, (Color){ 140, 16, 40, 255 });
        DrawRectangleLines(40, box_y - 18, tw + 28, 34, (Color){ 255, 130, 140, 255 });
        DrawText(pg->speaker, 54, box_y - 11, 22, WHITE);
    }
    memcpy(buf, pg->text, (size_t)show);
    buf[show] = '\0';
    {
        int fs = 26;

        while (fs > 14 && MeasureText(pg->text, fs) > SCREEN_W - 60)      /* long sentences get a smaller font */
            fs--;
        DrawText(buf, SCREEN_W / 2 - MeasureText(pg->text, fs) / 2, box_y + 44 + (26 - fs) / 2, fs,
                 (pg->speaker != NULL) ? (Color){ 255, 190, 190, 255 } : WHITE);
    }
    if (done && sinf(total * 6.0f) > -0.2f)
        DrawText((page == n - 1) ? "ENTER: finish  >>" : "ENTER: next  >>", SCREEN_W - 230, box_y + 104, 18, (Color){ 255, 230, 140, 255 });
    else if (!done)
        DrawText("ENTER: show all", SCREEN_W - 230, box_y + 104, 18, (Color){ 150, 150, 160, 255 });
    for (int i = 0; i < n; i++)                                       /* page dots */
        DrawCircle(40 + i * 18, box_y + 112, 5.0f, (i == page) ? (Color){ 255, 230, 140, 255 } : (Color){ 80, 80, 90, 255 });

    /* SKIP button in the top right corner */
    hover = boss_skip_hit(GetMouseX(), GetMouseY());
    DrawRectangle(BOSS_SKIP_X, BOSS_SKIP_Y, BOSS_SKIP_W, BOSS_SKIP_H, hover ? (Color){ 255, 90, 100, 255 } : (Color){ 30, 30, 40, 235 });
    DrawRectangleLines(BOSS_SKIP_X, BOSS_SKIP_Y, BOSS_SKIP_W, BOSS_SKIP_H, (Color){ 255, 160, 170, 255 });
    DrawText("SKIP >>", BOSS_SKIP_X + 18, BOSS_SKIP_Y + 9, 20, WHITE);
}

/* ------------------------------------------------------------------ */
/* The mission page: shown after the boss has finished talking.        */
/* ------------------------------------------------------------------ */

static void brief_line(int y, const char *text, Color c, int fs)
{
    int w = MeasureText(text, fs);

    while (w > SCREEN_W - 80 && fs > 12) {          /* long lines shrink to fit */
        fs--;
        w = MeasureText(text, fs);
    }
    DrawText(text, (SCREEN_W - w) / 2, y, fs, c);
}

void boss_draw_briefing(int boss, float t)
{
    static const char *const TITLE[3] = { "MISSION: BEAT THE DEMON KING", "MISSION: BEAT THE DEMON ENGINEER",
                                          "FINAL MISSION: CATCH THE DEMON FATHER" };
    static const char *const GOAL[3] = { "Collect ALL 8 swords lying on the map!", "Collect ALL 11 letters of PROGRAMMING!",
                                         "Touch the Demon Father (the purple snake) with your head!" };
    static const char *const RULE1[3] = { "Swords are worth 50 points each. Take them in any order.",
                                          "Letters are worth 30 points each. Take them in any order.",
                                          "He runs away from you, but he rests now and then, so you are faster." };
    static const char *const RULE2[3] = { "Beating him gives +100 points and an extra life.",
                                          "Beating him gives +150 points and an extra life.",
                                          "Catching him gives +300 points and ends the game with a win." };
    static const char *const RULE3[3] = { "Walls, fire, obstacles and your own tail are still deadly.",
                                          "Walls, obstacles and your own tail are still deadly.",
                                          "Walls, black holes in the floor and your own tail are deadly." };
    static const char *const RULE4[3] = { "You have 3 lives here. There is no beat bar in this level.",
                                          "You have 3 lives here. There is no beat bar in this level.",
                                          "You have only ONE life. This is the last level of the game!" };
    Color accent = (boss == 1) ? (Color){ 255, 90, 100, 255 }
                 : (boss == 2) ? (Color){ 80, 240, 200, 255 }
                               : (Color){ 200, 120, 255, 255 };
    int i = boss - 1;
    float a = t * 3.0f;
    float pulse = 0.5f + 0.5f * sinf(t * 4.0f);

    if (a > 1.0f)
        a = 1.0f;
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, (Color){ 8, 8, 20, 255 });
    DrawRectangleLinesEx((Rectangle){ 30, 30, SCREEN_W - 60, SCREEN_H - 60 }, 3, Fade(accent, 0.8f * a));
    brief_line(70, TITLE[i], Fade(accent, a), 36);
    DrawRectangle(120, 125, SCREEN_W - 240, 2, Fade(accent, 0.6f * a));

    /* a little picture of the goal */
    if (boss == 1) {
        for (int k = 0; k < 8; k++)
            DrawRectangle(SCREEN_W / 2 - 120 + k * 30, 150, 8, 30, Fade((Color){ 220, 230, 255, 255 }, a));
    } else if (boss == 2) {
        for (int k = 0; k < BOSS2_LETTERS; k++)
            boss_draw_letter(SCREEN_W / 2 - 150 + k * 30, 165, 26.0f, BOSS2_WORD[k], a, t);
    } else {
        boss_draw_crown(SCREEN_W / 2, 165, 30.0f, 0, t);
    }

    brief_line(220, GOAL[i], Fade((Color){ 255, 230, 120, 255 }, a), 30);
    brief_line(290, RULE1[i], Fade(RAYWHITE, a), 22);
    brief_line(330, RULE2[i], Fade(RAYWHITE, a), 22);
    brief_line(370, RULE3[i], Fade(RAYWHITE, a), 22);
    brief_line(410, RULE4[i], Fade(RAYWHITE, a), 22);
    brief_line(500, "Press ENTER to begin", Fade(accent, (0.4f + 0.6f * pulse) * a), 28);
    brief_line(SCREEN_H - 60, "Esc: start right away", Fade(GRAY, a), 16);
}
