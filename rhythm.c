/*
 * rhythm.c - timing judgement. See rhythm.h.
 *
 * AI DISCLOSURE: written with the help of Claude (Anthropic). rhythm_judge()
 * and rhythm_percents() are the most AI-assisted functions here.
 */
#include "rhythm.h"

#include <math.h>

void rhythm_reset(Rhythm *r)
{
    r->perfect = r->good = r->bad = 0;
    r->combo = r->max_combo = 0;
    r->fever = false;
    r->fever_count = 0;
}

/*
 * [AI] Distance to the nearest beat: take the fractional part of `beats`
 * (0..1) and measure to the closer of 0 and 1, then convert beats to seconds.
 */
Judge rhythm_judge(Rhythm *r, float beats, float beat_sec)
{
    float frac = beats - floorf(beats);
    float dist_beats = (frac < 0.5f) ? frac : 1.0f - frac;
    float dist = dist_beats * beat_sec;
    Judge j;

    if (dist <= PERFECT_WINDOW)
        j = JUDGE_PERFECT;
    else if (dist <= GOOD_WINDOW)
        j = JUDGE_GOOD;
    else
        j = JUDGE_BAD;

    if (j == JUDGE_PERFECT)
        r->perfect++;
    else if (j == JUDGE_GOOD)
        r->good++;
    else
        r->bad++;

    if (j == JUDGE_BAD) {
        r->combo = 0;                       /* a bad press breaks the combo ... */
        r->fever = false;                   /* ... and ends Fever */
    } else {
        r->combo++;
        if (r->combo > r->max_combo)
            r->max_combo = r->combo;
        if (!r->fever && r->combo >= FEVER_COMBO) {
            r->fever = true;                /* a long streak starts Fever */
            r->fever_count++;
        }
    }
    return j;
}

int rhythm_bonus(const Rhythm *r, Judge j)
{
    int combo_part = r->combo / 5;          /* +1 point for every 5 in a row ... */

    if (combo_part > 5)
        combo_part = 5;                     /* ... but at most +5 */
    int bonus = 0;

    if (j == JUDGE_PERFECT)
        bonus = 5 + combo_part;
    else if (j == JUDGE_GOOD)
        bonus = 2 + combo_part / 2;
    return r->fever ? bonus * FEVER_MULT : bonus;
}

int rhythm_total(const Rhythm *r)
{
    return r->perfect + r->good + r->bad;
}

/* [AI] Round PERFECT and GOOD, and give BAD the rest so the sum is exactly 100. */
void rhythm_percents(const Rhythm *r, int out[3])
{
    int total = rhythm_total(r);

    if (total == 0) {
        out[0] = out[1] = out[2] = 0;
        return;
    }
    out[0] = (int)(100.0f * (float)r->perfect / (float)total + 0.5f);
    out[1] = (int)(100.0f * (float)r->good / (float)total + 0.5f);
    if (out[0] + out[1] > 100)
        out[1] = 100 - out[0];
    out[2] = 100 - out[0] - out[1];
}
