/*
 * render.h - everything that draws pixels (Raylib), plus little particle effects.
 * This module only READS the Game; it never changes the rules.
 */
#ifndef RENDER_H
#define RENDER_H

#include "game.h"
#include "raylib.h"
#include "rhythm.h"

#define SCREEN_W 960
#define SCREEN_H 640
#define BAR_HIT_X 84.0f                      /* where the beat notes must arrive (bottom left) */
#define BAR_HIT_Y ((float)(SCREEN_H - 66))

#define MAX_PARTICLES 160

typedef struct {
    float x, y;          /* position in pixels                    */
    float vx, vy;        /* speed in pixels per second            */
    float life;          /* seconds left; <= 0 means unused       */
    float max_life;
    float size;
    Color color;
} Particle;

/* Visual effects state (kept inside App, not global). */
typedef struct {
    Particle particles[MAX_PARTICLES];
    float shake;         /* screen shake strength, fades to 0     */
    int   judge;         /* last Judge, shown as a popup          */
    float judge_timer;   /* seconds the popup stays visible       */
    unsigned rng;        /* tiny private random generator         */
} Fx;

/* Where the map is drawn on the screen. */
typedef struct {
    int cell;            /* size of one cell in pixels            */
    int ox, oy;          /* top-left corner of the map            */
} Layout;

/*
 * The "stage lights". They follow the beat of the music:
 *   phase  0..1 inside the current beat
 *   pulse  1 right on the beat, then fades to 0 (use it to make things flash)
 *   hue    base color of the lights in degrees (the level changes it)
 */
typedef struct {
    float phase;
    float pulse;
    float hue;
} Lights;

/* Looks of the snake, chosen in the menu. */
typedef enum { SKIN_NEON, SKIN_RAINBOW, SKIN_FIRE, SKIN_COUNT } Skin;
const char *skin_name(int skin);

/* Where we are in the music: used to draw the beat bar. */
typedef struct {
    float pos;           /* song position in beats since the song (re)started */
    float abs;           /* the same, but counting every earlier loop of the song */
    float beat_sec;      /* length of one beat in seconds         */
    int bpm;
    const char *song;    /* song name                             */
} Beat;

Layout layout_compute(const Game *g);

void fx_reset(Fx *fx);
void fx_update(Fx *fx, float dt);
void fx_burst(Fx *fx, const Layout *l, Point cell, Color color, int count);
void fx_burst_at(Fx *fx, float x, float y, Color color, int count);   /* same, at a pixel position */

/* Whole-screen drawing helpers. Call between BeginDrawing() and EndDrawing(). */
void render_background(float time, const Lights *lights);
void render_game(const Game *g, const Fx *fx, float time, const Lights *lights,
                 const Rhythm *rhythm, const Beat *beat, int skin);
void render_menu(const char *width_text, const char *height_text, int field,
                 const char *error, int high_score, bool muted_known, bool muted,
                 int song_choice, int skin, int speed, int offset_ms, float time, const Lights *lights);
/* rhythm may be NULL; if given, the panel also shows the PERFECT / GOOD / BAD percentages. */
void render_overlay(const char *title, const char *line1, const char *line2, Color accent,
                    const Rhythm *rhythm);
void render_bye(float time, const Lights *lights);

/* The rules and the effect of every booster. */
void render_help(float time, const Lights *lights);

#endif /* RENDER_H */
