/* SPDX-License-Identifier: MPL-2.0 */
/* The garden (FlowerGrow): the fifth world. A pond from above, four water lilies on it, and bees made of notes. Each key plays a soft tone, and the tone
 * flies off as a bee. A bee lands on the beat: on an open flower it walks over the petals, and each gives a tone, the
 * flower's own notes by turns with the bee's; on a closed one it knocks once, softly, and goes on. A flower that is closed
 * on a bee keeps it asleep inside until it opens. How big a flower is, is its note, a bigger one lower; its kind is its instrument.
 * The UI writes song and `gctl`, the audio interrupt reads them and writes `garden`. */
#pragma once
#include "engine.h"

#define NBEES 8                          /* in the garden at once: one more, and the oldest flies off */
#define BEE_SLOTS 12                     /* (with those on their way out) */
#define BEE_STAY 16u                     /* flowers a bee visits before it flies off */
#define BEE_MARGIN 5u                    /* the sixteenths a flight takes at the least */
#define KEY_X(k) (10.0f + 8.46f * (float)(k))          /* where a key's bee comes up */

enum { BEE_NONE, BEE_FLY, BEE_ROAM, BEE_SIT, BEE_AWAY };       /* no bee; to a flower; about; on a flower; off and out */

enum { BEES_OF = 32, BEES_LAST = 64, BEES_ALL };               /* sent off: a key's (+ the key), the last one out, all */

typedef struct {
    uint8_t is;                          /* BEE_* */
    uint8_t key;                         /* the key it came from, 0 .. 26 */
    uint8_t flower;                      /* where it is going, or sits */
    uint8_t petal;                       /* petals it has walked over */
    uint8_t visits;
    uint32_t born;                       /* a count: the lowest is the oldest */
    uint32_t next;                       /* the sixteenth its next tone falls on, sitting */
    float x0, y0, t0, t1;                /* it left there then, and arrives at t1; times in sixteenths */
    float x1, y1;                        /* where to, unless that is a flower */
} bee_t;

typedef struct {
    volatile uint8_t key[16];            /* a ring: keys pressed, 0 .. 26, and bees sent off, BEES_* */
    volatile uint32_t w;                 /* how many so far */
} garden_ctl_t;

typedef struct {
    bee_t bee[BEE_SLOTS];
    volatile float now;                  /* the time, in sixteenths */
    volatile float size[NFLOWERS];       /* each flower's size as it has grown so far */
    volatile uint32_t tones[NFLOWERS];   /* counts, per flower */
    volatile uint8_t petal[NFLOWERS];    /* the petal that sounded last */
    volatile uint32_t knocks[NFLOWERS], visits;
    volatile uint32_t key_tones[27];            /* tones that were a key's bee's own note */
} garden_play_t;

extern garden_ctl_t gctl;
extern garden_play_t garden;

void garden_defaults(song_t *s);
int garden_ok(const song_t *s);
int32_t garden_note(const song_t *s, uint32_t f);                      /* a flower's own note */
int32_t garden_key_note(const song_t *s, uint32_t key);                /* a key's: the scale's note on it, or the one below */
int32_t garden_tone(const song_t *s, uint32_t f, uint32_t key, uint32_t petal);         /* a petal's, walked over by a key's bee */
void garden_head(uint32_t f, float *x, float *y);                      /* the middle of a flower, before the water rocks it */
float garden_bee_at(const bee_t *b, float now, float *x, float *y);    /* how much it is on its flower, 0 .. 1 */
uint32_t garden_bees(void);                                            /* in the garden, the ones leaving left out */

/* for the engine */
void garden_home(void);
void garden_ping(uint32_t f);                          /* a flower's own note, as it is picked or changed */
void garden_grow(uint32_t frames);
void garden_keys(float now, int here);                 /* the keys since the last call: tones, and bees, or bees sent off */
void garden_step(uint32_t step);                       /* a sixteenth begins */
