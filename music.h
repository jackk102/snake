/*
 * music.h - songs made of code.
 *
 * A song is just a few numbers (tempo, key, chord progression, style).
 * music_render() turns it into audio samples (melody + bass + arpeggio + drums),
 * and music_chart() turns the SAME data into a Taiko note chart. Because both
 * come from one source, the notes always match the music.
 *
 * This module does not use Raylib, so it can be tested without a window.
 */
#ifndef MUSIC_H
#define MUSIC_H

#define MUSIC_RATE 22050            /* samples per second of the rendered audio */

typedef enum {
    SONG_MENU,                      /* quiet theme for the title screen          */
    SONG_PLAY,                      /* background music while playing Snake      */
    SONG_TAIKO_EASY,                /* the three rhythm-mode songs               */
    SONG_TAIKO_NORMAL,
    SONG_TAIKO_HARD,
    SONG_COUNT
} SongId;

typedef struct {
    const char *name;
    int bpm;                        /* beats per minute                          */
    int bars;                       /* length in bars (4 beats per bar)          */
    int key;                        /* transpose in semitones (0 = A minor)      */
    int progression;                /* which chord progression (0..2)            */
    int lead_style;                 /* 0 = calm melody, 1 = busy melody          */
    int drum_style;                 /* 1 = soft, 2 = normal, 3 = driving         */
    int difficulty;                 /* Taiko chart: 0 easy, 1 normal, 2 hard     */
    float lead_volume;
} SongDef;

/* Notes of a rhythm chart. */
#define NOTE_DON 0                  /* red note: hit the center of the drum      */
#define NOTE_KA  1                  /* blue note: hit the rim of the drum        */

typedef struct {
    float time;                     /* seconds from the start of the song        */
    unsigned char type;             /* NOTE_DON or NOTE_KA                       */
    unsigned char judged;           /* set by the Taiko logic once it is hit/missed */
} ChartNote;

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

/*
 * Build the rhythm chart of a song. Returns a malloc'ed array (the caller
 * frees it) sorted by time and stores the number of notes in *count.
 */
ChartNote *music_chart(const SongDef *song, int *count);

#endif /* MUSIC_H */
