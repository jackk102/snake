/*
 * boss.h - the hidden Demon King level: the WARNING transition, the story
 * scenes (before and after the fight), the boss graphics and the sword icons.
 * Everything here only DRAWS; the rules of the level live in game.c and the
 * flow (which page is shown, what ENTER does) lives in app.c.
 *
 * A story is a list of pages. Every page has one line of text; the player
 * presses ENTER to show the whole line and ENTER again for the next page.
 */
#ifndef BOSS_H
#define BOSS_H

#include <stdbool.h>

#include "render.h"

#define BOSS_TYPE_CPS    34.0f      /* letters per second of the typewriter effect */
#define BOSS_WARNING_SEC 3.0f       /* the automatic WARNING animation before the story pages */

/* The three stories. */
typedef enum {
    STORY_INTRO,                    /* before the fight: the snake enters the Demon King's land   */
    STORY_WIN,                      /* the kill animation: the swords, the slash, the Demon King falls */
    STORY_LOSE,                     /* the snake is beaten and retreats                           */
    STORY2_INTRO,                   /* the Demon Engineer, the Demon King's older brother, appears */
    STORY2_WIN,                     /* PROGRAMMING is complete: build successful, the engineer crashes */
    STORY2_LOSE,                    /* "syntax error": the snake has to try again                  */
    STORY3_INTRO,                   /* the Demon Father, the real boss, turns into a snake         */
    STORY3_WIN,                     /* congratulations: the whole game is cleared                  */
    STORY3_LOSE                     /* keep trying: the game is over, but try again                */
} StoryKind;

/* What boss_story_cue() asks app.c to play. */
#define BOSS_CUE_NONE     0
#define BOSS_CUE_ROAR     1
#define BOSS_CUE_SWORD    2
#define BOSS_CUE_SLASH    3
#define BOSS_CUE_VICTORY  4
#define BOSS_CUE_GLITCH   5
#define BOSS_CUE_KEY      6

/* The SKIP button in the top right corner (clickable with the mouse; Esc does the same). */
#define BOSS_SKIP_W 120
#define BOSS_SKIP_H 36
#define BOSS_SKIP_X (SCREEN_W - BOSS_SKIP_W - 14)
#define BOSS_SKIP_Y 14
bool boss_skip_hit(int mouse_x, int mouse_y);

int boss_story_pages(StoryKind kind);
int boss_story_text_len(StoryKind kind, int page);

/* The red WARNING animation. t = seconds since it started (0 .. BOSS_WARNING_SEC). */
void boss_draw_warning(float t, int boss);       /* boss = 1, 2 or 3 (Demon Father) */

/*
 * One page of a story.
 *   page   which page
 *   pt     seconds since this page appeared (drives the animation of the page)
 *   total  seconds since the story began (drives things that always move, like clouds)
 *   chars  how many letters of the text are visible (the typewriter effect)
 */
void boss_draw_story(StoryKind kind, int page, float pt, float total, int chars);

/* The MISSION page (boss = 1, 2 or 3) that explains the task after the boss has talked. t = seconds since it appeared. */
void boss_draw_briefing(int boss, float t);

/* A sound the page wants between time t0 and t1 (BOSS_CUE_*), or BOSS_CUE_NONE. */
int boss_story_cue(StoryKind kind, int page, float t0, float t1);

/* A small gold crown on a cell: the head of the Demon Father snake (dir = the way he looks). */
void boss_draw_crown(float cx, float cy, float size, int dir, float time);

/* Bottom line of the final level: what to do, and what is deadly. */
void boss_draw_final_hint(const Game *g, float time);

/* One letter tile (a letter of PROGRAMMING) centered at (cx, cy); alpha < 1 for a collected one. */
void boss_draw_letter(float cx, float cy, float size, char ch, float alpha, float time);

/* The word PROGRAMMING at the bottom of the second boss level: collected letters are dimmed. */
void boss_draw_word_progress(const Game *g, float time);

/* One sword standing upright in the middle of a cell (used on the map). */
void boss_draw_sword(float cx, float cy, float size, float angle_deg, float alpha, float time);

/* Faint Demon King and cracks drawn on the arena floor. */
void boss_draw_arena_decor(const Layout *l, const Game *g, float time);

/* A row of sword icons at the bottom of the boss level: bright = still to collect. */
void boss_draw_sword_progress(int left, int total, float time);

/* The Demon King's health bar: it shrinks with every sword. */
void boss_draw_hp_bar(int x, int y, int w, const char *label, int left, int total, float time);

#endif /* BOSS_H */
