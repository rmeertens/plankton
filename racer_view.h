/* SPDX-License-Identifier: MPL-2.0 */
/* The race's picture, five lanes: a bird in the air, a runner over stairs, a car on a track, a boat on the waves, a mole in
 * the earth. The way ahead is the arpeggio: each star, step, post, wave crest and gem is a note, as high as it sounds, and
 * the racer is on it as it plays. The picked racer's lane is twice as high as the others, with what KNOB1 .. KNOB4 change
 * along its foot. In app.c, by its canvas. */
#pragma once

#define RACER_X 84                       /* where the racers are; the ground runs under them */
#define NAHEAD 14                        /* the notes a lane shows, two of them behind */
#define LANE_H 40                        /* a lane's height; the picked one's is twice that */
#define PANEL_H 15                       /* the picked lane's foot, with its settings */

static const uint8_t RACE_PX[NRACERS] = {30, 26, 34, 48, 36};        /* pixels between two notes */
static const uint16_t RACE_RGB[NRACERS] = {RGB(90, 245, 200), RGB(255, 200, 60), RGB(255, 80, 70), RGB(90, 230, 255), RGB(200, 160, 255)};
static uint16_t race_sky[NRACERS][32], race_ground[NRACERS][32];     /* top to bottom, byte-swapped */

static void racer_view_init(void)
{
    static const uint16_t C[NRACERS][4] = {
        {RGB(214, 104, 172), RGB(255, 206, 170), RGB(255, 255, 255), RGB(250, 190, 190)},  /* dawn, and clouds */
        {RGB(84, 34, 110), RGB(255, 146, 90), RGB(170, 72, 84), RGB(74, 24, 62)},          /* dusk, and brick stairs */
        {RGB(60, 160, 240), RGB(190, 235, 250), RGB(76, 80, 96), RGB(40, 42, 56)},         /* noon, and asphalt */
        {RGB(20, 26, 84), RGB(110, 90, 190), RGB(30, 140, 190), RGB(8, 40, 100)},          /* night, and the sea */
        {RGB(134, 84, 48), RGB(76, 42, 30), RGB(52, 28, 24), RGB(38, 20, 20)}};            /* earth, and the tunnel */
    uint32_t r, i;
    for (r = 0; r < NRACERS; r++)
        for (i = 0; i < 32u; i++) {
            race_sky[r][i] = swap16(mix(C[r][0], C[r][1], i));
            race_ground[r][i] = swap16(mix(C[r][2], C[r][3], i));
        }
}

/* a thick line with round ends, its edge smoothed */
static void limb(float x0, float y0, float x1, float y1, float r, uint16_t c)
{
    float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy + 1e-6f;
    int32_t xa = (int32_t)(fm_minf(x0, x1) - r - 1.0f), xb = (int32_t)(fm_maxf(x0, x1) + r + 2.0f), x, y;
    int32_t ya = (int32_t)(fm_minf(y0, y1) - r - 1.0f), yb = (int32_t)(fm_maxf(y0, y1) + r + 2.0f);
    xa = xa < 0 ? 0 : xa;
    ya = ya < 0 ? 0 : ya;
    xb = xb > 239 ? 239 : xb;
    yb = yb > (int32_t)cv_h - 1 ? (int32_t)cv_h - 1 : yb;
    for (y = ya; y <= yb; y++)
        for (x = xa; x <= xb; x++) {
            float px = (float)x - x0, py = (float)y - y0, a = fm_clampf((px * dx + py * dy) / l2, 0.0f, 1.0f), d2, in;
            uint16_t *p = &cv_px[y * 240 + x];
            px -= a * dx;
            py -= a * dy;
            d2 = px * px + py * py;
            if (d2 >= (r + 0.5f) * (r + 0.5f))
                continue;
            in = r + 0.5f - fm_sqrtf(d2);
            *p = in >= 1.0f ? swap16(c) : swap16(mix(swap16(*p), c, (uint32_t)(32.0f * in)));
        }
}

/* a lane as it is now */
typedef struct {
    int32_t h;                           /* its height, LANE_H .. 2 * LANE_H */
    float big, k;                        /* 0 a low lane .. 1 the picked one; its racer's size */
    float at;                            /* how far on from the last note to the next, 0..1 */
    int32_t scroll;                      /* pixels run in all */
    float y[NAHEAD];                     /* the way's height at notes first .. */
    int32_t first, now;                  /* note numbers; now: the one played last */
    uint8_t on;
} lane_t;

static float between(const lane_t *l, float low, float high) { return low + (high - low) * l->big; }

/* a racer that is off or silent stands where it was, until the race goes back to its start */
static void lane_now(uint32_t r, float pos, int32_t h, lane_t *l)
{
    static float stood[NRACERS], seen[NRACERS];
    uint32_t every = eng_race_every(&song, r), i;
    float f, span = 22.0f + 12.0f * (float)(song.racer[r].oct - 1u), foot, rise;
    int32_t low = 53 + RACE_BASE[r] + 12 * song.octave;
    l->h = h;
    l->big = (float)(h - LANE_H) * (1.0f / LANE_H);
    l->k = between(l, 0.66f, 1.0f);
    if (r == RACE_BIRD || r == RACE_MOLE) {              /* the middle of the racer */
        foot = between(l, r == RACE_BIRD ? 29.0f : 30.0f, r == RACE_BIRD ? 50.0f : 51.0f);
        rise = between(l, r == RACE_BIRD ? 16.0f : 15.0f, r == RACE_BIRD ? 32.0f : 34.0f);
    } else {                                             /* the ground under it */
        foot = between(l, r == RACE_BOAT ? 31.0f : 36.0f, r == RACE_BOAT ? 54.0f : 61.0f);
        rise = between(l, r == RACE_BOAT ? 9.0f : 12.0f, r == RACE_BOAT ? 20.0f : 24.0f);
    }
    l->on = every != 0u;
    if (every)
        stood[r] = pos / (float)every;
    else if (pos < seen[r])
        stood[r] = 0.0f;
    else if (r == RACE_RUNNER)           /* (on a step, not in the middle of a hop) */
        stood[r] = fm_floorf(stood[r]);
    seen[r] = pos;
    f = stood[r];
    l->now = (int32_t)f;
    l->at = f - (float)l->now;
    l->scroll = (int32_t)(f * (float)RACE_PX[r]);
    l->first = l->now - 2;
    for (i = 0; i < NAHEAD; i++) {
        int32_t k = l->first + (int32_t)i;
        float up = k < 0 ? 0.0f : (float)(eng_race_note(&song, r, (uint32_t)k) - low) / span;
        l->y[i] = foot - rise * fm_clampf(up, 0.0f, 1.0f);
    }
}

/* the way's height f notes past the racer's last one */
static float lane_y(uint32_t r, const lane_t *l, float f)
{
    int32_t k = clamp((int32_t)(f + 2.0f), 0, NAHEAD - 2);
    float t = fm_clampf(f + 2.0f - (float)k, 0.0f, 1.0f), y;
    if (r == RACE_RUNNER)
        return l->y[k];
    y = l->y[k] + (l->y[k + 1] - l->y[k]) * t * t * (3.0f - 2.0f * t);
    if (r == RACE_BOAT) {                /* a trough between two crests */
        t = fm_sin_turns(t * 0.5f);
        y += between(l, 5.0f, 9.0f) * t * t;
    }
    return y;
}

/* a racer is drawn in a frame of its own: a point a ahead and b above, lying along the way and at its lane's size */
typedef struct { float x, y, ux, uy, k; } frame_t;
static void part(const frame_t *f, float a0, float b0, float a1, float b1, float r, uint16_t c)
{
    limb(f->x + a0 * f->ux + b0 * f->uy, f->y + a0 * f->uy - b0 * f->ux, f->x + a1 * f->ux + b1 * f->uy, f->y + a1 * f->uy - b1 * f->ux,
         r * f->k, c);
}

static frame_t lie(uint32_t r, const lane_t *l, float half)
{
    frame_t f;
    float h, ya, yb, d;
    half *= l->k;
    h = half / (float)RACE_PX[r];
    ya = lane_y(r, l, l->at - h);
    yb = lane_y(r, l, l->at + h);
    d = fm_sqrtf(4.0f * half * half + (yb - ya) * (yb - ya)) / l->k;
    f.x = RACER_X;
    f.y = (ya + yb) * 0.5f;
    f.ux = 2.0f * half / d;
    f.uy = (yb - ya) / d;
    f.k = l->k;
    return f;
}

/* the bird: its wings go down on each note (twice or more between slow ones) */
static void draw_flapper(const lane_t *l, uint32_t light)
{
    frame_t f = lie(RACE_BIRD, l, 14.0f);
    uint32_t every = RACE_TICKS[song.racer[RACE_BIRD].speed % NRSPEEDS], i;
    float flaps = every > 24u ? 4.0f : every > 12u ? 2.0f : 1.0f, s = l->on ? fm_sin_turns(0.75f + l->at * flaps) : 0.35f, q;
    const uint16_t body = mix(RGB(30, 170, 190), C_WHITE, light >> 5), wing = RGB(16, 118, 150), pale = RGB(225, 255, 240);
    f.y -= 1.5f * s * l->k;
    f.uy *= 0.6f;                        /* it leans less than its way does */
    part(&f, -9.0f, 0.5f, -16.0f, 2.5f, 1.6f, wing);                         /* the tail */
    part(&f, -9.0f, 0.0f, -16.0f, -1.0f, 1.6f, wing);
    for (i = 0; i < 4u; i++) {           /* the far wing, behind it all */
        q = (float)i;
        part(&f, 2.0f - q, 2.0f, 1.0f - 3.0f * q, 2.0f + s * (13.0f - 2.0f * q), 1.4f, mix(wing, C_BLACK, 8));
    }
    part(&f, -6.0f, 0.0f, 4.0f, 0.5f, 5.0f, body);
    part(&f, -4.0f, -2.5f, 4.0f, -2.0f, 2.6f, pale);
    part(&f, 8.5f, 4.0f, 8.5f, 4.0f, 4.2f, body);
    part(&f, 12.5f, 3.6f, 15.5f, 2.8f, 1.2f, RGB(255, 170, 40));
    part(&f, 9.8f, 5.2f, 9.8f, 5.2f, 1.5f, C_WHITE);
    part(&f, 10.3f, 5.2f, 10.3f, 5.2f, 0.8f, RGB(20, 20, 50));
    for (i = 0; i < 5u; i++) {           /* the near wing, a feather at a time */
        q = (float)i;
        part(&f, 1.5f - q, 1.5f, -1.0f - 3.2f * q, 1.5f + s * (15.0f - 2.2f * q), 1.7f, i & 1u ? wing : mix(wing, body, 14));
    }
}

/* the runner: from one step to the next in a hop, a stride each */
static void draw_runner(const lane_t *l)
{
    float t = l->at, g0 = l->y[2], g1 = l->y[3], s, legs[2], arms[2];
    const uint16_t skin = RGB(255, 214, 170), shirt = RACE_RGB[RACE_RUNNER], dark = RGB(30, 22, 60), band = RGB(235, 50, 70);
    frame_t f = {RACER_X, 0.0f, l->k, 0.0f, l->k};
    uint32_t i;
    f.y = g0 + (g1 - g0) * t - (l->on ? (4.0f * l->k + 0.5f * fm_fabsf(g1 - g0)) * 4.0f * t * (1.0f - t) : 0.0f);
    s = l->on ? fm_sin_turns(0.25f + t * 0.5f) * (l->now & 1 ? 1.0f : -1.0f) : 0.0f;         /* the front leg, turn about */
    legs[0] = s;
    legs[1] = -s;
    arms[0] = -s;
    arms[1] = s;
    for (i = 0; i < 2u; i++) {           /* far side first, darker; the knee forward, the foot behind it lifted */
        float k = legs[i], kx = 5.0f * k + 1.5f, lift = k < 0.0f ? 4.0f * -k : 0.0f, fx = 7.0f * k - lift * 0.6f;
        uint16_t c = i ? dark : mix(dark, RGB(170, 72, 84), 14);
        part(&f, 0.0f, 11.0f, kx, 6.0f, 1.7f, c);
        part(&f, kx, 6.0f, fx, 1.5f + lift, 1.6f, c);
        part(&f, fx, 1.0f + lift, fx + 2.5f, 1.0f + lift, 1.3f, C_WHITE);
        if (!i) {
            part(&f, 2.0f, 19.0f, 2.0f + 5.0f * arms[0], 14.5f, 1.4f, mix(skin, dark, 10));
            part(&f, 0.5f, 12.0f, 2.5f, 19.5f, 3.0f, shirt);
        }
    }
    part(&f, 2.0f, 19.0f, 1.5f + 5.0f * arms[1], 14.5f, 1.5f, skin);
    part(&f, 1.5f + 5.0f * arms[1], 14.5f, 5.0f + 5.0f * arms[1], 16.5f, 1.4f, skin);
    part(&f, 4.0f, 26.0f, 4.5f, 26.0f, 3.6f, skin);
    part(&f, 1.0f, 28.0f, 6.5f, 28.5f, 1.3f, band);                          /* a headband, its ends flying */
    part(&f, 1.0f, 28.0f, -5.0f, 27.0f - 2.0f * s, 0.9f, band);
}

static void draw_car(const lane_t *l, uint32_t light)
{
    frame_t f = lie(RACE_CAR, l, 11.0f);
    uint16_t red = mix(RGB(230, 40, 50), C_WHITE, light >> 5), dark = RGB(24, 24, 34);
    float w = (float)(l->scroll % 25) / 25.0f, c = fm_sin_turns(w + 0.25f), s = fm_sin_turns(w);
    int32_t i;
    if (l->on)                           /* what it leaves behind */
        for (i = 0; i < 3; i++)
            part(&f, -23.0f - 5.0f * (float)i - 3.0f * l->at, 5.0f + 2.0f * (float)i, -23.0f - 5.0f * (float)i - 3.0f * l->at, 5.0f + 2.0f * (float)i,
                 1.6f + 0.8f * (float)i, mix(C_WHITE, RGB(190, 235, 250), 10u + 8u * (uint32_t)i));
    part(&f, -6.0f, 13.5f, 3.0f, 13.5f, 4.0f, red);                          /* the roof */
    part(&f, -5.0f, 13.0f, 3.0f, 13.0f, 2.4f, RGB(150, 225, 255));           /* the windows */
    part(&f, -1.0f, 10.0f, -1.0f, 16.0f, 0.8f, red);
    part(&f, -15.0f, 7.5f, 14.0f, 7.0f, 3.9f, red);                          /* the body */
    part(&f, -14.0f, 7.2f, 15.0f, 6.8f, 0.8f, C_WHITE);
    part(&f, -18.0f, 13.5f, -13.0f, 13.5f, 1.1f, dark);                      /* the wing */
    part(&f, -15.5f, 13.0f, -15.0f, 9.0f, 0.8f, dark);
    part(&f, 17.0f, 7.5f, 17.0f, 7.5f, 1.5f, RGB(255, 240, 140));            /* the lamp */
    for (i = -1; i <= 1; i += 2) {
        float a = 10.0f * (float)i;
        part(&f, a, 4.0f, a, 4.0f, 4.4f, dark);
        part(&f, a, 4.0f, a, 4.0f, 2.0f, RGB(200, 205, 215));
        part(&f, a, 4.0f, a + 3.4f * c, 4.0f - 3.4f * s, 0.6f, RGB(200, 205, 215));
    }
}

static void draw_boat(const lane_t *l, uint32_t light)
{
    frame_t f = lie(RACE_BOAT, l, 12.0f);
    uint16_t sail = mix(RGB(255, 246, 225), RACE_RGB[RACE_BOAT], light >> 4), wood = RGB(190, 96, 50);
    int32_t i;
    for (i = 0; i < 12; i++) {           /* the sails, a rib at a time: the big one behind the mast, the small one ahead */
        float b = 8.0f + 1.9f * (float)i;
        part(&f, -1.5f, b, -1.5f - 0.85f * (float)(12 - i), b, 1.1f, i == 4 || i == 5 ? RGB(240, 70, 80) : sail);
        if (i < 9)
            part(&f, 2.5f, b, 2.5f + 1.05f * (float)(9 - i), b, 1.1f, mix(sail, RGB(110, 90, 190), 6));
    }
    part(&f, 0.5f, 3.0f, 0.5f, 32.0f, 0.9f, RGB(110, 60, 40));
    part(&f, 1.0f, 32.0f, -5.0f, 31.0f - 1.5f * fm_sin_turns(l->at), 1.0f, RGB(240, 70, 80));
    part(&f, -13.0f, 4.5f, 15.0f, 4.5f, 1.6f, mix(wood, C_WHITE, 12));
    part(&f, -11.5f, 2.0f, 11.5f, 2.0f, 2.4f, wood);
    part(&f, -9.0f, -0.5f, 8.5f, -0.5f, 2.4f, mix(wood, RGB(30, 12, 30), 10));
}

/* the mole: a paw forward on each note, a miner's lamp on its head */
static void draw_mole(const lane_t *l, uint32_t light)
{
    frame_t f = lie(RACE_MOLE, l, 12.0f);
    float s = l->on ? fm_sin_turns(0.25f + l->at * 0.5f) * (l->now & 1 ? 1.0f : -1.0f) : 0.0f;
    const uint16_t fur = RGB(128, 104, 150), pink = RGB(255, 160, 170), hat = RGB(255, 200, 40);
    f.uy *= 0.8f;
    part(&f, -13.0f, -1.0f, -18.0f, 1.0f, 1.0f, pink);                       /* the tail */
    part(&f, 5.0f, -3.0f, 10.0f - 4.0f * s, -5.5f, 1.8f, mix(pink, fur, 14));
    part(&f, -7.0f, -0.5f, 4.0f, 0.0f, 6.2f, fur);
    part(&f, -6.0f, -3.5f, 3.0f, -3.5f, 2.6f, mix(fur, C_WHITE, 9));
    part(&f, 8.0f, 0.5f, 11.0f, 0.0f, 4.0f, fur);
    part(&f, 15.0f, 0.0f, 15.5f, 0.0f, 1.8f, pink);                          /* the nose */
    part(&f, 10.0f, 2.0f, 10.0f, 2.0f, 0.9f, RGB(20, 14, 30));
    part(&f, 3.0f, 5.5f, 9.0f, 4.8f, 1.6f, hat);                             /* the hat, and its lamp */
    part(&f, 5.0f, 6.8f, 7.0f, 6.6f, 2.2f, hat);
    part(&f, 10.2f, 6.2f, 10.2f, 6.2f, 1.6f + (float)light / 220.0f, RGB(255, 255, 210));
    part(&f, 3.0f, -3.0f, 8.0f + 4.0f * s, -6.0f, 2.0f, pink);               /* the near paw */
    part(&f, -8.0f, -5.0f, -8.0f - 3.0f * s, -6.8f, 1.6f, pink);
}

/* behind the way: clouds, the city, the hills, the moon, each going by slower the farther away */
static void draw_far(uint32_t r, const lane_t *l)
{
    static const uint8_t CITY[16] = {22, 35, 28, 44, 20, 31, 48, 26, 38, 18, 41, 30, 24, 46, 33, 27};
    int32_t x, i;
    float k = l->k;
    if (r == RACE_BIRD) {
        for (i = 0; i < 3; i++) {
            float cx = (float)(300 - (l->scroll / 7 + i * 121) % 340) - 30.0f, cy = (float)l->h * (0.24f + 0.16f * (float)(i * 2 % 3));
            limb(cx - 12.0f * k, cy, cx + 14.0f * k, cy, 2.4f * k, RGB(255, 214, 214));
            limb(cx - 2.0f, cy - 2.0f * k, cx + 5.0f * k, cy - 2.0f * k, 3.2f * k, RGB(255, 214, 214));
        }
    } else if (r == RACE_RUNNER) {
        const uint16_t c = RGB(128, 56, 104), w = RGB(255, 206, 120);
        for (x = 0; x < 240; x++) {
            int32_t far = x + l->scroll / 5, n = far / 17 & 15, h = (int32_t)((float)CITY[n] * between(l, 0.62f, 1.25f)), in = far % 17;
            cv_rect(x, l->h - h, 1, h, c);
            if (in == 4 || in == 5 || in == 10 || in == 11)
                for (i = 4; i < h - 4; i += 8)
                    if ((n * 7 + i + in / 6) % 3)
                        cv_rect(x, l->h - h + i, 1, 3, w);
        }
    } else if (r == RACE_CAR) {
        for (i = 0; i < 3; i++) {
            float cx = (float)(300 - (l->scroll / 9 + i * 113) % 340) - 30.0f, cy = (12.0f + 7.0f * (float)(i * 2 % 3)) * k;
            limb(cx - 10.0f * k, cy, cx + 12.0f * k, cy, 4.0f * k, C_WHITE);
            limb(cx - 2.0f * k, cy - 4.0f * k, cx + 4.0f * k, cy - 4.0f * k, 5.0f * k, C_WHITE);
        }
        for (x = 0; x < 240; x++) {
            int32_t far = (x + l->scroll / 4) % 960;
            int32_t h = (int32_t)((27.0f + 9.0f * fm_sin_turns((float)far / 160.0f) + 5.0f * fm_sin_turns((float)far / 64.0f)) * between(l, 0.6f, 1.3f));
            cv_rect(x, l->h - h, 1, h, RGB(90, 190, 90));
            cv_rect(x, l->h - h, 1, 2, RGB(150, 225, 110));
        }
    } else if (r == RACE_BOAT) {
        for (i = 0; i < 14; i++)         /* stars */
            cv_pset((i * 67 + 13) % 240, (i * 29 + 5) % (l->h / 2), i & 1 ? C_WHITE : RGB(170, 170, 240));
        limb(182.0f, 16.0f * k, 182.0f, 16.0f * k, 9.0f * k, RGB(255, 244, 200));
        limb(182.0f + 4.0f * k, 13.0f * k, 182.0f + 4.0f * k, 13.0f * k, 1.7f * k, RGB(232, 214, 170));
        limb(182.0f - 4.0f * k, 19.0f * k, 182.0f - 4.0f * k, 19.0f * k, 2.2f * k, RGB(232, 214, 170));
    } else {
        for (i = 0; i < 16; i++) {       /* stones; they go by with the mole */
            float sx = (float)((i * 71 + 4096 * 272 - l->scroll) % 272) - 16.0f, sy = (float)(7 + i * 37 % (l->h - 8));
            limb(sx, sy, sx + 2.0f + (float)(i % 3), sy, 1.4f + 0.5f * (float)(i % 3), i & 1 ? RGB(160, 112, 72) : RGB(94, 56, 38));
        }
    }
}

/* what a note is on the way: a star, a post, a buoy, a gem; the one just played grows with its light, those before are grey */
static void draw_notes(uint32_t r, const lane_t *l, uint32_t light)
{
    int32_t i;
    float k = l->k;
    if (r == RACE_RUNNER)                /* (his are the steps) */
        return;
    for (i = 0; i < NAHEAD; i++) {
        float x = (float)RACER_X + ((float)(i - 2) - l->at) * (float)RACE_PX[r], y = l->y[i], g = i == 2 ? (float)light / 100.0f : 0.0f;
        uint16_t c = i == 2 ? mix(RACE_RGB[r], C_WHITE, light >> 3) : i < 2 ? RGB(150, 150, 170) : RACE_RGB[r];
        if (x < -8.0f || x > 247.0f || l->first + i < 0)
            continue;
        if (r == RACE_BIRD) {            /* a star; caught, it bursts and is gone */
            if (i < 2 || (i == 2 && light < 40u))
                continue;
            g = (3.2f + 2.4f * g) * k;
            limb(x - g, y, x + g, y, 0.8f * k, i == 2 ? C_WHITE : RGB(255, 236, 90));
            limb(x, y - g, x, y + g, 0.8f * k, i == 2 ? C_WHITE : RGB(255, 236, 90));
            limb(x, y, x, y, 1.9f * k, i == 2 ? C_WHITE : RGB(255, 236, 90));
        } else if (r == RACE_CAR) {
            limb(x, y - 1.0f, x, y - 13.0f * k, 0.8f * k, RGB(70, 74, 90));
            limb(x, y - 15.0f * k, x, y - 15.0f * k, (2.4f + g) * k, c);
        } else if (r == RACE_BOAT) {
            limb(x, y - 1.0f, x, y - 1.0f, (3.0f + g) * k, i > 2 ? RGB(255, 180, 60) : c);
        } else if (i > 2) {              /* a gem, dug out as it plays */
            limb(x - 1.8f * k, y, x + 1.8f * k, y, 2.8f * k, RGB(120, 60, 200));
            limb(x - 1.5f * k, y - 1.0f, x + 0.5f * k, y - 1.0f, 1.5f * k, c);
        } else if (i == 2 && light > 40u) {
            g *= 7.0f * k;
            limb(x - g, y - g * 0.7f, x - g, y - g * 0.7f, 1.2f * k, C_WHITE);
            limb(x + g, y - g, x + g, y - g, 1.2f * k, c);
            limb(x, y - g * 1.4f, x, y - g * 1.4f, 1.0f * k, c);
        }
    }
}

static void draw_ground(uint32_t r, const lane_t *l, uint32_t light)
{
    const uint16_t lit = mix(RACE_RGB[r], C_WHITE, 12);
    float px = (float)RACE_PX[r];
    int32_t x, y, was = -99;
    for (x = 0; x < 240; x++) {
        /* a step begins a little before its note, so the runner's foot is on it */
        float f = l->at + ((float)(x - RACER_X) + (r == RACE_RUNNER ? 7.0f : 0.0f)) / px;
        int32_t top, fk, world = x - RACER_X + l->scroll;
        uint16_t *p = &cv_px[x];
        if (r == RACE_BIRD) {            /* the tops of the clouds */
            int32_t in = (world + 240) % 32 - 16;
            top = l->h - (int32_t)(between(l, 2.0f, 20.0f) + 0.022f * (float)(256 - in * in) * l->k);
            for (y = top; y < l->h; y++)
                p[y * 240] = race_ground[r][clamp((y - top) * 3, 0, 31)];
            continue;
        }
        if (r == RACE_MOLE) {            /* grass, and the tunnel the mole leaves */
            cv_rect(x, 0, 1, 2 + ((world + 2400) * 7 % 5 < 2), RGB(90, 190, 70));
            if (x <= RACER_X + (int32_t)(12.0f * l->k)) {
                int32_t mid = (int32_t)lane_y(r, l, f), half = (int32_t)(8.5f * l->k) + ((world + 2400) / 3 * 5 % 3 == 0);
                for (y = mid - half < 4 ? 4 : mid - half; y <= mid + half && y < l->h; y++)
                    p[y * 240] = race_ground[r][clamp((y - mid + half) * 2, 0, 31)];
            }
            continue;
        }
        fk = f < -2.0f ? -2 : (int32_t)(f + 2.0f) - 2;
        top = (int32_t)lane_y(r, l, f);
        for (y = top < 0 ? 0 : top; y < l->h; y++)
            p[y * 240] = race_ground[r][clamp((y - top) * 32 / 40, 0, 31)];
        if (r == RACE_RUNNER) {
            uint16_t c = fk == 0 ? mix(RGB(255, 190, 130), lit, light >> 3) : RGB(255, 190, 130);
            cv_rect(x, top, 1, (fk == 0 && light > 90u ? 3 : 2) + (l->big > 0.5f), c);
            for (y = top + 10; y < l->h; y += 8)              /* the bricks' joints */
                cv_rect(x, y, 1, 1, RGB(96, 36, 66));
            if (fk != was && was != -99)
                cv_rect(x, top + 3, 1, l->h, RGB(96, 36, 66));
            was = fk;
        } else if (r == RACE_CAR) {
            cv_rect(x, top, 1, l->big > 0.5f ? 3 : 2, (world + 2400) / 8 & 1 ? C_WHITE : RGB(230, 40, 50));      /* the kerb */
            if ((world + 2400) % 24 < 13)
                cv_rect(x, top + 8, 1, 2, RGB(240, 220, 120));
        } else {
            cv_rect(x, top, 1, 2, RGB(215, 248, 255));                        /* foam, and lines of light deeper */
            cv_rect(x, top + 2, 1, 1, RGB(110, 205, 230));
            if ((world / 2 + 9600) % 22 < 9)
                cv_rect(x, top + 10, 1, 1, RGB(100, 200, 230));
        }
    }
}

static void centred(int32_t x, int32_t y, const char *s, uint16_t c) { cv_text(x - text_w(&FONT_XS, s) / 2, y, &FONT_XS, s, c); }

/* the picked racer's settings, each a quarter of the screen: KNOB1 .. KNOB4 */
static void draw_panel(uint32_t r, const lane_t *l)
{
    const racer_t *s = &song.racer[r];
    const uint16_t ink = RGB(24, 20, 50);
    int32_t y = l->h - PANEL_H, i;
    cv_rect(0, y, 240, PANEL_H, RACE_RGB[r]);
    for (i = 1; i < 4; i++)
        cv_rect(60 * i, y, 1, PANEL_H, mix(RACE_RGB[r], ink, 12));
    centred(30, y, RACE_SOUND_NAME[s->sound % NINST], ink);
    for (i = 0; i < LOUD_MAX; i++)       /* the loudness, a bar a step */
        cv_rect(70 + 4 * i, y + 12 - i, 3, 1 + i, i < s->loud ? ink : mix(RACE_RGB[r], ink, 7));
    centred(150, y, PAT_NAME[s->pat % NPATS], ink);
    centred(210, y, RACE_SPEED_NAME[s->speed % NRSPEEDS], ink);
}

/* the last message, over the water or the earth, right of the racers; at the top while the mole's settings are there */
static void race_msg(uint32_t now, int32_t top)
{
    int32_t w, x, y = (ui.racer == RACE_MOLE ? 6 : 206) - top;
    if (!ui.msg_until || now >= ui.msg_until)
        return;
    w = 20 + text_w(&FONT_B, ui.msg[0]) + (ui.msg[1][0] ? 8 + text_w(&FONT_B, ui.msg[1]) : 0);
    cv_rect(236 - w, y, w, 28, RGB(6, 14, 60));
    x = cv_text(246 - w, y + 6, &FONT_B, ui.msg[0], C_WHITE);
    cv_text(x + 8, y + 6, &FONT_B, ui.msg[1], RGB(255, 226, 70));
}

static void draw_race(void)
{
    static uint32_t seen[NRACERS];
    static float open[NRACERS];                               /* how far each lane is opened, 0..1; 1 in all */
    uint32_t r;
    int32_t x, y, top = 0, h[NRACERS];
    float pos = play.race_pos, sum = 0.0f;                    /* one moment for all the lanes */
    for (r = 0; r < NRACERS; r++) {
        uint32_t n = play.race_hits[r];
        ui.race_flash[r] = n != seen[r] ? 255u : (uint8_t)(ui.race_flash[r] - (ui.race_flash[r] + 5u) / 6u);
        seen[r] = n;
        open[r] += ((ui.racer == r ? 1.0f : 0.0f) - open[r]) * 0.4f;
        sum += open[r];
    }
    for (r = 0; r < NRACERS; r++)                             /* (the first time they start from 0) */
        open[r] = sum > 0.05f ? open[r] / sum : ui.racer == r ? 1.0f : 0.0f;
    for (sum = 0.0f, r = 0; r < NRACERS; r++) {               /* whole pixels that make up the whole screen */
        sum += LANE_H + LANE_H * open[r];
        h[r] = clamp(r == NRACERS - 1u ? 240 - top : (int32_t)(sum + 0.5f) - top, LANE_H, 2 * LANE_H);
        top += h[r];
    }
    for (top = 0, r = 0; r < NRACERS; top += h[r++]) {
        lane_t l;
        lane_now(r, pos, h[r], &l);
        cv_begin(240, (uint32_t)l.h, C_BLACK);
        for (y = 0; y < l.h; y++)
            for (x = 0; x < 240; x++)
                cv_px[y * 240 + x] = race_sky[r][clamp((y * 32 + (((x ^ y) & 1) * 2 + (y & 1)) * 16) / (l.h - 6), 0, 31)];
        draw_far(r, &l);
        draw_ground(r, &l, ui.race_flash[r]);
        draw_notes(r, &l, ui.race_flash[r]);
        switch (r) {
        case RACE_BIRD:
            draw_flapper(&l, ui.race_flash[r]);
            break;
        case RACE_RUNNER:
            draw_runner(&l);
            break;
        case RACE_CAR:
            draw_car(&l, ui.race_flash[r]);
            break;
        case RACE_BOAT:
            draw_boat(&l, ui.race_flash[r]);
            break;
        default:
            draw_mole(&l, ui.race_flash[r]);
            break;
        }
        if (l.big > 0.9f) {
            draw_panel(r, &l);
        } else if (l.big < 0.1f) {                            /* the others: just the speed, or that it is silent, in the corner */
            const char *s = song.racer[r].loud ? RACE_SPEED_NAME[song.racer[r].speed % NRSPEEDS] : "MUTE";
            int32_t w = text_w(&FONT_XS, s) + 8;
            cv_rect(237 - w, 4, w, 14, RGB(24, 20, 50));
            cv_text(241 - w, 3, &FONT_XS, s, C_WHITE);
        }
        if (r)
            cv_rect(0, 0, 240, 1, RGB(16, 12, 34));
        race_msg(plat_ms(), top);
        cv_blit(0, (uint32_t)top);
        input();
    }
}
