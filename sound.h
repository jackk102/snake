/*
 * sound.h - sound effects and background music.
 *
 * There are no audio files: every sound is generated in code from simple
 * waves (square / sine / noise), so the game needs no assets and works the
 * same on the desktop and in a web page.
 */
#ifndef SOUND_H
#define SOUND_H

#include <stdbool.h>

#include "raylib.h"

typedef struct {
    bool ready;      /* false if no audio device exists: all calls do nothing */
    bool muted;
    Sound eat, special, speed, shrink, life, bounce, level, die, win;
    Sound music;
} Sfx;

/* Build all sounds. Call after InitAudioDevice(). */
void sfx_init(Sfx *s);

/* Play the most important sound for the EV_* flags returned by game_step(). */
void sfx_play_events(Sfx *s, unsigned events);

/* Keep the background music looping while `playing` is true. */
void sfx_music_update(Sfx *s, bool playing);

void sfx_toggle_mute(Sfx *s);
void sfx_shutdown(Sfx *s);

#endif /* SOUND_H */
