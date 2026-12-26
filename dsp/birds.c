/* SPDX-License-Identifier: MPL-2.0 */
#include "birds.h"
#include "plat.h"
#include "fastmath.h"

#define SR 44100.0f
#define TICK_S ((float)FLY_TICK / SR)
#define GRAVITY 15.0f                                  /* pixels a second, each second: birds that hang in the air */
#define KEEP 0.55f                                     /* of the speed into a wall, what comes back */
#define VOL_UNITY 7                                    /* the volume at which a drone has its own level */
#define KNOCKS 5u                                      /* and it is down */

birds_ctl_t bctl;
birds_play_t birds;

const obst_t OBST[NLEVELS][NOBST] = {
    {{102, 170, 114, 214}, {0, 0, 0, 0}},              /* a watchtower */
    {{92, 192, 106, 214}, {122, 88, 0, 13}},           /* a wall, and a balloon */
    {{82, 186, 91, 214}, {126, 156, 137, 214}},        /* two walls */
    {{86, 112, 124, 121}, {140, 52, 0, 12}},           /* a floating ledge, and a balloon */
};
static const uint8_t HEIGHT[NLEVELS][NCOLS] = {
    {6, 3, 4, 4, 3, 6}, {4, 7, 3, 3, 7, 4}, {7, 2, 5, 5, 2, 7}, {3, 5, 9, 9, 5, 3}};

/* a drone: two sines a little apart, one on each side, bent by a modulator, with a sine an octave below */
static const struct { float ratio, index, apart, sub, level; } DRONE[NDRONES] = {
    {1.0f, 1.1f, 0.0012f, 0.45f, 0.36f},               /* hum */
    {1.0f, 3.4f, 0.0020f, 0.00f, 0.29f},               /* reed */
    {2.0f, 1.6f, 0.0010f, 0.35f, 0.31f},               /* organ */
    {3.0f, 1.2f, 0.0028f, 0.00f, 0.29f},               /* glass */
    {0.5f, 3.0f, 0.0018f, 0.25f, 0.31f},               /* growl */
    {1.0f, 2.0f, 0.0055f, 0.10f, 0.31f},               /* choir */
};
static struct {
    float ph1, ph2, ph3, mph, lfo;
    float env, pitch, idx, pan;                        /* pitch: in semitones; it and pan glide */
} drone[NBIRDS];
static uint32_t seen_shoot[NBIRDS];
static uint32_t rebuild, chime;                        /* ticks until the next castle stands; the fanfare's notes left */

void birds_defaults(song_t *s)
{
    static const uint8_t ANG[NBIRDS] = {6, 9, 12, 4, 8, 14}, PUSH[NBIRDS] = {12, 12, 12, 15, 9, 15};
    uint32_t i;
    for (i = 0; i < NBIRDS; i++) {
        s->bird_ang[i] = ANG[i];
        s->bird_push[i] = PUSH[i];
        s->bird_sound[i] = (uint8_t)(i % NDRONES);
        s->bird_vol[i] = VOL_UNITY;
    }
    s->bird_loop = 7;
    s->bird_time = 5;
    s->bird_ring = 4;
}

int birds_ok(const song_t *s)
{
    uint32_t i;
    for (i = 0; i < NBIRDS; i++)
        if (s->bird_ang[i] < AIM_MIN || s->bird_ang[i] > AIM_MAX || s->bird_push[i] < 1u || s->bird_push[i] > PUSH_MAX ||
            s->bird_sound[i] >= NDRONES || s->bird_vol[i] > LOUD_MAX)
            return 0;
    return s->bird_loop < 1u << NBIRDS && s->bird_time >= 1u && s->bird_time <= TIME_MAX && s->bird_ring >= 1u &&
           s->bird_ring <= RING_MAX;
}

/* 5 degrees steeper is a step of the scale higher */
int32_t birds_note(const song_t *s, uint32_t b) { return eng_degree(s, 36, (uint32_t)s->bird_ang[b] - 1u); }

/* ----------------------------------------------------------------- flight --- */
void birds_shoot(const song_t *s, uint32_t b, bird_t *f)
{
    float turn = (float)s->bird_ang[b] / ANGLES, v = 22.0f + 2.6f * (float)s->bird_push[b];
    /* (bird_ang counts up from flat, the leaves' launcher from upright) */
    f->x = BIRD_X0;
    f->y = BIRD_Y0;
    f->vx = v * fm_sin_turns(turn + 0.25f);
    f->vy = -v * fm_sin_turns(turn);
    f->knocks = f->lift = 0;
    f->wait = 0;
    f->age = 0;
    f->on = 1;
}

/* off the nearest point of a wall, px py from the bird; 1: it ran into it */
static int bounce(bird_t *f, float px, float py, float r)
{
    float dx = f->x - px, dy = f->y - py, d2 = dx * dx + dy * dy, d, vn;
    if (d2 >= r * r)
        return 0;
    if (d2 < 1e-4f) {                                  /* right inside: back the way it came */
        dx = -f->vx;
        dy = -f->vy;
        d2 = dx * dx + dy * dy + 1e-4f;
        d = fm_sqrtf(d2);
        f->x += dx / d * r;
        f->y += dy / d * r;
    } else {
        d = fm_sqrtf(d2);
        f->x += dx / d * (r - d);
        f->y += dy / d * (r - d);
    }
    vn = (f->vx * dx + f->vy * dy) / d;
    if (vn >= 0.0f)
        return 0;
    vn *= 1.0f + KEEP;
    f->vx -= vn * dx / d;
    f->vy -= vn * dy / d;
    f->knocks++;
    return 1;
}

int birds_fly(bird_t *f, const volatile uint8_t *height, uint32_t level, float dt, uint32_t *col, uint32_t *row)
{
    uint32_t i;
    int did = BIRD_FLEW;
    f->vy += GRAVITY * dt;
    f->x += f->vx * dt;
    f->y += f->vy * dt;
    f->age++;
    if (f->y > GROUND_Y - BIRD_R || f->x < -12.0f || f->x > 254.0f || f->knocks >= KNOCKS) {
        f->on = 0;
        return BIRD_LANDED;
    }
    for (i = 0; i < NOBST; i++) {
        const obst_t *o = &OBST[level][i];
        if (o->x1) {
            if (bounce(f, fm_clampf(f->x, o->x0, o->x1), fm_clampf(f->y, o->y0, o->y1), BIRD_R))
                did = BIRD_KNOCKED;
        } else if (o->y1 && bounce(f, o->x0, o->y0, BIRD_R + (float)o->y1)) {
            did = BIRD_KNOCKED;
        }
    }
    if (f->x > (float)CASTLE_X - BIRD_R)
        for (i = 0; i < NCOLS; i++) {
            float x0 = (float)(CASTLE_X + (int32_t)i * BLOCK), y0 = GROUND_Y - (float)(height[i] * BLOCK), py;
            if (!height[i])
                continue;
            py = fm_maxf(f->y, y0);
            if (bounce(f, fm_clampf(f->x, x0, x0 + BLOCK), py, BIRD_R)) {
                *col = i;
                *row = (uint32_t)fm_clampf((GROUND_Y - py) * (1.0f / BLOCK), 0.0f, (float)(height[i] - 1));
                return BIRD_BROKE;
            }
        }
    return did;
}

static void build(void)
{
    uint32_t i;
    for (i = 0; i < NCOLS; i++)
        birds.height[i] = HEIGHT[birds.castle % NLEVELS][i];
}

void birds_home(void)
{
    uint32_t i;
    rebuild = chime = 0;
    for (i = 0; i < NBIRDS; i++) {
        birds.bird[i].on = 0;
        birds.bird[i].wait = (uint16_t)(60u + 900u * i);           /* the first ones come in one after the other */
        seen_shoot[i] = bctl.shoot[i];
    }
    build();
}

void birds_tick(void)
{
    float dt = TICK_S * fm_exp2f((float)(4 - (int32_t)song.bird_time) * 0.5f);
    uint32_t i, k, c = 0, r = 0, left = 0;
    for (i = 0; i < NBIRDS; i++) {
        bird_t *f = &birds.bird[i];
        float pan = fm_clampf(0.1f + f->x / 300.0f, 0.1f, 0.9f), vol = (float)song.bird_vol[i] * (1.0f / VOL_UNITY);
        if (bctl.shoot[i] != seen_shoot[i] || (!f->on && !f->wait && song.bird_loop >> i & 1u)) {
            seen_shoot[i] = bctl.shoot[i];
            birds_shoot(&song, i, f);
            birds.shot++;
            continue;
        }
        if (!f->on) {
            if (f->wait)
                f->wait--;
            continue;
        }
        switch (birds_fly(f, birds.height, birds.castle % NLEVELS, dt, &c, &r)) {
        case BIRD_KNOCKED:
            if (f->lift < 2u)
                f->lift++;
            birds.knocks++;
            if (song.bird_vol[i])
                eng_ping(3, birds_note(&song, i) + 24, 0.5f * vol, pan);
            break;
        case BIRD_BROKE:
            birds.height[c]--;                         /* what stood on it comes down */
            birds.broke_col = (uint8_t)c;
            birds.broke_row = (uint8_t)r;
            birds.broken++;
            if (song.bird_vol[i])
                eng_ping(2, eng_degree(&song, 60, r + c / 2u), 0.6f * vol, pan);
            for (k = 0; k < NCOLS; k++)
                left += birds.height[k];
            if (left <= 3u) {                          /* what is left of it crumbles */
                for (k = 0; k < NCOLS; k++)
                    birds.height[k] = 0;
                rebuild = 1400;                        /* 2 s */
                chime = 8;
            }
            break;
        case BIRD_LANDED:
            f->wait = 280;                             /* 0.4 s */
            break;
        default:
            break;
        }
    }
    if (rebuild) {
        rebuild--;
        if (chime && rebuild % 80u == 0u) {
            chime--;
            eng_ping(1, eng_degree(&song, 60, 7u - chime), 0.5f, 0.5f);
        }
        if (!rebuild) {
            birds.castle++;
            build();
        }
    }
}

/* ------------------------------------------------------------------ sound --- */
void birds_silence(void)
{
    uint32_t i;
    for (i = 0; i < NBIRDS; i++)
        drone[i].env = 0.0f;
}

void birds_render(uint32_t n, int sounding, float *l, float *r, float *echo, float *verb)
{
    static const float RING_S[RING_MAX] = {0.12f, 0.3f, 0.7f, 1.4f, 2.4f, 4.0f, 6.0f, 9.0f};
    static const float LIFT[3] = {0.0f, 7.0f, 12.0f};
    float dt = (float)n / SR;
    uint32_t b, i;
    for (b = 0; b < NBIRDS; b++) {
        const bird_t *f = &birds.bird[b];
        uint32_t t = song.bird_sound[b] % NDRONES;
        int on = sounding && f->on;
        float push = (float)(song.bird_push[b] - 1) * (1.0f / (PUSH_MAX - 1)), force = (0.3f + 0.7f * push) * (float)song.bird_vol[b] * (1.0f / VOL_UNITY);
        float env = drone[b].env, goal = on ? force : 0.0f, pan, high, pitch, inc, i1, i2, i3, im, de, idx, di, sub, lvl, pulse;
        if (!on && env < 1e-4f) {
            drone[b].env = 0.0f;
            birds.level[b] = 0.0f;
            continue;
        }
        pitch = (float)birds_note(&song, b) + LIFT[f->lift];
        high = fm_clampf((GROUND_Y - f->y) * (1.0f / 200.0f), 0.0f, 1.0f);
        if (env < 1e-4f) {                             /* from silence: no glide, and it starts in phase */
            drone[b].pitch = pitch - 1.0f;             /* (a short scoop up as it leaves the sling) */
            drone[b].ph1 = drone[b].ph2 = drone[b].ph3 = drone[b].mph = 0.0f;
            drone[b].idx = 0.0f;
        }
        drone[b].pitch += (pitch - drone[b].pitch) * fm_minf(1.0f, dt * 9.0f);
        inc = 440.0f * fm_exp2f((drone[b].pitch - 69.0f) * (1.0f / 12.0f)) / SR;
        drone[b].lfo += dt * (0.4f + 5.0f * push);     /* the wings: a quicker bird pulses quicker */
        drone[b].lfo -= fm_floorf(drone[b].lfo);
        pulse = 1.0f + 0.16f * fm_sin_turns(drone[b].lfo);
        i1 = inc * (1.0f - DRONE[t].apart);
        i2 = inc * (1.0f + DRONE[t].apart);
        i3 = inc * 0.5f;
        im = inc * DRONE[t].ratio;
        goal = env + (goal * (on ? pulse : 1.0f) - env) *
               (1.0f - fm_expf(-dt / (on || env > 1.2f * force ? 0.18f : sounding ? RING_S[(song.bird_ring - 1u) % RING_MAX] : 0.12f)));
        de = (goal - env) / (float)n;
        idx = drone[b].idx;
        high = DRONE[t].index / FM_TWO_PI * (0.3f + 0.7f * push) * (0.45f + 1.1f * high) * (0.5f + 0.5f * pulse);
        high = idx + (high - idx) * fm_minf(1.0f, dt * 12.0f);
        di = (high - idx) / (float)n;
        pan = fm_clampf(0.08f + f->x / 285.0f, 0.08f, 0.92f);
        pan = drone[b].pan + (pan - drone[b].pan) * fm_minf(1.0f, dt * 8.0f);
        drone[b].pan = pan;
        lvl = DRONE[t].level;
        sub = DRONE[t].sub;
        {
            const float pl = 1.25f - pan, pr = 0.25f + pan;
            float p1 = drone[b].ph1, p2 = drone[b].ph2, p3 = drone[b].ph3, pm = drone[b].mph;
            for (i = 0; i < n; i++) {
                float m = idx * fm_sin_turns(pm), s = sub * fm_sin_turns(p3), a, c;
                a = (fm_sin_turns(p1 + m) + s) * env * lvl;
                c = (fm_sin_turns(p2 + m) + s) * env * lvl;
                l[i] += a * pl;
                r[i] += c * pr;
                echo[i] += (a + c) * 0.04f;
                verb[i] += (a + c) * 0.20f;
                env += de;
                idx += di;
                p1 += i1;
                p1 -= p1 >= 1.0f ? 1.0f : 0.0f;
                p2 += i2;
                p2 -= p2 >= 1.0f ? 1.0f : 0.0f;
                p3 += i3;
                p3 -= p3 >= 1.0f ? 1.0f : 0.0f;
                pm += im;
                pm -= pm >= 1.0f ? 1.0f : 0.0f;
            }
            drone[b].ph1 = p1;
            drone[b].ph2 = p2;
            drone[b].ph3 = p3;
            drone[b].mph = pm;
        }
        drone[b].env = env;
        drone[b].idx = idx;
        birds.level[b] = env;
    }
}
