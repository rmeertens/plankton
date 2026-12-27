/* SPDX-License-Identifier: MPL-2.0 */
#include "frog.h"
#include "plat.h"
#include "fastmath.h"

#define SR 44100.0f

frog_ctl_t fctl;
frog_play_t frogs;

/* a drum: a tone that falls to its pitch, and noise through a filter */
enum { SINE, BELLS };                                  /* bells: two square waves, out of tune */
enum { LOW, BAND, HIGH };
typedef struct {
    float hz, fall, fall_s;                            /* the pitch, how many times higher it starts, how fast it falls */
    float tone, tone_s;                                /* level and decay (seconds) */
    float noise, noise_s, cut;                         /* the same, and the filter (Hz) */
    uint8_t wave, filter, claps;                       /* claps: bursts before the last one */
} drum_t;

static const drum_t KIT[NKITS][NDRUMS] = {
    {   /* studio */
        {50.0f, 3.2f, 0.028f, 1.19f, 0.170f, 0.22f, 0.008f, 3000.0f, SINE, LOW, 0},
        {185.0f, 1.5f, 0.015f, 0.38f, 0.075f, 0.62f, 0.095f, 2300.0f, SINE, BAND, 0},
        {0.0f, 1.0f, 0.010f, 0.00f, 0.010f, 1.52f, 0.075f, 1250.0f, SINE, BAND, 3},
        {0.0f, 1.0f, 0.010f, 0.00f, 0.010f, 0.22f, 0.022f, 6800.0f, SINE, HIGH, 0},
        {0.0f, 1.0f, 0.010f, 0.00f, 0.010f, 0.23f, 0.170f, 6200.0f, SINE, HIGH, 0},
        {105.0f, 1.7f, 0.060f, 0.75f, 0.190f, 0.10f, 0.020f, 1500.0f, SINE, LOW, 0},
        {560.0f, 1.0f, 0.010f, 0.26f, 0.110f, 0.00f, 0.010f, 2600.0f, BELLS, BAND, 0},
        {0.0f, 1.0f, 0.010f, 0.00f, 0.010f, 0.60f, 0.040f, 4800.0f, SINE, BAND, 0},
        {420.0f, 1.3f, 0.004f, 0.42f, 0.018f, 0.55f, 0.012f, 1700.0f, SINE, BAND, 0},
        {2350.0f, 1.0f, 0.010f, 0.34f, 0.030f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {235.0f, 1.25f, 0.018f, 0.62f, 0.130f, 0.12f, 0.006f, 1800.0f, SINE, BAND, 0},
        {74.0f, 1.6f, 0.070f, 0.85f, 0.280f, 0.10f, 0.020f, 1000.0f, SINE, LOW, 0},
        {5200.0f, 1.0f, 0.010f, 0.05f, 0.060f, 0.25f, 0.075f, 7000.0f, SINE, HIGH, 1},
        {1830.0f, 1.0f, 0.010f, 0.05f, 0.420f, 0.14f, 0.240f, 6500.0f, BELLS, HIGH, 0},
        {1210.0f, 1.0f, 0.010f, 0.02f, 0.300f, 0.36f, 0.620f, 4600.0f, BELLS, HIGH, 0},
        {310.0f, 9.0f, 0.045f, 0.36f, 0.110f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
    },
    {   /* electro: long and deep below, short and hissing above */
        {43.0f, 4.5f, 0.018f, 1.25f, 0.420f, 0.08f, 0.004f, 2500.0f, SINE, LOW, 0},
        {205.0f, 1.8f, 0.010f, 0.42f, 0.090f, 0.42f, 0.120f, 4200.0f, SINE, HIGH, 0},
        {0.0f, 1.0f, 0.010f, 0.00f, 0.010f, 1.52f, 0.130f, 1050.0f, SINE, BAND, 3},
        {0.0f, 1.0f, 0.010f, 0.00f, 0.010f, 0.24f, 0.013f, 7000.0f, SINE, HIGH, 0},
        {0.0f, 1.0f, 0.010f, 0.00f, 0.010f, 0.22f, 0.260f, 7000.0f, SINE, HIGH, 0},
        {92.0f, 2.4f, 0.090f, 0.80f, 0.260f, 0.0f, 0.010f, 1500.0f, SINE, LOW, 0},
        {540.0f, 1.0f, 0.010f, 0.29f, 0.190f, 0.00f, 0.010f, 2600.0f, BELLS, BAND, 0},
        {1750.0f, 1.0f, 0.010f, 0.34f, 0.022f, 0.14f, 0.010f, 5000.0f, SINE, BAND, 0},
        {1650.0f, 1.0f, 0.010f, 0.30f, 0.012f, 0.40f, 0.008f, 3200.0f, SINE, BAND, 0},
        {2500.0f, 1.0f, 0.010f, 0.34f, 0.026f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {310.0f, 1.15f, 0.020f, 0.60f, 0.110f, 0.00f, 0.010f, 1800.0f, SINE, BAND, 0},
        {62.0f, 2.2f, 0.110f, 0.90f, 0.380f, 0.00f, 0.010f, 1000.0f, SINE, LOW, 0},
        {6400.0f, 1.0f, 0.010f, 0.03f, 0.050f, 0.25f, 0.055f, 7200.0f, SINE, HIGH, 1},
        {2090.0f, 1.0f, 0.010f, 0.06f, 0.300f, 0.10f, 0.180f, 7000.0f, BELLS, HIGH, 0},
        {1470.0f, 1.0f, 0.010f, 0.03f, 0.400f, 0.34f, 0.800f, 5600.0f, BELLS, HIGH, 0},
        {120.0f, 26.0f, 0.060f, 0.34f, 0.180f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
    },
    {   /* jungle: skins, wood and seeds */
        {68.0f, 2.0f, 0.035f, 1.19f, 0.150f, 0.10f, 0.010f, 900.0f, SINE, LOW, 0},
        {330.0f, 1.35f, 0.012f, 0.62f, 0.085f, 0.24f, 0.012f, 2600.0f, SINE, BAND, 0},
        {860.0f, 1.15f, 0.006f, 0.52f, 0.032f, 0.20f, 0.006f, 2500.0f, SINE, BAND, 0},
        {0.0f, 1.0f, 0.010f, 0.0f, 0.010f, 0.50f, 0.018f, 5200.0f, SINE, BAND, 0},
        {0.0f, 1.0f, 0.010f, 0.0f, 0.010f, 0.55f, 0.120f, 3600.0f, SINE, BAND, 0},
        {165.0f, 1.45f, 0.040f, 0.78f, 0.170f, 0.10f, 0.010f, 1500.0f, SINE, LOW, 0},
        {1240.0f, 1.0f, 0.010f, 0.20f, 0.200f, 0.00f, 0.010f, 2600.0f, BELLS, BAND, 0},
        {520.0f, 0.62f, 0.050f, 0.55f, 0.075f, 0.05f, 0.010f, 2000.0f, SINE, BAND, 0},
        {690.0f, 1.2f, 0.004f, 0.50f, 0.022f, 0.20f, 0.006f, 2200.0f, SINE, BAND, 0},
        {1980.0f, 1.0f, 0.010f, 0.36f, 0.036f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {205.0f, 1.3f, 0.022f, 0.66f, 0.170f, 0.14f, 0.008f, 1500.0f, SINE, BAND, 0},
        {98.0f, 1.35f, 0.050f, 0.85f, 0.240f, 0.12f, 0.014f, 900.0f, SINE, LOW, 0},
        {4300.0f, 1.0f, 0.010f, 0.07f, 0.070f, 0.38f, 0.100f, 5600.0f, SINE, BAND, 2},
        {3100.0f, 1.0f, 0.010f, 0.32f, 0.480f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {105.0f, 1.0f, 0.010f, 0.34f, 0.700f, 1.00f, 0.500f, 700.0f, SINE, BAND, 0},
        {900.0f, 0.45f, 0.090f, 0.34f, 0.150f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
    },
};
static const drum_t CLICK = {1250.0f, 1.0f, 0.010f, 0.42f, 0.022f, 0.10f, 0.004f, 4000.0f, SINE, BAND, 0};
static const float PAN[NDRUMS + 1] = {0.5f, 0.5f, 0.58f, 0.34f, 0.36f, 0.62f, 0.70f, 0.28f,
                                      0.42f, 0.66f, 0.40f, 0.70f, 0.30f, 0.68f, 0.32f, 0.55f, 0.5f};

typedef struct {
    float inc, up, fall;                               /* turns a sample; the rest of the fall, and what is left of it a sample */
    float ph, ph2;
    float tone, tone_k, noise, noise_k, rest_k, burst;         /* levels, and what is left of them a sample; the claps' full level, and the last one's decay */
    float low, band, f;                                /* the filter */
    float gone, out;                                   /* the last sample, and what a new hit cut off: it fades, without a click */
    float gl, gr;
    uint32_t next;                                     /* samples to the next clap */
    uint8_t wave, filter, claps, on;
} hit_t;

static hit_t hit[NDRUMS + 1];                          /* one of each at a time, and the click */
static uint32_t seen_w, noise_seed = 0x1D872B41u;
static uint32_t skip[NDRUMS];

void frog_defaults(song_t *s)
{
    uint32_t i;
    for (i = 0; i < FROG_STEPS; i++)
        s->frog_hit[i] = s->frog_hit2[i] = 0;
    for (i = 0; i < NDRUMS; i++) {
        *frog_tune_of(s, i) = 0;
        *frog_loud_of(s, i) = 7;
    }
    s->frog_bars = 0;
    s->frog_click = CLICK_AUTO;
    s->frog_kit = 0;
    s->frog_swing = 0;
}

int frog_ok(const song_t *s)
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        if (s->frog_tune[i] < -FROG_TUNE || s->frog_tune[i] > FROG_TUNE || s->frog_loud[i] > LOUD_MAX ||
            s->frog_tune2[i] < -FROG_TUNE || s->frog_tune2[i] > FROG_TUNE || s->frog_loud2[i] > LOUD_MAX)
            return 0;
    return s->frog_bars <= 2u && s->frog_click < NCLICKS && s->frog_kit < NKITS && s->frog_swing <= FROG_SWING;
}

/* ------------------------------------------------------------------- loop --- */
uint32_t frog_at(const song_t *s, uint32_t step) { return s->frog_hit[step] | (uint32_t)s->frog_hit2[step] << 8; }

void frog_put(song_t *s, uint32_t step, uint32_t bits)
{
    s->frog_hit[step] = (uint8_t)bits;
    s->frog_hit2[step] = (uint8_t)(bits >> 8);
}

int8_t *frog_tune_of(song_t *s, uint32_t d) { return d < 8u ? &s->frog_tune[d] : &s->frog_tune2[d - 8u]; }

uint8_t *frog_loud_of(song_t *s, uint32_t d) { return d < 8u ? &s->frog_loud[d] : &s->frog_loud2[d - 8u]; }

uint32_t frog_len(const song_t *s) { return 16u << s->frog_bars; }

int frog_empty(const song_t *s)
{
    uint32_t i;
    for (i = 0; i < frog_len(s); i++)
        if (frog_at(s, i))
            return 0;
    return 1;
}

uint32_t frog_tick(const song_t *s, uint32_t step) { return step * STEP_TICKS + (step & 1u ? s->frog_swing : 0u); }

uint32_t frog_nearest(const song_t *s, float pos)
{
    uint32_t a = (uint32_t)pos / STEP_TICKS;
    float mid;
    if (a && (float)frog_tick(s, a) > pos)             /* (before a late one) */
        a--;
    mid = 0.5f * (float)(frog_tick(s, a) + frog_tick(s, a + 1u));
    return pos < mid ? a : a + 1u;
}

/* ------------------------------------------------------------------ sound --- */
static float left_of(float seconds) { return fm_expf(-1.0f / (seconds * SR)); }

static void strike(uint32_t v, const drum_t *d, float tune, float vel)
{
    hit_t *h = &hit[v];
    float k = fm_exp2f(tune / 12.0f), cut = fm_minf(d->cut * fm_sqrtf(k), 7200.0f);
    h->gone += h->out;
    h->inc = d->hz * k / SR;
    h->up = h->inc * (d->fall - 1.0f);
    h->fall = left_of(d->fall_s);
    h->ph = h->ph2 = 0.0f;
    h->tone = d->tone * vel;
    h->tone_k = left_of(d->tone_s);
    h->noise = h->burst = d->noise * vel;
    h->noise_k = left_of(d->claps ? 0.004f : d->noise_s);
    h->rest_k = left_of(d->noise_s);
    h->claps = d->claps;
    h->next = 440u;                                    /* 10 ms */
    h->low = h->band = 0.0f;
    h->f = 2.0f * fm_sin_turns(0.5f * cut / SR);
    h->wave = d->wave;
    h->filter = d->filter;
    h->gl = fm_cosf(PAN[v] * (FM_PI * 0.5f));
    h->gr = fm_sinf(PAN[v] * (FM_PI * 0.5f));
    h->on = 1;
}

static void drum(uint32_t d, float vel)
{
    float loud = (float)*frog_loud_of(&song, d) * (1.0f / 7.0f);
    frogs.hits[d]++;
    play.notes++;
    if (d == DR_HAT) {                                 /* the closed hat shuts the open one */
        hit[DR_OPEN].tone_k = hit[DR_OPEN].noise_k = left_of(0.006f);
    }
    strike(d, &KIT[song.frog_kit % NKITS][d], (float)*frog_tune_of(&song, d), vel * loud * loud);
}

void frog_silence(void)
{
    uint32_t i;
    for (i = 0; i <= NDRUMS; i++) {
        hit[i].on = 0;
        hit[i].tone = hit[i].noise = hit[i].out = hit[i].gone = 0.0f;
    }
}

void frog_render(uint32_t n, float *l, float *r, float *verb)
{
    uint32_t v, i;
    for (v = 0; v <= NDRUMS; v++) {
        hit_t *h = &hit[v];
        uint32_t seed = noise_seed;
        float o = 0.0f;
        if (!h->on)
            continue;
        for (i = 0; i < n; i++) {
            float in = 0.0f, high;
            if (h->wave == BELLS) {
                h->ph2 += h->inc * 1.483f;
                h->ph2 -= h->ph2 >= 1.0f ? 1.0f : 0.0f;
                in = ((h->ph < 0.5f ? 1.0f : -1.0f) + (h->ph2 < 0.5f ? 1.0f : -1.0f)) * h->tone;
            }
            if (h->noise > 1e-5f) {
                seed ^= seed << 13;
                seed ^= seed >> 17;
                seed ^= seed << 5;
                in += (float)(int32_t)seed * (1.0f / 2147483648.0f) * h->noise;
            }
            h->low += h->f * h->band;
            high = in - h->low - 0.8f * h->band;
            h->band += h->f * high;
            o = h->filter == LOW ? h->low : h->filter == BAND ? h->band : high;
            if (h->wave == SINE)
                o += fm_sin_turns(h->ph) * h->tone;
            h->ph += h->inc + h->up;
            h->ph -= h->ph >= 1.0f ? 1.0f : 0.0f;
            h->up *= h->fall;
            h->tone *= h->tone_k;
            h->noise *= h->noise_k;
            if (h->claps && !--h->next) {
                h->next = 440u;
                h->noise = h->burst;
                if (!--h->claps)
                    h->noise_k = h->rest_k;
            }
            o += h->gone;
            h->gone *= 0.96f;
            l[i] += o * h->gl;
            r[i] += o * h->gr;
            verb[i] += o * 0.10f;
        }
        noise_seed = seed;
        h->out = o;
        h->up = fm_flush(h->up);
        h->low = fm_flush(h->low);
        h->band = fm_flush(h->band);
        if (!h->claps && h->tone < 1e-4f && h->noise < 1e-4f && fm_fabsf(h->gone) < 1e-4f && fm_fabsf(o) < 1e-4f) {
            h->on = 0;
            h->tone = h->noise = h->out = h->gone = 0.0f;
        }
    }
}

/* ------------------------------------------------------------------ clock --- */
void frog_home(void)
{
    uint32_t i;
    for (i = 0; i < NDRUMS; i++)
        skip[i] = NO_STEP;
}

void frog_keys(int here)
{
    if (!here) {
        seen_w = fctl.w;
        return;
    }
    if (fctl.w - seen_w > 16u)
        seen_w = fctl.w - 16u;
    while (seen_w != fctl.w) {
        uint32_t i = seen_w++ & 15u, d = fctl.drum[i] % NDRUMS;
        if (fctl.step[i] != NO_STEP)
            skip[d] = fctl.step[i];
        drum(d, 1.0f);
    }
}

void frog_step(uint32_t tick)
{
    uint32_t s = tick / STEP_TICKS, d, bits;
    if (tick != frog_tick(&song, s))
        return;
    if (s % 4u == 0u && (song.frog_click == CLICK_ON || (song.frog_click == CLICK_AUTO && frog_empty(&song)))) {
        strike(NDRUMS, &CLICK, s % 16u ? 0.0f : 7.0f, s % 16u ? 0.75f : 1.0f);         /* the bar's first is higher */
        frogs.clicks++;
    }
    bits = frog_at(&song, s % frog_len(&song));
    for (d = 0; d < NDRUMS; d++)
        if (bits >> d & 1u && skip[d] != s)
            drum(d, s % 4u ? 0.85f : 1.0f);
}
