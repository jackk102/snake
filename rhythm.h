/*
 * rhythm.h - judging how well a key press is timed to the music.
 *
 * The music has a beat (one beat every 60/bpm seconds). Every time the player
 * presses a direction key we measure how far that moment is from the nearest
 * beat:
 *
 *      PERFECT  within PERFECT_WINDOW seconds of a beat
 *      GOOD     within GOOD_WINDOW seconds
 *      BAD      anything else
 *
 * This module only does the counting. It knows nothing about graphics, sound
 * or the keyboard, so it can be tested without a window.
 */
#ifndef RHYTHM_H
#define RHYTHM_H

#include <stdbool.h>

#define PERFECT_WINDOW 0.070f     /* seconds before or after the beat   */
#define GOOD_WINDOW    0.140f

#define FEVER_COMBO    10         /* PERFECT/GOOD presses in a row that start Fever */
#define FEVER_MULT     2          /* score multiplier during Fever                  */

typedef enum { JUDGE_NONE, JUDGE_PERFECT, JUDGE_GOOD, JUDGE_BAD } Judge;

typedef struct {
    int perfect, good, bad;       /* how many key presses got each judgement */
    int combo;                    /* PERFECT/GOOD presses in a row           */
    int max_combo;
    bool fever;                   /* true from FEVER_COMBO in a row until the next BAD press */
    int fever_count;              /* how many times Fever was reached        */
} Rhythm;

void rhythm_reset(Rhythm *r);

/*
 * Judge one key press. `beats` is the song position in beats at the moment of
 * the press (2.0 = exactly on the third beat); `beat_sec` is the length of one
 * beat in seconds. Updates the counters and returns the judgement.
 */
Judge rhythm_judge(Rhythm *r, float beats, float beat_sec);

/* Extra score for a judgement: 0 for BAD, more for PERFECT and for long combos (doubled in Fever). */
int rhythm_bonus(const Rhythm *r, Judge j);

int rhythm_total(const Rhythm *r);

/*
 * Whole-number percentages of PERFECT, GOOD and BAD (out[0], out[1], out[2]).
 * They always add up to exactly 100 (or are all 0 if nothing was pressed).
 */
void rhythm_percents(const Rhythm *r, int out[3]);

#endif /* RHYTHM_H */
