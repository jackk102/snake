/*
 * boss.h - the hidden Demon King level: the story cutscene, the boss graphics
 * and the victory / retreat screens. Everything here only DRAWS; the rules of
 * the level (swords, winning) live in game.c and the flow lives in app.c.
 */
#ifndef BOSS_H
#define BOSS_H

#include <stdbool.h>

#include "render.h"

/* Length of the whole opening: 3 s warning animation + 4 story scenes. */
#define BOSS_INTRO_SEC   24.0f
#define BOSS_WARNING_SEC 3.0f       /* the transition animation at the start of the opening */
#define BOSS_END_MIN_SEC 1.5f       /* the end screen cannot be skipped before this */

/* Story timeline (seconds since the opening started); app.c uses it to time the sound effects. */
#define BOSS_SCENE_A_START  3.0f    /* the snake collects food in a meadow     */
#define BOSS_SCENE_B_START  8.5f    /* it reaches the Demon King's land        */
#define BOSS_SCENE_C_START 13.5f    /* the Demon King appears                  */
#define BOSS_SCENE_D_START 18.5f    /* swords rain down                        */
#define BOSS_SWORD_DELAY    0.32f   /* seconds between two falling swords      */

/* The opening: a WARNING transition, then a short story film. t = seconds since it started. */
void boss_draw_intro(float t);

/* Overlay for the end of the boss level (drawn on top of the arena). */
void boss_draw_end(float t, bool won);

/* One sword standing upright in the middle of a cell (used on the map). */
void boss_draw_sword(float cx, float cy, float size, float angle_deg, float alpha, float time);

/* Faint Demon King and cracks drawn on the arena floor. */
void boss_draw_arena_decor(const Layout *l, const Game *g, float time);

/* The Demon King's health bar: it shrinks with every sword. */
void boss_draw_hp_bar(int x, int y, int w, int left, int total, float time);

#endif /* BOSS_H */
