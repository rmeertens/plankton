/* SPDX-License-Identifier: MPL-2.0 */
/* The birds: the third world. Six birds are shot from a sling at a castle, over obstacles. A bird sounds as long as it
 * flies: a drone. Its angle is the note (steeper is higher), its speed the intensity (louder, brighter, a quicker pulse), its
 * volume is set beside those, its
 * height opens the tone, its place on the screen is its place in the stereo picture. Knocking into an obstacle lifts it a
 * fifth. A bird that is on fires again when it lands, so birds of different paths layer and drift against each other.
 * The UI writes song and `bctl`, the audio interrupt reads them and writes `birds`. */
#pragma once
#include "engine.h"

#define BIRD_R 6.0f
#define GROUND_Y 214.0f
#define BLOCK 11                         /* the castle's blocks, in pixels */
#define NCOLS 6
#define CASTLE_X 166
#define NLEVELS 4
#define NOBST 2
#define BIRD_X0 30.0f                    /* the sling */
#define BIRD_Y0 178.0f
#define TIME_MAX 8                       /* bird_time: how long a flight takes, 1 .. 8 (the path stays the same) */
#define RING_MAX 8                       /* bird_ring: how long a drone rings on after the landing, 1 .. 8 */

enum { BIRD_FLEW, BIRD_KNOCKED, BIRD_BROKE, BIRD_LANDED };     /* what a tick of flight did */

typedef struct {
    float x, y, vx, vy;
    uint8_t on, knocks, lift;            /* lift: the obstacles hit in this flight */
    uint16_t wait;                       /* ticks until a bird on repeat is shot again */
    uint32_t age;
} bird_t;

typedef struct { int16_t x0, y0, x1, y1; } obst_t;     /* a box; a balloon has x1 = 0 and y1 = its radius; all 0: none */

typedef struct {
    volatile uint32_t shoot[NBIRDS];     /* counts: each change shoots that bird */
} birds_ctl_t;

typedef struct {
    bird_t bird[NBIRDS];
    volatile float level[NBIRDS];        /* each drone's loudness now, 0..1.4 */
    volatile uint8_t height[NCOLS];      /* the castle: blocks left in each column */
    volatile uint32_t castle;            /* castles brought down: the level is this % NLEVELS */
    volatile uint32_t shot, broken, knocks;            /* counts */
    volatile uint8_t broke_col, broke_row;             /* the last block to go */
} birds_play_t;

extern birds_ctl_t bctl;
extern birds_play_t birds;
extern const obst_t OBST[NLEVELS][NOBST];

void birds_defaults(song_t *s);
int birds_ok(const song_t *s);
int32_t birds_note(const song_t *s, uint32_t b);
void birds_shoot(const song_t *s, uint32_t b, bird_t *f);
/* dt in seconds of flight; *col, *row: the block hit */
int birds_fly(bird_t *f, const volatile uint8_t *height, uint32_t level, float dt, uint32_t *col, uint32_t *row);

/* for the engine */
void birds_silence(void);
void birds_home(void);
void birds_tick(void);                   /* every FLY_TICK frames, while running in this world */
void birds_render(uint32_t n, int sounding, float *l, float *r, float *echo, float *verb);     /* adds to them */
