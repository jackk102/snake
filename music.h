/*
 * music.h - songs made of code.
 *
 * A song is just a few numbers (tempo, key, chord progression, style).
 * music_render() turns it into audio samples (melody + bass + arpeggio + drums),
 * and the game uses the song's tempo as its beat.
 *
 * This module does not use Raylib, so it can be tested without a window.
 */
#ifndef MUSIC_H
#define MUSIC_H

#define MUSIC_RATE 22050            /* samples per second of the rendered audio */

typedef enum {
    SONG_MENU,                      /* quiet theme for the title screen          */
    SONG_DRIVE,                     /* the four songs a game can be played to:   */
    SONG_FESTIVAL,                  /* the snake moves and you press keys in     */
    SONG_MARKET,                    /* time with their beat                      */
    SONG_TURBO,
    SONG_BOSS,                      /* the Demon King's theme (not in the song menu) */
    SONG_BOSS2,                     /* the Demon Engineer's theme (not in the song menu) */
    SONG_BOSS3,                     /* the Demon Father's chase theme (not in the song menu) */
    SONG_COUNT
} SongId;

#define PLAY_SONG_FIRST SONG_DRIVE  /* the play songs are SONG_DRIVE .. SONG_TURBO */
#define PLAY_SONG_COUNT 4

typedef struct {
    const char *name;
    int bpm;                        /* beats per minute                          */
    int bars;                       /* length in bars (4 beats per bar)          */
    int key;                        /* transpose in semitones (0 = A minor)      */
    int progression;                /* which chord progression (0..2)            */
    int lead_style;                 /* 0 = calm melody, 1 = busy melody          */
    int drum_style;                 /* 1 = soft, 2 = normal, 3 = driving         */
    float lead_volume;
} SongDef;

const SongDef *music_song(int id);

/* Length of one full play of the song, in seconds. */
float music_length_sec(const SongDef *song);

/* Seconds per beat. */
float music_beat_sec(const SongDef *song);

/*
 * Render the song. Returns malloc'ed 16-bit mono samples (the caller frees
 * them) and stores the number of samples in *frames. Returns NULL on failure.
 */
short *music_render(const SongDef *song, int *frames);

#endif /* MUSIC_H */
