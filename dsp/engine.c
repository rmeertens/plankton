/* SPDX-License-Identifier: MPL-2.0 */
#include "engine.h"
#include "birds.h"
#include "garden.h"
#include "frog.h"
#include "plat.h"
#include "fastmath.h"

#define SR 44100.0f
#define NV 4                                           /* voices per instrument */
#define ECHO_LEN 65536u                                /* mono frames, a power of two */

song_t song;
eng_ctl_t ctl;
eng_play_t play;
const uint8_t SPEED_STEPS[NSPEEDS] = {0, 16, 8, 4, 1};

static const uint8_t START[NSPRITES] = {0, 14, 6, 20};

/* a 25-cell circuit: until an arrow is turned, every sprite visits every cell */
static const uint8_t ARROWS[NCELLS] = {2, 2, 7, 2, 1, 4, 2, 0, 4, 6, 5, 6, 2, 2, 7, 3, 6, 6, 2, 1, 6, 3, 6, 6, 6};

static const uint8_t LEAF_ANG[NLEAVES] = {58, 12, 62, 13, 62, 16}, LEAF_LEN[NLEAVES] = {7, 5, 4, 5, 2, 3};

static const racer_t RACERS[NRACERS] = {                /* they all start standing still: the player sets them off, one by one */
    {0, PAT_RANDOM, 1, 7, 7},                          /* the bird: a flute */
    {0, PAT_UPDOWN, 2, 4, 7},                          /* the runner: a kalimba */
    {0, PAT_UP, 2, 5, 7},                              /* the car: a buzzing synth */
    {0, PAT_SKIP, 1, 6, 7},                            /* the boat: a bell */
    {0, PAT_UPDOWN, 1, 8, 7},                          /* the mole: a deep bass */
};

static const uint8_t SCALE[NSCALES + 1][8] = {             /* the degrees, then their count */
    {0, 2, 4, 7, 9, 0, 0, 5},                          /* major pentatonic */
    {0, 3, 5, 7, 10, 0, 0, 5},                         /* minor pentatonic */
    {0, 2, 3, 7, 8, 0, 0, 5},                          /* hirajoshi */
    {0, 2, 4, 6, 8, 10, 0, 6},                         /* whole tone */
    {0, 2, 4, 5, 7, 9, 11, 7},                         /* major */
    {0, 2, 3, 5, 7, 9, 10, 7},                         /* dorian */
    {0, 2, 3, 5, 7, 8, 10, 7},                         /* natural minor: the race's chords in minor pentatonic */
};
#define PARENT(scale) ((scale) == 0u ? 4u : (scale) == 1u ? NSCALES : (scale))      /* five notes are few for chords */

/* ------------------------------------------------------------------- grid --- */
void eng_defaults(song_t *s)
{
    uint32_t i;
    for (i = 0; i < NCELLS; i++)
        s->arrow[i] = ARROWS[i];
    for (i = 0; i < NSPRITES; i++)
        s->speed[i] = (uint8_t)(SPD_BAR + i);
    s->bpm = 100;
    s->scale = 0;
    s->octave = 0;
    s->key = 0;
    s->world = WORLD_ARROWS;
    for (i = 0; i < NLEAVES; i++) {
        s->leaf_ang[i] = LEAF_ANG[i];
        s->leaf_len[i] = LEAF_LEN[i];
    }
    s->aim = 6;
    s->push = 9;
    s->rate = SPD_BAR;
    s->sound = 2;
    for (i = 0; i < sizeof s->race_was; i++)
        s->race_was[i / 3u][i % 3u] = 0;
    for (i = 0; i < NRACERS; i++)
        s->racer[i] = RACERS[i];
    s->race_tour = 1;
    s->race_n = 1;
    for (i = 0; i < RACE_KEYS; i++)
        s->race_key[i] = 7;                            /* C4 */
    birds_defaults(s);
    garden_defaults(s);
    frog_defaults(s);
}

uint32_t eng_step(uint32_t cell, uint32_t dir)
{
    static const int8_t DX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, DY[8] = {1, 1, 0, -1, -1, -1, 0, 1};
    uint32_t x = (cell % GRID + GRID + (uint32_t)(int32_t)DX[dir & 7u]) % GRID;
    uint32_t y = (cell / GRID + GRID + (uint32_t)(int32_t)DY[dir & 7u]) % GRID;
    return y * GRID + x;
}

static int32_t key_shift(const song_t *s) { return s->key > 6u ? (int32_t)s->key - 12 : (int32_t)s->key; }

int32_t eng_note(const song_t *s, uint32_t cell)
{
    const uint8_t *sc = SCALE[s->scale % NSCALES];
    uint32_t n = sc[7];
    int32_t base = n == 5u ? 36 : 48;                  /* the five-note scales span five octaves, the others less */
    return base + key_shift(s) + 12 * (int32_t)(cell / n) + sc[cell % n] + 12 * s->octave;
}

int32_t eng_degree(const song_t *s, int32_t base, uint32_t d)
{
    const uint8_t *sc = SCALE[s->scale % NSCALES];
    uint32_t n = sc[7];
    return base + key_shift(s) + 12 * (int32_t)(d / n) + sc[d % n] + 12 * s->octave;
}

int32_t eng_snap(const song_t *s, int32_t note)
{
    const uint8_t *sc = SCALE[s->scale % NSCALES];
    int32_t pc = (note - s->key + 120) % 12;
    uint32_t d;
    for (d = sc[7] - 1u; d > 0u && sc[d] > pc; d--)
        ;
    return note - pc + sc[d];
}

/* each leaf two degrees above the one before; each step shorter, one degree up */
int32_t eng_leaf_note(const song_t *s, uint32_t leaf)
{
    const uint8_t *sc = SCALE[s->scale % NSCALES];
    uint32_t n = sc[7], d = 2u * leaf + (LEN_MAX - s->leaf_len[leaf]);
    return 48 + key_shift(s) + 12 * (int32_t)(d / n) + sc[d % n] + 12 * s->octave;
}

uint32_t eng_loop_len(const song_t *s, uint32_t cell)
{
    uint32_t i, c, n = 0;
    for (i = 0; i < NCELLS; i++)                       /* past any way in */
        cell = eng_step(cell, s->arrow[cell]);
    c = cell;
    do {
        c = eng_step(c, s->arrow[c]);
        n++;
    } while (c != cell && n < NCELLS);
    return n;
}

/* ------------------------------------------------------------------- race --- */
const uint8_t RACE_TICKS[NRSPEEDS] = {0, 48, 24, 16, 12, 8, 6, 4, 3};
const int8_t RACE_BASE[NRACERS] = {24, 0, -12, 12, -24};

/* a chord's lowest note is put in F3 .. E4, whichever octave its key is in: each racer has its own register */
uint32_t eng_race_chord(const song_t *s, uint32_t tick, int32_t *c)
{
    static const uint8_t TOUR[4] = {0, 5, 3, 4};       /* I vi IV V */
    const uint8_t *sc = SCALE[PARENT(s->scale % NSCALES)];
    uint32_t n = sc[7], i, d, count = s->race_n;
    int32_t low;
    if (!s->race_tour && count > 1u) {
        count = count > RACE_KEYS ? RACE_KEYS : count;
        for (i = 0; i < count; i++)
            c[i] = 53 + s->race_key[i];
    } else {
        if (s->race_tour)
            d = TOUR[tick / RACE_BAR % 4u] % n;
        else {                                         /* the key's degree, or the one below it */
            int32_t pc = (53 + s->race_key[0] - s->key + 12) % 12;
            for (d = n - 1u; d > 0u && sc[d] > pc; d--)
                ;
        }
        count = 4;
        for (i = 0; i < count; i++, d += 2u)
            c[i] = 60 + s->key + 12 * (int32_t)(d / n) + sc[d % n];
    }
    low = c[0];
    for (i = 0; i < count; i++)
        c[i] += 53 + (low - 53 + 120) % 12 - low;
    return count;
}

uint32_t eng_race_every(const song_t *s, uint32_t racer) { return s->racer[racer].loud ? RACE_TICKS[s->racer[racer].speed % NRSPEEDS] : 0u; }

int32_t eng_race_note(const song_t *s, uint32_t racer, uint32_t i)
{
    int32_t c[RACE_KEYS];
    uint32_t n = eng_race_chord(s, i * RACE_TICKS[s->racer[racer].speed % NRSPEEDS], c), all = n * s->racer[racer].oct, p, h;
    switch (s->racer[racer].pat) {
    case PAT_DOWN:
        p = all - 1u - i % all;
        break;
    case PAT_UPDOWN:
        p = all > 1u ? i % (2u * all - 2u) : 0u;
        p = p < all ? p : 2u * all - 2u - p;
        break;
    case PAT_SKIP:                                     /* two up, one back */
        p = (i / 2u + (i & 1u) * 2u) % all;
        break;
    case PAT_RANDOM:                                   /* the same each time round, so the way ahead can be seen */
        h = (i + 1u + racer * 977u) * 2654435761u;
        h ^= h >> 15;
        h *= 2246822519u;
        p = (h >> 13) % all;
        break;
    default:
        p = i % all;
        break;
    }
    return c[p % n] + 12 * (int32_t)(p / n) + RACE_BASE[racer] + 12 * s->octave;
}

/* ----------------------------------------------------------------- leaves --- */
#define TICK_S ((float)FLY_TICK / SR)
#define GRAVITY 150.0f                                 /* pixels a second, each second */
#define KEEP 0.90f                                     /* of the speed into a leaf, what comes back */
#define BOUNCE_MIN 62.0f                               /* a fish never lies down on a leaf */
#define TIRED 24u                                      /* bounces */

void eng_leaf(const song_t *s, uint32_t leaf, leaf_t *l)
{
    float turn = (float)s->leaf_ang[leaf] / ANGLES;
    l->ux = fm_sin_turns(turn);
    l->uy = -fm_sin_turns(turn + 0.25f);
    l->x = leaf & 1u ? 159.0f : 149.0f;
    l->y = 180.0f - 52.0f * (float)(leaf / 2u);
    l->len = 22.0f + 6.0f * (float)s->leaf_len[leaf];
}

void eng_launch(const song_t *s, fish_t *f)
{
    float turn = (float)s->aim / ANGLES, ux = fm_sin_turns(turn), uy = -fm_sin_turns(turn + 0.25f);
    float v = 90.0f + 11.0f * (float)s->push;
    f->x = 26.0f + 44.0f * ux;
    f->y = 218.0f + 44.0f * uy;
    f->vx = v * ux;
    f->vy = v * uy;
    f->bounces = 0;
    f->last = 255;
    f->rest = 0;
    f->age = 0;
    f->on = 1;
}

int eng_fly(fish_t *f, const leaf_t *l, float *hit)
{
    uint32_t i;
    int got = -1;
    f->vy += GRAVITY * TICK_S;
    f->x += f->vx * TICK_S;
    f->y += f->vy * TICK_S;
    if (f->rest)
        f->rest--;
    if (++f->age > 8000u)                              /* 11.6 s */
        f->on = 2;
    for (i = 0; i < NLEAVES && f->on == 1u; i++, l++) {
        float px = f->x - l->x, py = f->y - l->y, a = fm_clampf(px * l->ux + py * l->uy, 0.0f, l->len), d2, d, nx, ny, vn, up;
        px -= a * l->ux;                               /* from the leaf's nearest point to the fish */
        py -= a * l->uy;
        d2 = px * px + py * py;
        if (d2 >= FISH_R * FISH_R || d2 < 1e-6f)
            continue;
        d = fm_sqrtf(d2);
        nx = px / d;
        ny = py / d;
        f->x += nx * (FISH_R - d);
        f->y += ny * (FISH_R - d);
        vn = f->vx * nx + f->vy * ny;
        if (vn >= 0.0f)                                /* on its way out already */
            continue;
        up = fm_maxf(-vn * KEEP, BOUNCE_MIN);
        f->vx += (up - vn) * nx;
        f->vy += (up - vn) * ny;
        if (++f->bounces >= TIRED)
            f->on = 2;
        if (f->last != i || !f->rest) {
            *hit = fm_clampf(-vn / 260.0f, 0.0f, 1.0f);
            got = (int)i;
        }
        f->last = (uint8_t)i;
        f->rest = 40;                                  /* 58 ms */
    }
    if (f->y > WATER_Y + 4.0f || f->x < -12.0f || f->x > 252.0f)
        f->on = 0;
    return got;
}

/* ----------------------------------------------------------------- voices --- */
typedef struct {
    float inc, ph, mph;                                /* the note, in turns a sample; carrier and modulator phase */
    float env, idx;                                    /* level and brightness */
    float peak;                                        /* the attack's goal; 0 once it has turned to decay */
    float gl, gr;
    uint8_t in;                                        /* its instrument */
} voice_t;

/* an instrument: a sine carrier, a sine modulator `ratio` above it, two decays */
typedef struct {
    float ratio, index, level;
    float atk, dec, idec;                              /* per-sample coefficients, from times in seconds at init */
    float echo, verb;
} inst_t;

static const struct { float ratio, index, level, atk, dec, idec, echo, verb; } INST[NINST + 1] = {
    {2.002f, 0.9f, 0.19f, 0.160f, 2.20f, 1.20f, 0.10f, 0.50f},    /* whale: a slow, warm swell */
    {3.0f, 1.3f, 0.29f, 0.004f, 1.50f, 0.28f, 0.25f, 0.40f},      /* jellyfish: a soft electric piano */
    {4.0f, 0.9f, 0.34f, 0.002f, 0.50f, 0.05f, 0.35f, 0.30f},      /* turtle: a marimba */
    {2.0f, 1.8f, 0.22f, 0.001f, 0.20f, 0.07f, 0.45f, 0.35f},      /* shrimp: a glass pluck */
    {4.0f, 1.1f, 0.27f, 0.001f, 0.32f, 0.06f, 0.18f, 0.22f},      /* runner: wooden steps, a kalimba */
    {1.0f, 2.6f, 0.27f, 0.002f, 0.24f, 0.13f, 0.12f, 0.06f},      /* car: a buzzing synth bass */
    {3.5f, 0.8f, 0.17f, 0.006f, 1.90f, 0.60f, 0.30f, 0.55f},      /* boat: a ship's bell */
    {1.0f, 0.35f, 0.24f, 0.018f, 0.30f, 0.20f, 0.30f, 0.45f},     /* bird: a flute */
    {1.0f, 1.5f, 0.36f, 0.003f, 0.75f, 0.16f, 0.04f, 0.10f},      /* mole: a deep bass */
    {2.0f, 0.22f, 0.24f, 0.040f, 0.85f, 0.50f, 0.20f, 0.60f},     /* the garden's keys: a breath of a tone */
};
static inst_t inst[NINST + 1];
static voice_t voice[NSPRITES * NV];                   /* the arrows: NV for each sprite; the leaves: all for one;
                                                        * the race: RACE_NV for each racer */
#define RACE_NV (NSPRITES * NV / NRACERS)
static uint8_t turn[NSPRITES], leaf_turn, race_turn[NRACERS];

static float decay_coef(float seconds) { return 1.0f - fm_expf(-1.0f / (seconds * SR)); }

static void sound(voice_t *v, uint32_t s, int32_t note, float vel, float pan)      /* pan 0..1 */
{
    float hi = fm_clampf((float)(note - 60) / 36.0f, -1.0f, 1.0f);
    v->in = (uint8_t)s;
    v->inc = 440.0f * fm_exp2f((float)(note - 69) / 12.0f) / SR;
    if (v->env < 1e-4f)
        v->ph = v->mph = 0.0f;                         /* (a voice still sounding keeps its phase: no click) */
    v->peak = vel * inst[s].level * (1.0f - 0.35f * hi);       /* high notes softer and purer */
    v->idx = inst[s].index * (hi > 0.0f ? 1.0f - 0.75f * hi : 1.0f);
    v->gl = fm_cosf(pan * (FM_PI * 0.5f));
    v->gr = fm_sinf(pan * (FM_PI * 0.5f));
    play.notes++;
}

void eng_ping(uint32_t s, int32_t note, float vel, float pan)
{
    sound(&voice[s * NV + turn[s]], s, note, vel, pan);
    turn[s] = (uint8_t)((turn[s] + 1u) % NV);
}

void eng_soft(uint32_t in, int32_t note, float vel, float pan)
{
    uint32_t k, best = 0;
    for (k = 1; k < NSPRITES * NV; k++)
        if (voice[k].env + voice[k].peak < voice[best].env + voice[best].peak)
            best = k;
    sound(&voice[best], in, note, vel, pan);
}

static void trigger(uint32_t s, uint32_t cell, float vel)
{
    sound(&voice[s * NV + turn[s]], s, eng_note(&song, cell), vel, 0.5f + 0.13f * ((float)(cell % GRID) - 2.0f));
    turn[s] = (uint8_t)((turn[s] + 1u) % NV);          /* (the column is the place in the stereo picture) */
    play.hits[cell]++;
    play.hit_by[cell] = (uint8_t)s;
}

static void leaf_sound(uint32_t leaf, float vel, float x)
{
    sound(&voice[leaf_turn], song.sound % NSPRITES, eng_leaf_note(&song, leaf), vel, fm_clampf(0.1f + x / 300.0f, 0.1f, 0.9f));
    leaf_turn = (uint8_t)((leaf_turn + 1u) % (NSPRITES * NV));
    play.leaf_hits[leaf]++;
}

static void race_sound(uint32_t r, int32_t note, float vel)
{
    static const float PAN[NRACERS] = {0.62f, 0.28f, 0.5f, 0.74f, 0.44f};
    float loud = (float)song.racer[r].loud * (1.0f / 7.0f);          /* 7: as the instruments were balanced; 10: 6 dB more */
    sound(&voice[r * RACE_NV + race_turn[r]], song.racer[r].sound % NINST, note, vel * loud * loud, PAN[r]);
    race_turn[r] = (uint8_t)((race_turn[r] + 1u) % RACE_NV);
    play.race_note[r] = (uint8_t)note;
    play.race_hits[r]++;
}

/* ---------------------------------------------------------------- effects --- */
static int16_t echo_buf[ECHO_LEN] PLAT_POOL;
static uint32_t echo_w;
static float echo_lp;

/* a four-line feedback delay network: the water */
#define FDN_MAX 3072u
static const uint16_t FDN_LEN[4] = {1777, 2137, 2557, 3061};
static float fdn[4][FDN_MAX] PLAT_POOL;
static uint32_t fdn_i[4];
static float fdn_lp[4];

void eng_silence(void)
{
    uint32_t i, k;
    for (i = 0; i < NSPRITES * NV; i++)
        voice[i].env = voice[i].peak = 0.0f;
    for (i = 0; i < ECHO_LEN; i++)
        echo_buf[i] = 0;
    for (i = 0; i < 4u; i++) {
        fdn_lp[i] = 0.0f;
        for (k = 0; k < FDN_MAX; k++)
            fdn[i][k] = 0.0f;
    }
    echo_lp = 0.0f;
    birds_silence();
    frog_silence();
}

/* ------------------------------------------------------------------ clock --- */
static uint32_t step;                                  /* sixteenths since the start; in the race and on the road, ticks */
static float step_pos;                                 /* samples into this one */
static uint32_t seen_home, seen_preview, seen_world;
static uint32_t fly_left;                              /* frames until the fishes' next tick */
static leaf_t leaf[NLEAVES];
static uint8_t fresh;                                  /* the first step plays the cells the sprites sit on */

static void go_home(void)
{
    uint32_t s;
    step = 0;
    step_pos = 0.0f;
    fresh = 1;
    fly_left = 0;
    for (s = 0; s < NFISH; s++)
        play.fish[s].on = 0;
    birds_home();
    garden_home();
    frog_home();
    for (s = 0; s < NSPRITES; s++) {
        play.cur[s] = START[s];
        play.next[s] = (uint8_t)eng_step(START[s], song.arrow[START[s]]);
        play.frac[s] = 0.0f;
    }
}

/* a sixteenth begins: the sprites whose turn it is arrive, sound, and leave the way the arrow points */
static void on_step(void)
{
    uint32_t s;
    if (song.world == WORLD_RACE) {
        fresh = 0;
        for (s = 0; s < NRACERS; s++) {
            uint32_t every = eng_race_every(&song, s);
            if (every && step % every == 0u)
                race_sound(s, eng_race_note(&song, s, step / every), step % RACE_PPQ ? 0.72f : 1.0f);
        }
        return;
    }
    if (song.world == WORLD_LEAVES) {
        uint32_t every = SPEED_STEPS[song.rate % NSPEEDS], i;
        fresh = 0;
        if (!every || step % every)
            return;
        for (i = 0; i < NFISH; i++)                    /* (with all of them in the air, it waits for the next turn) */
            if (!play.fish[i].on) {
                eng_launch(&song, &play.fish[i]);
                play.launched++;
                break;
            }
        return;
    }
    if (song.world == WORLD_BIRDS) {                   /* (they keep their own time) */
        fresh = 0;
        return;
    }
    if (song.world == WORLD_GARDEN) {
        fresh = 0;
        garden_step(step);
        return;
    }
    if (song.world == WORLD_ROAD) {
        fresh = 0;
        frog_step(step);
        return;
    }
    for (s = 0; s < NSPRITES; s++) {
        uint32_t every = SPEED_STEPS[song.speed[s] % NSPEEDS], at;
        if (!every || step % every)
            continue;
        at = fresh ? play.cur[s] : play.next[s];
        play.cur[s] = (uint8_t)at;
        play.next[s] = (uint8_t)eng_step(at, song.arrow[at]);
        trigger(s, at, step % 4u ? 0.8f : 1.0f);
    }
    fresh = 0;
}

static void fly(void)
{
    uint32_t i;
    for (i = 0; i < NFISH; i++) {
        fish_t *f = &play.fish[i];
        float hit = 0.0f;
        int l;
        if (!f->on)
            continue;
        l = eng_fly(f, leaf, &hit);
        if (l >= 0) {
            leaf_sound((uint32_t)l, 0.35f + 0.65f * hit, f->x);
            play.leaf_struck[l]++;
        }
        if (!f->on && f->y > WATER_Y) {
            play.splash_x = f->x;
            play.splashes++;
        }
    }
}

void eng_init(void)
{
    uint32_t i;
    for (i = 0; i <= NINST; i++) {
        inst[i].ratio = INST[i].ratio;
        inst[i].index = INST[i].index / FM_TWO_PI;     /* radians to turns */
        inst[i].level = INST[i].level;
        inst[i].atk = decay_coef(INST[i].atk);
        inst[i].dec = decay_coef(INST[i].dec);
        inst[i].idec = decay_coef(INST[i].idec);
        inst[i].echo = INST[i].echo;
        inst[i].verb = INST[i].verb;
    }
    eng_silence();
    go_home();
}

/* ----------------------------------------------------------------- render --- */
#define BLK 64u                                        /* the notes land on the sample; the mix is made in these */
static float mix_l[BLK], mix_r[BLK], send_e[BLK], send_v[BLK];

static void render_voices(uint32_t n)
{
    uint32_t k, i;
    for (i = 0; i < n; i++)
        mix_l[i] = mix_r[i] = send_e[i] = send_v[i] = 0.0f;
    for (k = 0; k < NSPRITES * NV; k++) {
        voice_t *v = &voice[k];
        const inst_t *in = &inst[v->in];
        float ph = v->ph, mph = v->mph, env = v->env, idx = v->idx, peak = v->peak;
        const float inc = v->inc, minc = v->inc * in->ratio;
        if (peak == 0.0f && env < 1e-4f) {
            v->env = 0.0f;
            continue;
        }
        for (i = 0; i < n; i++) {
            float o;
            if (peak > 0.0f) {
                env += (peak * 1.05f - env) * in->atk;
                if (env >= peak)
                    peak = 0.0f;
            } else {
                env -= env * in->dec;
            }
            idx -= idx * in->idec;
            ph += inc;
            if (ph >= 1.0f)
                ph -= 1.0f;
            mph += minc;
            mph -= fm_floorf(mph);
            o = fm_sin_turns(ph + idx * fm_sin_turns(mph)) * env;
            mix_l[i] += o * v->gl;
            mix_r[i] += o * v->gr;
            send_e[i] += o * in->echo;
            send_v[i] += o * in->verb;
        }
        v->ph = ph;
        v->mph = mph;
        v->env = env;
        v->idx = idx;
        v->peak = peak;
    }
}

static float gain_now;

static void effects(int32_t *lr, uint32_t n, uint32_t tap, float gain)
{
    uint32_t i, k;
    for (i = 0; i < n; i++) {
        float e1 = (float)echo_buf[(echo_w - tap) & (ECHO_LEN - 1u)] * (1.0f / 16384.0f);
        float e2 = (float)echo_buf[(echo_w - 2u * tap) & (ECHO_LEN - 1u)] * (1.0f / 16384.0f);
        float in, a[4], half, l, r;
        echo_lp += (send_e[i] + 0.42f * e2 - echo_lp) * 0.35f;       /* each echo darker than the last */
        echo_buf[echo_w & (ECHO_LEN - 1u)] = (int16_t)(fm_clampf(echo_lp, -1.99f, 1.99f) * 16384.0f);
        echo_w++;
        in = (send_v[i] + 0.25f * e1) * 0.35f;
        for (k = 0; k < 4u; k++) {
            fdn_lp[k] += (fdn[k][fdn_i[k]] - fdn_lp[k]) * 0.42f;
            a[k] = fdn_lp[k] * 0.86f;
        }
        half = (a[0] + a[1] + a[2] + a[3]) * 0.5f;                   /* Householder: energy kept, lines mixed */
        for (k = 0; k < 4u; k++) {
            fdn[k][fdn_i[k]] = in + a[k] - half;
            if (++fdn_i[k] >= FDN_LEN[k])
                fdn_i[k] = 0;
        }
        l = mix_l[i] + 0.75f * e1 + a[0] - a[2];
        r = mix_r[i] + 0.75f * e2 + a[1] - a[3];
        gain_now += (gain - gain_now) * 0.004f;
        lr[2u * i] = (int32_t)(fm_tanhf(l * 0.9f) * gain_now);
        lr[2u * i + 1u] = (int32_t)(fm_tanhf(r * 0.9f) * gain_now);
    }
    echo_lp = fm_flush(echo_lp);
    for (k = 0; k < 4u; k++)
        fdn_lp[k] = fm_flush(fdn_lp[k]);
}

void eng_render(int32_t *lr, uint32_t n, uint32_t gain_q12)
{
    float bpm = (float)(song.bpm < BPM_MIN ? BPM_MIN : song.bpm), len = SR * 15.0f / bpm;   /* a sixteenth */
    float gain = (float)gain_q12 * (8300000.0f / 4096.0f);
    uint32_t tap = (uint32_t)(len * 3.0f), s;          /* a dotted eighth, or an eighth when that is too long */
    if (2u * tap >= ECHO_LEN)
        tap = (uint32_t)(len * 2.0f);
    if (ctl.home != seen_home) {
        seen_home = ctl.home;
        go_home();
    }
    if (ctl.preview != seen_preview) {
        seen_preview = ctl.preview;
        if (song.world == WORLD_RACE)                  /* (a MIDI note, by the picked racer) */
            race_sound(ctl.racer % NRACERS, (int32_t)(seen_preview & 0x7Fu), 0.8f);
        else if (song.world == WORLD_LEAVES)
            leaf_sound((seen_preview & 0xFFu) % NLEAVES, 0.8f, 150.0f);
        else if (song.world == WORLD_ARROWS)
            trigger(2, (seen_preview & 0xFFu) % NCELLS, 0.9f);
        else if (song.world == WORLD_GARDEN)
            garden_ping((seen_preview & 0xFFu) % NFLOWERS);
    }
    if (song.world != seen_world) {                    /* into the other world: from its start */
        seen_world = song.world;
        go_home();
    }
    if (song.world == WORLD_RACE || song.world == WORLD_ROAD)
        len /= (float)(RACE_PPQ / 4u);
    garden_keys((float)step + fm_clampf(step_pos / len, 0.0f, 1.0f), song.world == WORLD_GARDEN);
    if (song.world == WORLD_GARDEN)
        garden_grow(n);
    frog_keys(song.world == WORLD_ROAD);
    if (song.world == WORLD_LEAVES)
        for (s = 0; s < NLEAVES; s++)
            eng_leaf(&song, s, &leaf[s]);
    while (n) {
        uint32_t m = n < BLK ? n : BLK;
        if (ctl.running) {
            uint32_t left;
            if (fresh)
                on_step();
            if (step_pos >= len) {
                step_pos -= len;
                if (step_pos >= len)                   /* (the tempo jumped up) */
                    step_pos = 0.0f;
                step++;
                on_step();
            }
            left = (uint32_t)(len - step_pos) + 1u;
            if (m > left)
                m = left;
            if (song.world != WORLD_ARROWS) {          /* (stopped, the fish and the birds hang still) */
                if (!fly_left) {
                    if (song.world == WORLD_BIRDS)
                        birds_tick();
                    else
                        fly();
                    fly_left = FLY_TICK;
                }
                if (m > fly_left)
                    m = fly_left;
                fly_left -= m;
            }
            step_pos += (float)m;
        }
        render_voices(m);
        birds_render(m, ctl.running && song.world == WORLD_BIRDS, mix_l, mix_r, send_e, send_v);
        frog_render(m, mix_l, mix_r, send_v);
        effects(lr, m, tap, gain);
        lr += 2u * m;
        n -= m;
    }
    if (song.world == WORLD_RACE) {
        play.race_pos = (float)step + fm_clampf(step_pos / len, 0.0f, 1.0f);
        return;
    }
    if (song.world == WORLD_ROAD) {
        frogs.pos = (float)step + fm_clampf(step_pos / len, 0.0f, 1.0f);
        return;
    }
    if (song.world == WORLD_GARDEN) {
        garden.now = (float)step + fm_clampf(step_pos / len, 0.0f, 1.0f);
        return;
    }
    for (s = 0; s < NSPRITES; s++) {
        uint32_t every = SPEED_STEPS[song.speed[s] % NSPEEDS];
        if (every)
            play.frac[s] = fm_clampf(((float)(step % every) + step_pos / len) / (float)every, 0.0f, 1.0f);
    }
}
