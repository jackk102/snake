/*
 * sound.h - sound effects and music playback.
 *
 * There are no audio files: sound effects are generated from simple waves,
 * and songs come from music.c. Everything is created in code, so the game
 * needs no assets and works the same on the desktop and in a web page.
 */
#ifndef SOUND_H
#define SOUND_H

#include <stdbool.h>

#include "music.h"
#include "raylib.h"

typedef struct {
    bool ready;                     /* false if no audio device exists: all calls do nothing */
    bool muted;
    Sound eat, special, speed, shrink, life, bounce, level, die, win;
    Sound hit_don, hit_ka;          /* sounds for on-beat key presses             */
    Sound sword, warning, roar;     /* hidden boss level                          */
    Sound key, glitch;              /* second boss: a typing click for a letter, a glitch burst */
    Sound slash, fanfare;           /* the kill animation: the finishing cut, the victory jingle */

    Sound songs[SONG_COUNT];        /* songs are rendered the first time they are needed */
    bool song_loaded[SONG_COUNT];
    int current;                    /* song that is playing now, or -1            */
} Sfx;

/* Build the sound effects. Call after InitAudioDevice(). */
void sfx_init(Sfx *s);

/* Play the most important sound for the EV_* flags returned by game_step(). */
void sfx_play_events(Sfx *s, unsigned events);

/* Sounds for the boss cutscene. */
typedef enum { CUE_WARNING, CUE_ROAR, CUE_SWORD_FALL, CUE_SLASH, CUE_FANFARE, CUE_GLITCH, CUE_KEY } SfxCue;
void sfx_play_cue(Sfx *s, SfxCue cue);

/* Little drum sound when a key press is on the beat (deeper = PERFECT, higher = GOOD). */
void sfx_play_hit(Sfx *s, bool perfect);

/*
 * Keep `song` looping (call every frame). Pass -1 for silence.
 * Returns true if the song (re)started during this call.
 */
bool sfx_music_loop(Sfx *s, int song);

/* Play a song once from the beginning. */
void sfx_music_once(Sfx *s, int song);

void sfx_music_stop(Sfx *s);

void sfx_toggle_mute(Sfx *s);
void sfx_shutdown(Sfx *s);

#endif /* SOUND_H */
