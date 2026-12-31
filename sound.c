/*
 * sound.c - sound effects (synthesized) and music playback. See sound.h.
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
#define MUSIC_VOLUME 0.55f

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

    unsigned noise = 12345u;                /* private noise generator */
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
            if (shape == WAVE_SQUARE) {
                v = (phase < 0.5f) ? 1.0f : -1.0f;
            } else if (shape == WAVE_SINE) {
                v = sinf(6.2831853f * phase);
            } else {
                noise ^= noise << 13;
                noise ^= noise >> 17;
                noise ^= noise << 5;
                v = (float)(noise & 0xFFFF) / 32768.0f - 1.0f;
            }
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
    s->current = -1;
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
    static const float don[]     = { 180 };       /* deep drum: the center of the taiko */
    static const float ka[]      = { 900 };       /* sharp click: the rim               */
    static const float sword[]   = { 1568, 2093, 2637 };   /* metal "ting"                       */
    static const float warning[] = { 440, 660, 440, 660, 440, 660 };   /* alarm siren                */
    static const float roar[]    = { 70, 60, 50 };         /* the Demon King's growl             */
    static const float slash[]   = { 2400, 1800, 1200, 600 };   /* a fast whoosh down        */
    static const float key[]     = { 1200, 1800 };        /* a typing click                      */
    static const float glitch[]  = { 300, 1500, 200, 2000, 100 };   /* a digital glitch burst */
    static const float fanfare[] = { 392, 523, 659, 784, 659, 784, 1047 };   /* victory jingle */

    s->eat     = synth(eat,     2, 0.06f, WAVE_SQUARE, 0.35f,  0.0f);
    s->special = synth(special, 3, 0.06f, WAVE_SQUARE, 0.35f,  0.0f);
    s->speed   = synth(speed,   4, 0.04f, WAVE_SQUARE, 0.30f,  0.2f);
    s->shrink  = synth(shrink,  3, 0.06f, WAVE_SQUARE, 0.35f, -0.2f);
    s->life    = synth(life,    5, 0.07f, WAVE_SINE,   0.50f,  0.0f);
    s->bounce  = synth(bounce,  1, 0.18f, WAVE_NOISE,  0.45f,  0.0f);
    s->level   = synth(level,   4, 0.09f, WAVE_SQUARE, 0.35f,  0.0f);
    s->die     = synth(die,     4, 0.18f, WAVE_SQUARE, 0.40f, -0.3f);
    s->win     = synth(win,     6, 0.11f, WAVE_SINE,   0.55f,  0.0f);
    s->hit_don = synth(don,     1, 0.14f, WAVE_SINE,   0.90f, -0.45f);
    s->hit_ka  = synth(ka,      1, 0.07f, WAVE_NOISE,  0.45f,  0.0f);
    s->sword   = synth(sword,   3, 0.06f, WAVE_SINE,   0.55f,  0.0f);
    s->warning = synth(warning, 6, 0.22f, WAVE_SQUARE, 0.30f,  0.25f);
    s->roar    = synth(roar,    3, 0.30f, WAVE_NOISE,  0.55f, -0.3f);
    s->slash   = synth(slash,   4, 0.05f, WAVE_NOISE,  0.60f,  0.0f);
    s->key     = synth(key,     2, 0.04f, WAVE_SQUARE, 0.40f,  0.0f);
    s->glitch  = synth(glitch,  5, 0.06f, WAVE_NOISE,  0.55f,  0.0f);
    s->fanfare = synth(fanfare, 7, 0.14f, WAVE_SQUARE, 0.35f,  0.0f);
}

/* Play the single most important sound for this step. */
void sfx_play_events(Sfx *s, unsigned events)
{
    if (!s->ready || s->muted || events == 0)
        return;

    if (events & EV_DIE)          PlaySound(s->die);
    else if (events & EV_WIN)     PlaySound(s->win);
    else if (events & EV_SWORD)   PlaySound(s->sword);
    else if (events & EV_LETTER)  PlaySound(s->key);
    else if (events & EV_LEVEL)   PlaySound(s->level);
    else if (events & EV_BOUNCE)  PlaySound(s->bounce);
    else if (events & EV_SPEED)   PlaySound(s->speed);
    else if (events & EV_GHOST)   PlaySound(s->bounce);      /* reuse existing sounds for the new boosters */
    else if (events & EV_SLOW)    PlaySound(s->shrink);
    else if (events & EV_SHRINK)  PlaySound(s->shrink);
    else if (events & EV_LIFE)    PlaySound(s->life);
    else if (events & EV_SPECIAL) PlaySound(s->special);
    else if (events & EV_EAT)     PlaySound(s->eat);
}

void sfx_play_cue(Sfx *s, SfxCue cue)
{
    if (!s->ready || s->muted)
        return;
    if (cue == CUE_WARNING)         PlaySound(s->warning);
    else if (cue == CUE_ROAR)       PlaySound(s->roar);
    else if (cue == CUE_SWORD_FALL) PlaySound(s->sword);
    else if (cue == CUE_SLASH)      PlaySound(s->slash);
    else if (cue == CUE_FANFARE)    PlaySound(s->fanfare);
    else if (cue == CUE_GLITCH)     PlaySound(s->glitch);
    else if (cue == CUE_KEY)        PlaySound(s->key);
}

void sfx_play_hit(Sfx *s, bool perfect)
{
    if (!s->ready || s->muted)
        return;
    PlaySound(perfect ? s->hit_don : s->hit_ka);
}

/* ------------------------------------------------------------------------- */
/* Music                                                                     */
/* ------------------------------------------------------------------------- */

/* Render a song into a Sound the first time it is needed. */
static bool load_song(Sfx *s, int id)
{
    if (s->song_loaded[id])
        return true;

    const SongDef *def = music_song(id);
    int frames = 0;
    short *samples = (def != NULL) ? music_render(def, &frames) : NULL;
    if (samples == NULL)
        return false;

    Wave wave;
    memset(&wave, 0, sizeof wave);
    wave.frameCount = (unsigned int)frames;
    wave.sampleRate = MUSIC_RATE;
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.data = samples;
    s->songs[id] = LoadSoundFromWave(wave);
    free(samples);
    SetSoundVolume(s->songs[id], MUSIC_VOLUME);
    s->song_loaded[id] = true;
    return true;
}

void sfx_music_stop(Sfx *s)
{
    if (s->ready && s->current >= 0)
        StopSound(s->songs[s->current]);
    s->current = -1;
}

bool sfx_music_loop(Sfx *s, int song)
{
    if (!s->ready || s->muted)
        return false;

    if (song < 0) {                         /* silence wanted */
        sfx_music_stop(s);
        return false;
    }
    if (song != s->current) {               /* a different song: switch */
        sfx_music_stop(s);
        if (!load_song(s, song))
            return false;
        PlaySound(s->songs[song]);
        s->current = song;
        return true;
    }
    if (!IsSoundPlaying(s->songs[song])) {  /* the song ended: start it again */
        PlaySound(s->songs[song]);
        return true;
    }
    return false;
}

void sfx_music_once(Sfx *s, int song)
{
    sfx_music_stop(s);
    if (!s->ready || s->muted || song < 0 || !load_song(s, song))
        return;
    PlaySound(s->songs[song]);
    s->current = song;
}

void sfx_toggle_mute(Sfx *s)
{
    if (!s->ready)
        return;
    s->muted = !s->muted;
    if (s->muted)
        sfx_music_stop(s);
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
    UnloadSound(s->hit_don);
    UnloadSound(s->hit_ka);
    UnloadSound(s->sword);
    UnloadSound(s->warning);
    UnloadSound(s->roar);
    UnloadSound(s->slash);
    UnloadSound(s->fanfare);
    UnloadSound(s->key);
    UnloadSound(s->glitch);
    for (int i = 0; i < SONG_COUNT; i++)
        if (s->song_loaded[i])
            UnloadSound(s->songs[i]);
    s->ready = false;
}
