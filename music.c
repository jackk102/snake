/*
 * music.c - song data, audio synthesis and chart building. See music.h.
 *
 * Music grid: every bar has 16 steps (sixteenth notes).
 * Text patterns below use one character per step:
 *   melody:  '0'-'9','a'-'e' = a note from the A-minor pentatonic scale,
 *            '-' = keep holding the previous note, '.' = silence
 *   drums:   'K' kick, 'S' snare, 'h' closed hi-hat, 'H' open hi-hat
 *
 * AI DISCLOSURE: written with the help of Claude (Anthropic). The synthesis
 * code (add_tone, drum voices, mixing) and the song patterns are AI-assisted;
 * I tuned the tempos and styles by listening and by checking the chart sync.
 */
#include "music.h"

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define STEPS_PER_BAR 16
#define PI_F 3.14159265f

/* ------------------------------------------------------------------------- */
/* Song list                                                                 */
/* ------------------------------------------------------------------------- */

static const SongDef SONGS[SONG_COUNT] = {
    /* name              bpm bars key prog lead drum diff lead_vol */
    { "Neon Lobby",       92,  8,  -5,  1,   0,   1,   0,  0.10f },
    { "Neon Drive",      128, 16,   0,  0,   0,   2,   0,  0.14f },
    { "Festival Lights",  96, 16,   5,  0,   0,   2,   0,  0.18f },
    { "Night Market",    120, 20,   0,  2,   0,   2,   1,  0.18f },
    { "Turbo Snake",     144, 24,  -2,  1,   1,   3,   2,  0.16f },
};

const SongDef *music_song(int id)
{
    if (id < 0 || id >= SONG_COUNT)
        return NULL;
    return &SONGS[id];
}

float music_beat_sec(const SongDef *song)
{
    return 60.0f / (float)song->bpm;
}

float music_length_sec(const SongDef *song)
{
    return (float)(song->bars * STEPS_PER_BAR) * 15.0f / (float)song->bpm;
}

/* ------------------------------------------------------------------------- */
/* Musical data                                                              */
/* ------------------------------------------------------------------------- */

/* Semitones above the scale root for the melody characters '0'-'9','a'-'e'. */
static const int LEAD_SEMI[15] = { 0, 3, 5, 7, 10, 12, 15, 17, 19, 22, 24, 27, 29, 31, 34 };

/* Melody for each chord slot (2 bars = 32 steps). */
static const char *const LEAD_CALM[4] = {
    "5-7-9-7-5-3-5---3-5-7-5-3-2-3---",
    "5-6-8-6-5-3-5---6-8-9-8-6-5-3---",
    "8-9-8-6-5-6-8---9-8-6-5-3-5-6---",
    "7-8-7-5-3-5-7---5-3-2-3-5-7-5---",
};
static const char *const LEAD_BUSY[4] = {
    "57975797575735353535575735352323",
    "56568686565635356868989868685353",
    "89896868898968689898686898985353",
    "78787575787535357575323275753232",
};

typedef struct { int root; bool minor; } Chord;
/*                        Am           F             C            G           Dm           Em  */
static const Chord CHORDS[6] = { {0, true}, {-4, false}, {3, false}, {-2, false}, {5, true}, {7, true} };
/* Each chord lasts 2 bars; a progression repeats every 8 bars. */
static const int PROGRESSIONS[3][4] = { {0, 1, 2, 3}, {0, 2, 3, 1}, {0, 4, 1, 3} };

/* Drum patterns: kick/snare line and hi-hat line, by style (index = style). */
static const char *const DRUM_KS[4]  = { "................", "K.......S.......", "K...S...K...S...", "K..KS...K..KS..." };
static const char *const DRUM_HAT[4] = { "................", "h.......h.......", "h.h.h.h.h.h.h.hH", "..h...h...h...h." };
/* Bass patterns: '1' root, '5' fifth, '8' octave. */
static const char *const BASS_PAT[4] = { "................", "1.......1.......", "1.1.1.1.1.1.1.1.", "1.1.8.1.1.1.8.5." };

static const Chord *chord_of_bar(const SongDef *s, int bar)
{
    return &CHORDS[PROGRESSIONS[s->progression][(bar / 2) % 4]];
}

/* The melody character played at (bar, step). */
static char lead_char(const SongDef *s, int bar, int step)
{
    const char *const *table = s->lead_style ? LEAD_BUSY : LEAD_CALM;
    return table[(bar / 2) % 4][(bar % 2) * STEPS_PER_BAR + step];
}

static int lead_index(char c)       /* '0'-'9','a'-'e' -> 0..14, anything else -> -1 */
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'e')
        return 10 + (c - 'a');
    return -1;
}

static float semitones_to_freq(float base_hz, int semitones)
{
    return base_hz * powf(2.0f, (float)semitones / 12.0f);
}

/* ------------------------------------------------------------------------- */
/* Synthesis                                                                 */
/* ------------------------------------------------------------------------- */

typedef enum { VOICE_SQUARE, VOICE_PULSE, VOICE_TRIANGLE } Voice;

typedef struct {
    float *mix;                     /* float mix buffer                          */
    int frames;                     /* its length                                */
    unsigned noise;                 /* state of the noise generator              */
} Mixer;

static float noise_next(Mixer *m)   /* white noise from -1 to 1 (xorshift) */
{
    m->noise ^= m->noise << 13;
    m->noise ^= m->noise >> 17;
    m->noise ^= m->noise << 5;
    return (float)(m->noise & 0xFFFF) / 32768.0f - 1.0f;
}

/*
 * [AI] Add one pitched note into the mix.
 * The envelope has a quick attack, a short decay to a sustain level, and a
 * short release after the note ends, so notes do not click.
 */
static void add_tone(Mixer *m, long start, long len, float freq, Voice voice, float vol)
{
    const float attack = 0.004f * MUSIC_RATE;
    const float release = 0.03f * MUSIC_RATE;
    float phase = 0.0f;
    long total = len + (long)release;

    for (long i = 0; i < total; i++) {
        long idx = start + i;
        if (idx < 0 || idx >= m->frames)
            break;

        float env;
        if ((float)i < attack)
            env = (float)i / attack;
        else
            env = 0.7f + 0.3f * expf(-(float)i / (0.08f * MUSIC_RATE));   /* decay to sustain */
        if (i >= len)
            env *= 1.0f - (float)(i - len) / release;                      /* release */

        phase += freq / (float)MUSIC_RATE;
        if (phase >= 1.0f)
            phase -= 1.0f;

        float v;
        if (voice == VOICE_SQUARE)
            v = (phase < 0.5f) ? 1.0f : -1.0f;
        else if (voice == VOICE_PULSE)
            v = (phase < 0.25f) ? 1.0f : -1.0f;
        else
            v = 4.0f * fabsf(phase - 0.5f) - 1.0f;                         /* triangle */
        m->mix[idx] += v * env * vol;
    }
}

static void add_kick(Mixer *m, long start, float vol)
{
    float phase = 0.0f;
    long len = (long)(0.18f * MUSIC_RATE);

    for (long i = 0; i < len && start + i < m->frames; i++) {
        float t = (float)i / (float)MUSIC_RATE;
        float freq = 45.0f + 110.0f * expf(-t * 28.0f);                    /* pitch drops fast */
        phase += freq / (float)MUSIC_RATE;
        m->mix[start + i] += sinf(2.0f * PI_F * phase) * expf(-t * 14.0f) * vol;
    }
}

static void add_snare(Mixer *m, long start, float vol)
{
    long len = (long)(0.16f * MUSIC_RATE);

    for (long i = 0; i < len && start + i < m->frames; i++) {
        float t = (float)i / (float)MUSIC_RATE;
        float body = sinf(2.0f * PI_F * 190.0f * t) * expf(-t * 30.0f) * 0.6f;
        float hiss = noise_next(m) * expf(-t * 22.0f);
        m->mix[start + i] += (body + hiss) * vol;
    }
}

static void add_hat(Mixer *m, long start, bool open, float vol)
{
    long len = (long)((open ? 0.20f : 0.05f) * MUSIC_RATE);
    float decay = open ? 18.0f : 90.0f;
    float prev = 0.0f;

    for (long i = 0; i < len && start + i < m->frames; i++) {
        float t = (float)i / (float)MUSIC_RATE;
        float n = noise_next(m);
        float high = n - prev;                      /* difference of noise = high-pass */
        prev = n;
        m->mix[start + i] += high * expf(-t * decay) * vol;
    }
}

/* Where (in samples) a step begins. */
static long step_start(const SongDef *s, int bar, int step)
{
    return (long)((double)(bar * STEPS_PER_BAR + step) * (double)MUSIC_RATE * 15.0 / (double)s->bpm + 0.5);
}

static void render_lead(const SongDef *s, Mixer *m)
{
    int total_steps = s->bars * STEPS_PER_BAR;

    for (int n = 0; n < total_steps; n++) {
        int bar = n / STEPS_PER_BAR, step = n % STEPS_PER_BAR;
        int idx = lead_index(lead_char(s, bar, step));
        if (idx < 0)
            continue;                               /* '-' or '.' : not an onset */

        /* The note lasts until the next character that is not a '-'. */
        int len_steps = 1;
        while (n + len_steps < total_steps) {
            int b2 = (n + len_steps) / STEPS_PER_BAR, s2 = (n + len_steps) % STEPS_PER_BAR;
            if (lead_char(s, b2, s2) != '-')
                break;
            len_steps++;
        }
        float freq = semitones_to_freq(220.0f, LEAD_SEMI[idx] + s->key);
        long start = step_start(s, bar, step);
        long len = step_start(s, bar, step + len_steps) - start;
        add_tone(m, start, len * 9 / 10, freq, VOICE_SQUARE, s->lead_volume);
    }
}

static void render_bass_and_arp(const SongDef *s, Mixer *m)
{
    const char *bass = BASS_PAT[s->drum_style];
    static const int minor_triad[4] = { 0, 3, 7, 12 };
    static const int major_triad[4] = { 0, 4, 7, 12 };

    for (int bar = 0; bar < s->bars; bar++) {
        const Chord *ch = chord_of_bar(s, bar);

        for (int step = 0; step < STEPS_PER_BAR; step++) {
            long start = step_start(s, bar, step);

            /* Bass: a triangle wave, two octaves below the chord root. */
            char b = bass[step];
            if (b != '.') {
                float ratio = (b == '5') ? 1.5f : (b == '8') ? 2.0f : 1.0f;
                float freq = semitones_to_freq(110.0f, ch->root + s->key) * ratio;
                add_tone(m, start, step_start(s, bar, step + 3) - start, freq, VOICE_TRIANGLE, 0.30f);
            }

            /* Arpeggio: the chord notes one after the other, very quiet. */
            const int *tones = ch->minor ? minor_triad : major_triad;
            float freq = semitones_to_freq(220.0f, ch->root + s->key + tones[step % 4]);
            add_tone(m, start, step_start(s, bar, step + 1) - start, freq, VOICE_PULSE, 0.05f);
        }
    }
}

static void render_drums(const SongDef *s, Mixer *m)
{
    const char *ks = DRUM_KS[s->drum_style];
    const char *hat = DRUM_HAT[s->drum_style];

    for (int bar = 0; bar < s->bars; bar++) {
        for (int step = 0; step < STEPS_PER_BAR; step++) {
            long start = step_start(s, bar, step);
            if (ks[step] == 'K')
                add_kick(m, start, 0.55f);
            else if (ks[step] == 'S')
                add_snare(m, start, 0.30f);
            if (hat[step] == 'h')
                add_hat(m, start, false, 0.14f);
            else if (hat[step] == 'H')
                add_hat(m, start, true, 0.12f);
        }
    }
}

short *music_render(const SongDef *song, int *frames)
{
    int total = (int)step_start(song, song->bars, 0);
    Mixer m;
    short *out;

    m.mix = calloc((size_t)total, sizeof *m.mix);
    out = malloc((size_t)total * sizeof *out);
    if (m.mix == NULL || out == NULL) {
        free(m.mix);
        free(out);
        return NULL;
    }
    m.frames = total;
    m.noise = 2463534242u;                  /* fixed seed: every render is identical */

    render_bass_and_arp(song, &m);
    render_lead(song, &m);
    render_drums(song, &m);

    for (int i = 0; i < total; i++) {       /* soft clipping keeps loud parts from distorting harshly */
        float v = tanhf(m.mix[i] * 1.3f) * 0.85f;
        out[i] = (short)(v * 32767.0f);
    }
    free(m.mix);
    *frames = total;
    return out;
}

/* ------------------------------------------------------------------------- */
/* Rhythm chart                                                              */
/* ------------------------------------------------------------------------- */

/*
 * Fill `out` (if not NULL) and return the number of notes. Rules:
 *   - every kick is a red DON, every snare is a blue KA            (all levels)
 *   - normal and hard: melody notes that start on an 8th-note step and do not
 *     collide with a drum note are added; a high note is KA, a low note DON.
 *   - the first bar has no notes: it is the count-in.
 */
static int build_chart(const SongDef *s, ChartNote *out)
{
    const char *ks = DRUM_KS[s->drum_style];
    int count = 0;

    for (int bar = 1; bar < s->bars; bar++) {
        for (int step = 0; step < STEPS_PER_BAR; step++) {
            int type = -1;

            if (ks[step] == 'K')
                type = NOTE_DON;
            else if (ks[step] == 'S')
                type = NOTE_KA;
            else if (s->difficulty >= 1 && step % 2 == 0) {
                int idx = lead_index(lead_char(s, bar, step));
                if (idx >= 0)
                    type = (idx >= 5) ? NOTE_KA : NOTE_DON;
            }
            if (type < 0)
                continue;
            if (out != NULL) {
                out[count].time = (float)((double)(bar * STEPS_PER_BAR + step) * 15.0 / (double)s->bpm);
                out[count].type = (unsigned char)type;
                out[count].judged = 0;
            }
            count++;
        }
    }
    return count;
}

ChartNote *music_chart(const SongDef *song, int *count)
{
    int n = build_chart(song, NULL);
    ChartNote *notes = malloc((size_t)(n > 0 ? n : 1) * sizeof *notes);

    if (notes == NULL)
        return NULL;
    build_chart(song, notes);
    *count = n;
    return notes;
}
