/*
 * render.h - everything that draws pixels (Raylib), plus little particle effects.
 * This module only READS the Game; it never changes the rules.
 */
#ifndef RENDER_H
#define RENDER_H

#include "game.h"
#include "raylib.h"

#define SCREEN_W 960
#define SCREEN_H 640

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
    unsigned rng;        /* tiny private random generator         */
} Fx;

/* Where the map is drawn on the screen. */
typedef struct {
    int cell;            /* size of one cell in pixels            */
    int ox, oy;          /* top-left corner of the map            */
} Layout;

Layout layout_compute(const Game *g);

void fx_reset(Fx *fx);
void fx_update(Fx *fx, float dt);
void fx_burst(Fx *fx, const Layout *l, Point cell, Color color, int count);

/* Whole-screen drawing helpers. Call between BeginDrawing() and EndDrawing(). */
void render_background(float time);
void render_game(const Game *g, const Fx *fx, float time);
void render_menu(const char *width_text, const char *height_text, int field,
                 const char *error, int high_score, bool muted_known, bool muted, float time);
void render_overlay(const char *title, const char *line1, const char *line2, Color accent);
void render_bye(float time);

#endif /* RENDER_H */
