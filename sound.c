/*
 * sound.c - generates every sound with math. See sound.h.
 *
 * AI DISCLOSURE: written with the help of Claude (Anthropic). The synth()
 * function is the most AI-assisted part of this file.
 */
#include "sound.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"

#define SAMPLE_RATE 22050

typedef enum { WAVE_SQUARE, WAVE_SINE, WAVE_NOISE } WaveShape;

/*
 * [AI] Build a Sound from a list of notes.
 *   freqs      frequency of each note in Hz
 *   count      number of notes
 *   note_sec   length of each note in seconds
 *   shape      square (retro beep), sine (soft), or noise (crash)
 *   volume     0.0 .. 1.0
 *   slide      pitch change over one note (0.5 = rises by half, -0.5 = falls)
 * Each note fades out linearly, which avoids clicks and sounds "plucky".
 */
static Sound synth(const float *freqs, int count, float note_sec,
                   WaveShape shape, float volume, float slide)
{
    int per_note = (int)(note_sec * SAMPLE_RATE);
    int total = per_note * count;
    short *samples = malloc((size_t)total * sizeof *samples);
    Sound empty;

    memset(&empty, 0, sizeof empty);
    if (samples == NULL)
        return empty;

    float phase = 0.0f;
    for (int n = 0; n < count; n++) {
        for (int i = 0; i < per_note; i++) {
            float t = (float)i / (float)per_note;          /* 0 -> 1 inside the note */
            float envelope = 1.0f - t;
            float freq = freqs[n] * (1.0f + slide * t);
            float v;

            phase += freq / (float)SAMPLE_RATE;
            if (phase >= 1.0f)
                phase -= 1.0f;
            if (shape == WAVE_SQUARE)
                v = (phase < 0.5f) ? 1.0f : -1.0f;
            else if (shape == WAVE_SINE)
                v = sinf(6.2831853f * phase);
            else
                v = (float)rand() / (float)RAND_MAX * 2.0f - 1.0f;
            samples[n * per_note + i] = (short)(v * envelope * volume * 32767.0f);
        }
    }

    Wave wave;
    memset(&wave, 0, sizeof wave);
    wave.frameCount = (unsigned int)total;
    wave.sampleRate = SAMPLE_RATE;
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.data = samples;

    Sound sound = LoadSoundFromWave(wave);   /* raylib copies the data */
    free(samples);
    return sound;
}

void sfx_init(Sfx *s)
{
    memset(s, 0, sizeof *s);
    s->ready = IsAudioDeviceReady();
    if (!s->ready)
        return;

    static const float eat[]     = { 660, 880 };
    static const float special[] = { 880, 1175, 1568 };
    static const float speed[]   = { 400, 600, 800, 1000 };
    static const float shrink[]  = { 600, 400, 250 };
    static const float life[]    = { 523, 659, 784, 1047, 1319 };
    static const float bounce[]  = { 200 };
    static const float level[]   = { 523, 659, 784, 1047 };
    static const float die[]     = { 440, 330, 220, 110 };
    static const float win[]     = { 523, 659, 784, 1047, 784, 1047 };
    /* Background music: an 8-bit arpeggio in A minor, 16 notes, loops forever. */
    static const float song[]    = { 220.00f, 329.63f, 440.00f, 329.63f,
                                     261.63f, 392.00f, 523.25f, 392.00f,
                                     196.00f, 293.66f, 392.00f, 293.66f,
                                     246.94f, 369.99f, 493.88f, 369.99f };

    s->eat     = synth(eat,     2, 0.06f, WAVE_SQUARE, 0.35f,  0.0f);
    s->special = synth(special, 3, 0.06f, WAVE_SQUARE, 0.35f,  0.0f);
    s->speed   = synth(speed,   4, 0.04f, WAVE_SQUARE, 0.30f,  0.2f);
    s->shrink  = synth(shrink,  3, 0.06f, WAVE_SQUARE, 0.35f, -0.2f);
    s->life    = synth(life,    5, 0.07f, WAVE_SINE,   0.50f,  0.0f);
    s->bounce  = synth(bounce,  1, 0.18f, WAVE_NOISE,  0.45f,  0.0f);
    s->level   = synth(level,   4, 0.09f, WAVE_SQUARE, 0.35f,  0.0f);
    s->die     = synth(die,     4, 0.18f, WAVE_SQUARE, 0.40f, -0.3f);
    s->win     = synth(win,     6, 0.11f, WAVE_SINE,   0.55f,  0.0f);
    s->music   = synth(song,   16, 0.20f, WAVE_SQUARE, 0.10f,  0.0f);
}

/* Play the single most important sound for this step. */
void sfx_play_events(Sfx *s, unsigned events)
{
    if (!s->ready || s->muted || events == 0)
        return;

    if (events & EV_DIE)          PlaySound(s->die);
    else if (events & EV_WIN)     PlaySound(s->win);
    else if (events & EV_LEVEL)   PlaySound(s->level);
    else if (events & EV_BOUNCE)  PlaySound(s->bounce);
    else if (events & EV_SPEED)   PlaySound(s->speed);
    else if (events & EV_SHRINK)  PlaySound(s->shrink);
    else if (events & EV_LIFE)    PlaySound(s->life);
    else if (events & EV_SPECIAL) PlaySound(s->special);
    else if (events & EV_EAT)     PlaySound(s->eat);
}

void sfx_music_update(Sfx *s, bool playing)
{
    if (!s->ready || s->muted)
        return;
    if (playing && !IsSoundPlaying(s->music))
        PlaySound(s->music);
    else if (!playing && IsSoundPlaying(s->music))
        StopSound(s->music);
}

void sfx_toggle_mute(Sfx *s)
{
    if (!s->ready)
        return;
    s->muted = !s->muted;
    if (s->muted)
        StopSound(s->music);
}

void sfx_shutdown(Sfx *s)
{
    if (!s->ready)
        return;
    UnloadSound(s->eat);
    UnloadSound(s->special);
    UnloadSound(s->speed);
    UnloadSound(s->shrink);
    UnloadSound(s->life);
    UnloadSound(s->bounce);
    UnloadSound(s->level);
    UnloadSound(s->die);
    UnloadSound(s->win);
    UnloadSound(s->music);
    s->ready = false;
}
