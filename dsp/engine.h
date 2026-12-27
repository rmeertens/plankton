/* SPDX-License-Identifier: MPL-2.0 */
/* The plankton engine, and its worlds. The arrows: four sprites walk a 5 x 5 grid of arrows on a sixteenth-note clock, and each cell they reach
 * plays its note on that sprite's instrument. The leaves: a launcher shoots fish at a tree, and each leaf a fish bounces
 * off plays its note, on the chosen instrument. The race (ArpegiRacer): a bird, a runner, a car, a boat and a mole each play the same chord
 * as an arpeggio, at a speed and on an instrument of their own. (The birds, the garden and the road have files of their own.) The UI writes `eng`, the audio interrupt reads it and writes `play`. */
#pragma once
#include <stddef.h>
#include <stdint.h>

#define GRID 5
#define NCELLS (GRID * GRID)             /* cell 0 is bottom left, 24 top right: low notes to high */
#define NSPRITES 4
#define NSCALES 6
#define BPM_MIN 60
#define BPM_MAX 180

#define NLEAVES 6                        /* 0 bottom left, 1 bottom right, up to 5 top right: low notes to high */
#define NFISH 8
#define ANGLES 72                        /* a leaf's angle and the launcher's, in steps of 5 degrees clockwise from up */
#define LEN_MAX 8                        /* a leaf's length, 1 .. 8: a longer leaf sounds lower */
#define AIM_MIN 1                        /* the launcher's angle, 5 .. 80 degrees */
#define AIM_MAX 16
#define PUSH_MAX 20                      /* the launcher's speed, 1 .. 20 */
#define WATER_Y 214.0f                   /* the water's surface, in the screen's pixels */
#define FISH_R 6.0f

#define NBIRDS 6                         /* (dsp/birds.h) */
#define NDRONES 6
#define NRACERS 5                        /* RACE_BIRD .. RACE_MOLE */
#define NINST 9                          /* the instruments: the sprites', then one made for each racer */
#define INST_SOFT NINST                  /* and one more: the garden's keys */
#define LOUD_MAX 10
#define NRSPEEDS 9
#define NPATS 5
#define RACE_KEYS 5                      /* keys in a chord */
#define RACE_OCT 3                       /* an arpeggio's octaves, 1 .. 3 */
#define RACE_PPQ 24u                     /* the race's clock: ticks a quarter note */
#define RACE_BAR (4u * RACE_PPQ)

#define NFLOWERS 4                       /* (dsp/garden.h) */
#define NKINDS 6
#define LILY_MAX 10
#define OPEN_MAX 8
#define PETALS_MIN 3
#define PETALS_MAX 8

enum { WORLD_ARROWS, WORLD_LEAVES, WORLD_BIRDS, WORLD_RACE, WORLD_GARDEN, WORLD_ROAD, NWORLDS };         /* (saved: a new one goes last) */
enum { RACE_BIRD, RACE_RUNNER, RACE_CAR, RACE_BOAT, RACE_MOLE };             /* from the top of the screen down */
enum { PAT_UP, PAT_DOWN, PAT_UPDOWN, PAT_SKIP, PAT_RANDOM };
enum { SPD_OFF, SPD_BAR, SPD_HALF, SPD_QUARTER, SPD_16TH, NSPEEDS };

typedef struct {
    uint8_t speed;                       /* into RACE_TICKS; 0 = off */
    uint8_t pat;                         /* PAT_* */
    uint8_t oct;                         /* 1 .. RACE_OCT */
    uint8_t sound;                       /* its instrument, 0 .. NINST - 1 */
    uint8_t loud;                        /* 0 .. LOUD_MAX */
} racer_t;

typedef struct {
    uint8_t size;                        /* 1 .. LILY_MAX: a step of the scale each, a bigger one sounds lower */
    uint8_t open;                        /* 0 closed .. OPEN_MAX */
    uint8_t petals;                      /* PETALS_MIN .. PETALS_MAX: the tones a bee gets out of it */
    uint8_t kind;                        /* KIND_*: its looks and its instrument */
} flower_t;

typedef struct {
    uint8_t arrow[NCELLS];               /* 0 = up, then clockwise in steps of 45 degrees */
    uint8_t speed[NSPRITES];             /* SPD_* */
    uint8_t bpm;
    uint8_t scale;
    int8_t octave;                       /* -1 .. +1 */
    /* (what a grid saved by the first version lacks starts here: SONG_V1) */
    uint8_t key;                         /* 0 = C .. 11 = B */
    uint8_t world;                       /* WORLD_* */
    uint8_t leaf_ang[NLEAVES], leaf_len[NLEAVES];
    uint8_t aim, push;                   /* the launcher's angle and speed */
    uint8_t rate;                        /* SPD_*: how often a fish is launched */
    uint8_t sound;                       /* the leaves' instrument, one of the sprites' */
    /* (what a save from before the race lacks starts here: SONG_V2) */
    uint8_t race_was[3][3];              /* the speeds, patterns and octaves of the runner, car and boat before `racer` */
    uint8_t race_tour;                   /* 1: four chords of the key, a bar each; 0: the chord on the keys */
    uint8_t race_n;                      /* keys in that chord: 1 = the scale's own chord on it, more = just those */
    uint8_t race_key[RACE_KEYS];         /* the keys, 0 = F3, lowest first */
    /* (and one from before the birds, here: a new world's fields go last, and app_init needs nothing more) */
    uint8_t bird_ang[NBIRDS], bird_push[NBIRDS];       /* angle AIM_MIN .. AIM_MAX up from flat, speed 1 .. PUSH_MAX */
    uint8_t bird_sound[NBIRDS];
    uint8_t bird_loop;                   /* a bit for each bird on repeat */
    uint8_t bird_time, bird_ring;
    racer_t racer[NRACERS];              /* (a save from before this has the first three racers in race_was) */
    flower_t flower[NFLOWERS];
    uint8_t bird_vol[NBIRDS];            /* each drone's volume, 0 .. LOUD_MAX */
    uint8_t frog_hit[64];                /* the road's loop, a sixteenth each: a bit for each of the first eight drums (dsp/frog.h) */
    int8_t frog_tune[8];                 /* each drum's, in semitones */
    uint8_t frog_loud[8];                /* 0 .. LOUD_MAX */
    uint8_t frog_bars;                   /* the loop's length: 0, 1, 2 = 1, 2, 4 bars */
    uint8_t frog_click;                  /* CLICK_* */
    uint8_t frog_kit, frog_swing;
    /* (a save from before the other eight drums ends here) */
    uint8_t frog_hit2[64];
    int8_t frog_tune2[8];
    uint8_t frog_loud2[8];
    /* (and here one from before the black keys' eleven) */
    uint8_t frog_hit3[64], frog_hit4[64];
    int8_t frog_tune3[11];
    uint8_t frog_loud3[11];
} song_t;
#define SONG_V1 offsetof(song_t, key)
#define SONG_V2 offsetof(song_t, race_was)

typedef struct {
    float x, y, vx, vy;
    uint8_t on;                          /* 0 none, 1 flying, 2 tired: it falls through the leaves */
    uint8_t bounces;
    uint8_t last, rest;                  /* the leaf it hit last, and the ticks until it can sound that one again */
    uint16_t age;                        /* in ticks */
} fish_t;

typedef struct { float x, y, ux, uy, len; } leaf_t;    /* the stem's end, the way the leaf points, its length */

typedef struct {
    volatile uint32_t running;
    volatile uint32_t home;              /* a count: each change sends the sprites to their start */
    volatile uint32_t preview;           /* a count << 8 | cell: each change plays that cell (leaf, flower; the race: note) */
    volatile uint32_t racer;             /* the racer that plays the race's preview */
} eng_ctl_t;

typedef struct {
    volatile uint8_t cur[NSPRITES], next[NSPRITES];   /* the cell each sprite left, and the one it swims to */
    volatile float frac[NSPRITES];                     /* how far between them, 0..1 */
    volatile uint32_t hits[NCELLS];                    /* notes played, per cell */
    volatile uint8_t hit_by[NCELLS];                   /* the sprite that played it last */
    volatile uint32_t notes;                           /* notes played in all */
    fish_t fish[NFISH];
    volatile uint32_t leaf_hits[NLEAVES];              /* notes played, per leaf */
    volatile uint32_t leaf_struck[NLEAVES];            /* of those, by a fish and not by a key */
    volatile uint32_t launched, splashes;              /* counts */
    volatile float splash_x;
    volatile float race_pos;                           /* the race's clock, in ticks */
    volatile uint32_t race_hits[NRACERS];              /* notes played, per racer */
    volatile uint8_t race_note[NRACERS];               /* the last one, MIDI */
} eng_play_t;

extern song_t song;
extern eng_ctl_t ctl;
extern eng_play_t play;
extern const uint8_t SPEED_STEPS[NSPEEDS];             /* sixteenths per cell */

void eng_init(void);
void eng_render(int32_t *lr, uint32_t n, uint32_t gain_q12);
void eng_silence(void);                                /* every voice and echo dropped */
void eng_defaults(song_t *s);
uint32_t eng_step(uint32_t cell, uint32_t dir);        /* the neighbour of a cell, over the edges to the other side */
int32_t eng_note(const song_t *s, uint32_t cell);      /* the MIDI note of a cell */
int32_t eng_degree(const song_t *s, int32_t base, uint32_t d);      /* the note d degrees of the scale above base (a C) */
void eng_ping(uint32_t s, int32_t note, float vel, float pan);      /* a note on a sprite's instrument; from the audio interrupt */
void eng_soft(uint32_t in, int32_t note, float vel, float pan);     /* a note on an instrument, on the quietest voice of all */
int32_t eng_snap(const song_t *s, int32_t note);       /* the note, or the first below it that the scale has */
uint32_t eng_loop_len(const song_t *s, uint32_t cell); /* how many cells the loop entered from a cell has */

/* the race. A racer's notes are worked out from their number alone, so the screen can show the way ahead */
extern const uint8_t RACE_TICKS[NRSPEEDS];             /* ticks a note */
extern const int8_t RACE_BASE[NRACERS];                /* each racer's register, in semitones */
uint32_t eng_race_chord(const song_t *s, uint32_t tick, int32_t *c);   /* RACE_KEYS notes at most; how many */
uint32_t eng_race_every(const song_t *s, uint32_t racer);              /* ticks a note; 0: it stands still, off or silent */
int32_t eng_race_note(const song_t *s, uint32_t racer, uint32_t i);    /* its note number i, MIDI */

/* the leaves. The flight is the same wherever it is worked out, so the screen can show it before the launch */
#define FLY_TICK 64u                                   /* frames */
int32_t eng_leaf_note(const song_t *s, uint32_t leaf);
void eng_leaf(const song_t *s, uint32_t leaf, leaf_t *l);
void eng_launch(const song_t *s, fish_t *f);
int eng_fly(fish_t *f, const leaf_t *l, float *hit);   /* a tick: the leaf it bounced off (*hit: how hard, 0..1), or -1 */
