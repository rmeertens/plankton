/* SPDX-License-Identifier: MPL-2.0 */
/* The road (Frogbeat): the sixth world, a drum machine. Each of the 27 keys is a drum, some of them of the
 * same kind, and a drum played is a car: it is put on the nearest sixteenth of a loop of 1, 2 or 4 bars, and comes by again
 * there every time round. The road has four lanes, a lane
 * for each beat of a bar from the bottom up. The frog crosses it in one bar, so a car sounds just as it passes the middle of
 * the lane the frog is in. With no cars, a metronome plays.
 * The UI writes song and `fctl`, the audio interrupt reads them and writes `frogs`. */
#pragma once
#include "engine.h"

#define NDRUMS 27                        /* eight in song.frog_hit, and on in frog_hit2 .. frog_hit4, as they came later */
#define ALL_DRUMS ((1u << NDRUMS) - 1u)
#define NKITS 9
#define FROG_RING 32u
#define FROG_STEPS 64u                   /* four bars of sixteenths */
#define FROG_SWING 2                     /* the odd sixteenths come 0 .. 2 ticks late; 2 = triplets */
#define FROG_TUNE 12                     /* semitones, up and down */
#define STEP_TICKS (RACE_PPQ / 4u)       /* the road keeps the race's clock */
#define NO_STEP 0xFFFFFFFFu

enum { DR_KICK, DR_SNARE, DR_CLAP, DR_HAT, DR_OPEN, DR_TOM, DR_BELL, DR_SHAKE, DR_RIM, DR_CLAVE, DR_CONGA, DR_FLOOR, DR_TAMB, DR_RIDE, DR_CRASH, DR_ZAP,
       DR_KICK2, DR_SNARE2, DR_SNAP, DR_HAT2, DR_TOM2, DR_SHAKE2, DR_BLOCK, DR_CONGA2, DR_KICK3, DR_HAT3, DR_SNARE3 };        /* (the black keys, from the left) */
enum { CLICK_AUTO, CLICK_ON, CLICK_OFF, NCLICKS };               /* auto: while the loop is empty */

typedef struct {
    volatile uint8_t drum[FROG_RING];         /* drums to play now, a ring */
    volatile uint32_t step[FROG_RING];        /* the sixteenth each was put on, not to be played a second time; or NO_STEP */
    volatile uint32_t w;                 /* how many so far */
} frog_ctl_t;

typedef struct {
    volatile float pos;                  /* the time, in ticks */
    volatile uint32_t hits[NDRUMS];      /* counts, per drum */
    volatile uint32_t clicks;
} frog_play_t;

extern frog_ctl_t fctl;
extern frog_play_t frogs;

void frog_defaults(song_t *s);
int frog_ok(const song_t *s);
uint32_t frog_at(const song_t *s, uint32_t step);      /* the drums on a sixteenth of the loop, a bit each */
void frog_put(song_t *s, uint32_t step, uint32_t bits);
int8_t *frog_tune_of(song_t *s, uint32_t d);
uint8_t *frog_loud_of(song_t *s, uint32_t d);
uint32_t frog_len(const song_t *s);                    /* the loop, in sixteenths */
int frog_empty(const song_t *s);
uint32_t frog_tick(const song_t *s, uint32_t step);    /* when a sixteenth comes, swing and all */
uint32_t frog_nearest(const song_t *s, float pos);     /* the sixteenth nearest to a time */

/* for the engine */
void frog_home(void);
void frog_silence(void);
void frog_keys(int here);                              /* the drums since the last call */
void frog_step(uint32_t tick);                         /* a tick begins */
void frog_render(uint32_t n, float *l, float *r, float *verb);
