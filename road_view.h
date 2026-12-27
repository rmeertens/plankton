/* SPDX-License-Identifier: MPL-2.0 */
/* The road's picture and its controls (Frogbeat): four lanes, one for each sixteenth of a beat, from the bottom up. A frog
 * crosses in a beat and lands in each lane on its sixteenth; a drum in the loop is a car that passes the middle of that lane
 * just then, so the frog looks ahead and goes round it. At the top four lily pads, a beat of the bar each. At the foot the
 * picked drum's settings (KNOB1 .. KNOB4) and the loop, a row a bar. In app.c, by its canvas. */
#pragma once

#define NLANES 4
#define LANE_TALL 40
#define ROAD_TOP 22                      /* above it the pond, below it the grass */
#define ROAD_END (ROAD_TOP + NLANES * LANE_TALL)
#define FOOT_Y 202                       /* the settings, and under them the loop */
#define LOOP_Y 218
#define MID_X 120.0f                     /* where a car is as it sounds */
#define CAR_WAY 200.0f                   /* pixels a car goes in a beat */
#define JAM 170.0f                       /* the longest that cars of one sixteenth may be, together */
#define FROG_COLS 13                         /* where the frog can be, 16 pixels apart */
#define COL_X(c) (MID_X + 16.0f * ((float)(c) - 6.0f))
#define PAD_X(beat) (48.0f + 48.0f * (float)(beat))
#define NFRESH 8
#define START (-0.125f)                  /* the frog sets off this much of a beat before it */

static const char *const DRUM_NAME[NDRUMS] = {"KICK", "SNARE", "CLAP", "HAT", "OPEN", "TOM", "BELL", "SHAKE"};
static const uint16_t DRUM_RGB[NDRUMS] = {RGB(255, 96, 64), RGB(110, 170, 255), RGB(255, 214, 40), RGB(70, 240, 230),
                                          RGB(250, 250, 250), RGB(120, 235, 110), RGB(255, 140, 210), RGB(200, 150, 255)};
static const uint8_t CAR_LEN[NDRUMS] = {56, 38, 36, 22, 40, 52, 34, 20};         /* truck, sports car, taxi, scooter, convertible, bus, ice cream van, bicycle */
static const uint8_t KEY_DRUM[27] = {0, 255, 1, 255, 2, 255, 3, 4, 255, 5, 255, 6, 7, 255, 8, 255, 9, 255, 10, 11, 255, 12, 255, 13, 14, 255, 15};

/* a crossing of the frog's, planned as it sets off. Crossing n lands in the lowest lane on beat n */
typedef struct {
    uint32_t n;
    uint8_t col[NLANES];
    uint8_t hit;                         /* the lane where a car gets it; NLANES: none */
} way_t;

static struct {
    way_t way[2];                        /* by the crossing's lowest bit */
    uint32_t home;                       /* a bit for each beat of this bar whose frog is over */
    uint32_t bar;
    float pos;
    uint32_t hits[NDRUMS];
    uint8_t flash[NDRUMS];
    struct { uint32_t step; uint8_t drum; uint32_t at; } fresh[NFRESH];         /* just played: cars, but the frog lets them pass */
    uint32_t nfresh;
    uint8_t other[FROG_STEPS], has_other;    /* the loop before the last shuffle or clearing */
    uint8_t cursor;                      /* the sixteenth that SEL changes */
    uint8_t rec;                         /* keys make cars */
} rv;

/* ---------------------------------------------------------------- controls --- */
static void road_keep(void)
{
    uint32_t i;
    for (i = 0; i < FROG_STEPS; i++)
        rv.other[i] = song.frog_hit[i];
    rv.has_other = 1;
    ui.dirty = 1;
}

static int road_rec(void) { return rv.rec; }

static int road_shuffled(void) { return rv.has_other; }

static void swap_road(void)
{
    uint32_t i;
    for (i = 0; i < FROG_STEPS; i++) {
        uint8_t a = song.frog_hit[i];
        song.frog_hit[i] = rv.other[i];
        rv.other[i] = a;
    }
}

/* a beat: how likely each drum is on each sixteenth of a bar, 0 .. 9. The bars are alike, but for the end of the last one */
static void shuffle_road(void)
{
    static const char *const ODDS[NDRUMS] = {
        "9010002083300020", "0000900100009001", "0000200000003000", "8283828382838283",
        "0010001000200030", "0000000000100012", "0020010000200100", "0202020202020202"};
    uint32_t i, d, on = 0x1Bu, len = frog_len(&song);           /* kick, snare, hats, always; the others by chance */
    road_keep();
    ui.seed ^= plat_ms() * 2654435761u + 1u;
    if (!ui.seed)
        ui.seed = 1;
    for (d = 0; d < NDRUMS; d++)
        if ((rnd() >> 9) % 5u < 2u)
            on |= 1u << d;
    for (i = 0; i < FROG_STEPS; i++) {
        uint32_t bits = 0;
        for (d = 0; d < NDRUMS; d++)
            if (on >> d & 1u && (rnd() >> 9) % 9u < (uint32_t)(ODDS[d][i & 15u] - '0'))
                bits |= 1u << d;
        if (bits >> DR_HAT & 1u && bits >> DR_OPEN & 1u)
            bits &= ~(1u << DR_HAT);
        if (i >= 16u && (i % len < len - 4u))
            bits = song.frog_hit[i & 15u];
        song.frog_hit[i] = (uint8_t)bits;
    }
}

static void clear_road(uint32_t drums, const char *what)
{
    uint32_t i;
    road_keep();
    for (i = 0; i < FROG_STEPS; i++)
        song.frog_hit[i] &= (uint8_t)~drums;
    app_say(what, "CLEARED");
}

static void road_play(uint32_t d, uint32_t step)
{
    uint32_t i = fctl.w & 15u;
    fctl.drum[i] = (uint8_t)d;
    fctl.step[i] = step;
    fctl.w++;
}

/* the lower eight white keys play the drums, and put a car where they are played; the upper eight take that drum's cars away */
static void road_key(uint32_t k)
{
    uint32_t d = KEY_DRUM[k % 27u], step;
    if (d == 255u)
        return;
    ui.drum = (uint8_t)(d % NDRUMS);
    if (d >= NDRUMS) {
        clear_road(1u << ui.drum, DRUM_NAME[ui.drum]);
        return;
    }
    if (!ctl.running || !rv.rec) {
        road_play(d, NO_STEP);
        return;
    }
    step = frog_nearest(&song, frogs.pos);
    road_play(d, step);                  /* (told first, so that the loop does not play it again) */
    if (song.frog_hit[step % frog_len(&song)] >> d & 1u)
        return;
    rv.fresh[rv.nfresh % NFRESH].step = step;
    rv.fresh[rv.nfresh % NFRESH].drum = (uint8_t)d;
    rv.fresh[rv.nfresh % NFRESH].at = plat_ms();
    rv.nfresh++;
    song.frog_hit[step % frog_len(&song)] |= (uint8_t)(1u << d);
    ui.dirty = 1;
}

static void road_bars(int32_t e)
{
    static const char *const N[3] = {"1 BAR", "2 BARS", "4 BARS"};
    int32_t want = clamp(song.frog_bars + e, 0, 2);
    while (song.frog_bars < want) {      /* longer: new bars that are empty repeat the ones there are */
        uint32_t i, len = frog_len(&song), any = 0;
        for (i = 0; i < len; i++)
            any |= song.frog_hit[len + i];
        for (i = 0; !any && i < len; i++)
            song.frog_hit[len + i] = song.frog_hit[i];
        song.frog_bars++;
    }
    song.frog_bars = (uint8_t)want;
    rv.cursor = (uint8_t)(rv.cursor % frog_len(&song));
    ui.dirty = 1;
    app_say("LOOP", N[want]);
}

/* a button that does something else here; 0: the same as elsewhere */
static int road_button(uint32_t b)
{
    switch (b) {
    case B_SEL:
        song.frog_hit[rv.cursor] ^= (uint8_t)(1u << ui.drum);
        ui.dirty = 1;
        if (song.frog_hit[rv.cursor] >> ui.drum & 1u && !ctl.running)
            road_play(ui.drum, NO_STEP);
        return 1;
    case B_REC:
        rv.rec = !rv.rec;
        app_say("KEYS", rv.rec ? "MAKE CARS" : "JUST PLAY");
        return 1;
    case B_OCTDN:
        road_bars(-1);
        return 1;
    case B_OCTUP:
        road_bars(1);
        return 1;
    case B_ARP:
        if (!(plat_buttons() >> B_GLO & 1u))
            return 0;
        clear_road(0xFFu, "ROAD");
        return 1;
    default:
        return 0;
    }
}

/* 0: the same as elsewhere */
static int road_knob(uint32_t k, int32_t e)
{
    static const char *const KIT_NAME[NKITS] = {"STUDIO", "ELECTRO", "JUNGLE"}, *const SWING_NAME[FROG_SWING + 1] = {"OFF", "LIGHT", "FULL"};
    static const char *const CLICK_NAME[NCLICKS] = {"WHEN EMPTY", "ON", "OFF"};
    uint32_t d = ui.drum, len = frog_len(&song);
    char t[12];
    switch (k) {
    case EN_SELECT:                      /* (nothing that is saved) */
        rv.cursor = (uint8_t)(((int32_t)rv.cursor + e % (int32_t)len + (int32_t)len) % (int32_t)len);
        return 1;
    case EN_K1:
        song.frog_tune[d] = (int8_t)clamp(song.frog_tune[d] + e, -FROG_TUNE, FROG_TUNE);
        road_play(d, NO_STEP);
        break;
    case EN_K2:
        song.frog_loud[d] = (uint8_t)clamp(song.frog_loud[d] + e, 0, LOUD_MAX);
        int_text(song.frog_loud[d], t);
        app_say("LOUDNESS", t);
        ui.msg_until = 0;                /* (the foot shows it) */
        road_play(d, NO_STEP);
        break;
    case EN_K3:
        song.frog_click = (uint8_t)((song.frog_click + e % NCLICKS + NCLICKS) % NCLICKS);
        app_say("METRONOME", CLICK_NAME[song.frog_click]);
        break;
    case EN_K4:
        road_bars(e);
        break;
    case EN_PRESET:
        song.frog_kit = (uint8_t)((song.frog_kit + e % NKITS + NKITS) % NKITS);
        app_say("KIT", KIT_NAME[song.frog_kit]);
        break;
    default:
        if (!(plat_buttons() >> B_GLO & 1u))
            return 0;
        song.frog_swing = (uint8_t)clamp(song.frog_swing + e, 0, FROG_SWING);
        app_say("SWING", SWING_NAME[song.frog_swing]);
        break;
    }
    ui.dirty = 1;
    return 1;
}

/* below: bright as a drum sounds, dim the picked one; above: dim when that drum has cars */
static void road_leds(uint32_t *lit, uint32_t *mid)
{
    uint32_t k, i, all = 0;
    for (i = 0; i < frog_len(&song); i++)
        all |= song.frog_hit[i];
    for (k = 0; k < 27u; k++) {
        uint32_t d = KEY_DRUM[k];
        if (d < NDRUMS && rv.flash[d] > 120u)
            *lit |= 1u << k;
        if (d < NDRUMS ? d == ui.drum : d != 255u && all >> (d - NDRUMS) & 1u)
            *mid |= 1u << k;
    }
}

/* ----------------------------------------------------------------- traffic --- */
static uint32_t cars_at(uint32_t step) { return song.frog_hit[step % frog_len(&song)]; }

static uint32_t fresh_at(uint32_t step)
{
    uint32_t i, bits = 0;
    for (i = 0; i < NFRESH && i < rv.nfresh; i++)
        if (rv.fresh[i].step == step)
            bits |= 1u << rv.fresh[i].drum;
    return bits;
}

static float cars_long(uint32_t bits)
{
    uint32_t d;
    float len = -3.0f;
    for (d = 0; d < NDRUMS; d++)
        len += bits >> d & 1u ? (float)CAR_LEN[d] + 3.0f : 0.0f;
    return len;
}

static float lane_beat(uint32_t lane) { return (float)frog_tick(&song, lane) / (float)RACE_PPQ; }

/* is there a car over that place while the frog of crossing n sits in the lane */
static int busy(uint32_t n, uint32_t lane, float x)
{
    int32_t b;
    for (b = -1; b <= 1; b++) {
        uint32_t step = 4u * (n + (uint32_t)b) + lane, bits;
        float from, to, half;
        if (b < 0 && !n)
            continue;
        bits = cars_at(step) & ~fresh_at(step);
        if (!bits)
            continue;
        half = 0.5f * fm_minf(cars_long(bits), JAM) + 9.0f;
        from = MID_X + CAR_WAY * (lane & 1u ? 1.0f : -1.0f) * (float)b;          /* (odd lanes go to the left) */
        to = from + CAR_WAY * (lane & 1u ? -0.09f : 0.09f);
        if (x > fm_minf(from, to) - half && x < fm_maxf(from, to) + half)
            return 1;
    }
    return 0;
}

/* the best way over: clear of the cars if it can be, near the middle, in short hops. From the top lane back */
static void plan(uint32_t n, way_t *w)
{
    int32_t cost[NLANES][FROG_COLS], c, k, lane, best = 0;
    uint8_t next[NLANES][FROG_COLS];
    for (lane = NLANES - 1; lane >= 0; lane--)
        for (c = 0; c < FROG_COLS; c++) {
            int32_t off = c < 6 ? 6 - c : c - 6, least = 1 << 20;
            next[lane][c] = (uint8_t)c;
            for (k = c - 4; lane < NLANES - 1 && k <= c + 4; k++) {
                int32_t v;
                if (k < 0 || k >= FROG_COLS)
                    continue;
                v = cost[lane + 1][k] + 2 * (k < c ? c - k : k - c);
                if (v < least) {
                    least = v;
                    next[lane][c] = (uint8_t)k;
                }
            }
            cost[lane][c] = (lane < NLANES - 1 ? least : 0) + 3 * off + (busy(n, (uint32_t)lane, COL_X(c)) ? 5000 : 0) +
                            ((n * 2654435761u >> (8 + lane) & 1u) ? c > 6 : c < 6);       /* not always the same side */
        }
    for (c = 1; c < FROG_COLS; c++)
        if (cost[0][c] < cost[0][best])
            best = c;
    w->n = n;
    w->hit = NLANES;
    for (lane = 0; lane < NLANES; best = next[lane][best], lane++) {
        w->col[lane] = (uint8_t)best;
        if (w->hit == NLANES && busy(n, (uint32_t)lane, COL_X(best)))
            w->hit = (uint8_t)lane;
    }
}

static void road_moved(float pos)
{
    uint32_t i, beat = (uint32_t)pos / RACE_PPQ, n;
    float t = pos / (float)RACE_PPQ;
    if (pos < rv.pos) {                  /* back at the start */
        rv.way[0].n = rv.way[1].n = NO_STEP;
        rv.home = rv.bar = rv.nfresh = 0;
    }
    rv.pos = pos;
    if (beat / 4u != rv.bar) {
        rv.bar = beat / 4u;
        rv.home = 0;
    }
    for (i = 0; i < 2u; i++) {
        n = beat + i;
        if ((i && t - (float)n < START) || (rv.way[n & 1u].n == n && ctl.running))
            continue;
        if (!i && rv.way[n & 1u].n == n && t - (float)n > 0.1f)
            continue;                    /* (stopped: it does not leave the way it is on) */
        plan(n, &rv.way[n & 1u]);
    }
    if (beat && rv.way[(beat - 1u) & 1u].n == beat - 1u && rv.way[(beat - 1u) & 1u].hit == NLANES && beat % 4u)
        rv.home |= 1u << ((beat - 1u) % 4u);
    for (i = 0; i < NDRUMS; i++) {
        uint32_t h = frogs.hits[i];
        rv.flash[i] = h != rv.hits[i] ? 255u : (uint8_t)(rv.flash[i] - (rv.flash[i] + 4u) / 5u);
        rv.hits[i] = h;
    }
}

/* ---------------------------------------------------------------- pictures --- */
/* a car's piece: a to a + w from its back, b down from its middle */
typedef struct { float x; int32_t y, len, dir; } car_t;
static void plate(const car_t *c, int32_t a, int32_t b, int32_t w, int32_t h, uint16_t col)
{
    int32_t x = (int32_t)c->x;
    cv_rect(c->dir > 0 ? x + a : x + c->len - a - w, c->y + b, w, h, col);
}

static void hull(const car_t *c, int32_t a, int32_t w, int32_t half, uint16_t col)       /* with its corners off */
{
    plate(c, a, 1 - half, w, 2 * half - 2, col);
    plate(c, a + 1, -half, w - 2, 2 * half, col);
}

static void draw_car_of(uint32_t d, float x, int32_t y, int32_t dir, uint32_t light)
{
    const uint16_t dark = RGB(24, 26, 40), glass = RGB(60, 90, 130), lamp = RGB(255, 246, 170), grey = RGB(190, 196, 208);
    uint16_t c = mix(DRUM_RGB[d], C_WHITE, light >> 4);
    car_t k = {x, y, CAR_LEN[d], dir};
    int32_t i, len = k.len;
    if (x > 240.0f || x + (float)len < 0.0f || y < -20 || y > STRIP + 20)
        return;
    if (d == DR_HAT || d == DR_SHAKE) {  /* two wheels, and who is on them */
        plate(&k, 0, -1, len, 3, dark);
        plate(&k, 4, -2, len - 9, 5, d == DR_HAT ? c : grey);
        plate(&k, len - 6, -6, 2, 13, grey);
        plate(&k, len / 2 - 5, -5, 7, 11, d == DR_HAT ? RGB(250, 120, 60) : c);
        plate(&k, len / 2 - 3, -3, 6, 7, d == DR_HAT ? c : RGB(255, 235, 90));
        if (d == DR_HAT)
            plate(&k, len - 2, -1, 2, 3, lamp);
        return;
    }
    for (i = 0; i < 2; i++) {            /* the wheels, just out from under it */
        plate(&k, 6, i ? 11 : -13, 8, 2, dark);
        plate(&k, len - 14, i ? 11 : -13, 8, 2, dark);
    }
    switch (d) {
    case DR_KICK:                        /* a truck */
        hull(&k, 0, 38, 12, grey);
        for (i = 4; i < 36; i += 6)
            plate(&k, i, -10, 1, 20, RGB(140, 146, 160));
        plate(&k, 38, -4, 3, 8, dark);
        hull(&k, 40, 16, 11, c);
        plate(&k, 49, -9, 4, 18, glass);
        break;
    case DR_SNARE:                       /* a sports car, striped */
        hull(&k, 0, len, 11, c);
        plate(&k, 0, -4, len, 2, C_WHITE);
        plate(&k, 0, 2, len, 2, C_WHITE);
        plate(&k, 10, -8, 14, 16, glass);
        plate(&k, 12, -7, 8, 14, c);
        plate(&k, 0, -11, 3, 22, dark);
        break;
    case DR_CLAP:                        /* a taxi */
        hull(&k, 0, len, 11, c);
        plate(&k, 7, -8, 20, 16, glass);
        plate(&k, 11, -8, 11, 16, c);
        for (i = 0; i < 4; i++)
            plate(&k, 14 + 3 * (i & 1), -6 + 3 * i, 3, 3, dark);
        break;
    case DR_OPEN:                        /* its roof down, two in it */
        hull(&k, 0, len, 11, c);
        plate(&k, 9, -8, 17, 16, RGB(170, 50, 60));
        plate(&k, 26, -8, 3, 16, glass);
        plate(&k, 14, -6, 5, 5, RGB(255, 214, 170));
        plate(&k, 14, 2, 5, 5, RGB(120, 70, 40));
        break;
    case DR_TOM:                         /* a bus */
        hull(&k, 0, len, 12, c);
        plate(&k, 5, -10, 38, 2, glass);
        plate(&k, 5, 8, 38, 2, glass);
        plate(&k, 10, -4, 10, 8, mix(c, dark, 10));
        plate(&k, 28, -4, 10, 8, mix(c, dark, 10));
        plate(&k, 46, -9, 4, 18, glass);
        break;
    default:                             /* an ice cream van */
        hull(&k, 0, len, 11, C_WHITE);
        plate(&k, 0, -11, 24, 4, c);
        plate(&k, 0, 7, 24, 4, c);
        plate(&k, 26, -8, 4, 16, glass);
        plate(&k, 6, -4, 12, 8, RGB(214, 150, 80));
        plate(&k, 9, -3, 7, 6, c);
        break;
    }
    plate(&k, len - 2, -9, 2, 4, lamp);
    plate(&k, len - 2, 5, 2, 4, lamp);
}

static void draw_lane(uint32_t lane, float pos, int32_t top)
{
    int32_t y = ROAD_END - LANE_TALL * (int32_t)lane - LANE_TALL / 2 - top, dir = lane & 1u ? -1 : 1;
    uint32_t beat = (uint32_t)pos / RACE_PPQ, b, d;
    if (y < -LANE_TALL || y > STRIP + LANE_TALL)
        return;
    for (b = beat > 2u ? beat - 2u : 0u; b <= beat + 2u; b++) {
        uint32_t step = 4u * b + lane, bits = cars_at(step), now = fresh_at(step) & bits;
        float x = MID_X + CAR_WAY * (float)dir * (pos - (float)frog_tick(&song, step)) / (float)RACE_PPQ, all = cars_long(bits), k, at;
        if (!bits)
            continue;
        k = all > JAM ? JAM / all : 1.0f;                  /* too many: bumper on bumper */
        at = -0.5f * all * k;
        for (d = 0; d < NDRUMS; d++) {
            float len = (float)CAR_LEN[d];
            if (!(bits >> d & 1u))
                continue;
            if (!(now >> d & 1u && (float)frog_tick(&song, step) > pos))       /* (one just played is not on its way: it is there) */
                draw_car_of(d, dir > 0 ? x + at : x - at - len, y, dir, b == beat || b == beat + 1u ? rv.flash[d] : 0u);
            at += (len + 3.0f) * k;
        }
    }
}

/* the frog from above, its head up the screen; up: how high it jumps 0..1, turn: how much to the right it goes */
static void draw_frog(float x, float y, float up, float turn, int32_t top)
{
    const uint16_t skin = RGB(110, 225, 70), deep = RGB(40, 140, 50), eye = RGB(250, 255, 210);
    float ux = fm_clampf(turn, -0.7f, 0.7f), uy = -fm_sqrtf(1.0f - ux * ux), leg = 5.0f + 9.0f * up;
    frame_t f = {x, y - (float)top - 7.0f * up, ux, uy, 1.0f + 0.22f * up};
    int32_t i;
    if (f.y < -34.0f || f.y > STRIP + 34.0f)
        return;
    if (up > 0.05f)                      /* its shadow */
        limb(x + 3.0f, y - (float)top + 5.0f, x + 3.0f, y - (float)top + 9.0f, 6.0f, RGB(26, 28, 38));
    for (i = -1; i <= 1; i += 2) {
        float s = (float)i;
        part(&f, -4.0f, 5.0f * s, -3.0f - 0.6f * leg, 9.0f * s - 3.0f * s * up, 2.2f, deep);                       /* the legs */
        part(&f, -3.0f - 0.6f * leg, 9.0f * s - 3.0f * s * up, -4.0f - leg, 6.5f * s, 1.7f, deep);
        part(&f, 4.0f, 5.0f * s, 6.0f + 4.0f * up, 9.0f * s - 2.0f * s * up, 1.7f, deep);                          /* the arms */
    }
    part(&f, -4.0f, 0.0f, 3.0f, 0.0f, 6.4f, skin);
    part(&f, 5.0f, 0.0f, 6.5f, 0.0f, 4.6f, skin);
    part(&f, -7.0f, 0.0f, 1.0f, 0.0f, 1.2f, RGB(190, 250, 120));
    for (i = -1; i <= 1; i += 2) {
        float s = (float)i;
        part(&f, 6.5f, 4.4f * s, 6.5f, 4.4f * s, 2.7f, eye);
        part(&f, 7.6f, 4.6f * s, 7.6f, 4.6f * s, 1.3f, RGB(20, 30, 30));
    }
}

static void draw_flat(float x, float y, int32_t top)       /* it did try */
{
    const uint16_t c = RGB(110, 200, 80);
    int32_t i;
    y -= (float)top;
    if (y < -30.0f || y > STRIP + 30.0f)
        return;
    limb(x - 5.0f, y, x + 5.0f, y, 7.0f, c);
    for (i = 0; i < 4; i++)
        limb(x, y, x + (i & 1 ? 15.0f : -15.0f), y + (i & 2 ? 8.0f : -8.0f), 1.8f, c);
    for (i = -1; i <= 1; i += 2) {       /* two crosses for eyes */
        float e = x + 5.0f * (float)i;
        limb(e - 2.0f, y - 5.0f, e + 2.0f, y - 1.0f, 0.7f, RGB(20, 30, 30));
        limb(e - 2.0f, y - 1.0f, e + 2.0f, y - 5.0f, 0.7f, RGB(20, 30, 30));
    }
}

/* crossing w at time t, in beats from its start */
static void draw_crossing(const way_t *w, float t, int32_t top)
{
    float x0 = COL_X(w->col[0]), y0 = 192.0f, x1 = x0, y1, t0 = START, t1 = 0.0f, rest = 0.0f, k;
    uint32_t lane = 0;
    y1 = (float)ROAD_END - 0.5f * LANE_TALL;
    while (lane < NLANES && t >= lane_beat(lane)) {        /* on from this lane */
        if (lane == w->hit) {
            draw_flat(COL_X(w->col[lane]), y1, top);
            return;
        }
        x0 = x1;
        y0 = y1;
        t0 = lane_beat(lane);
        rest = 0.08f;
        if (++lane < NLANES) {
            x1 = COL_X(w->col[lane]);
            y1 -= LANE_TALL;
            t1 = lane_beat(lane);
        } else {
            x1 = PAD_X(w->n % 4u);
            y1 = 11.0f;
            t1 = 1.0f;
        }
    }
    k = fm_clampf((t - t0 - rest) / fm_maxf(t1 - t0 - rest, 0.02f), 0.0f, 1.0f);
    draw_frog(x0 + (x1 - x0) * k, y0 + (y1 - y0) * k, 4.0f * k * (1.0f - k), k > 0.0f ? (x1 - x0) * (1.0f / 70.0f) : 0.0f, top);
}

/* the picked drum's settings, each a quarter of the screen: KNOB1 .. KNOB4; and the loop, a row a bar */
static void draw_foot(float pos, int32_t top)
{
    static const char *const CLICK_WORD[NCLICKS] = {"CLICK AUTO", "CLICK ON", "CLICK OFF"}, *const BARS[3] = {"1 BAR", "2 BARS", "4 BARS"};
    const uint16_t ink = RGB(24, 20, 50), c = DRUM_RGB[ui.drum], base = RGB(38, 40, 62), third = RGB(54, 58, 86);
    uint32_t len = frog_len(&song), i, d, at = frog_nearest(&song, pos) % len;
    int32_t y = FOOT_Y - top, h = 20 >> song.frog_bars, tune = song.frog_tune[ui.drum];
    char t[16], n[12];
    if (top + STRIP <= FOOT_Y)
        return;
    cv_rect(0, y, 240, 240 - FOOT_Y, ink);
    cv_rect(0, y, 240, PANEL_H, c);
    for (i = 1; i < 4u; i++)
        cv_rect(60 * (int32_t)i, y, 1, PANEL_H, mix(c, ink, 12));
    t[0] = 0;
    text_cat(t, DRUM_NAME[ui.drum]);
    if (tune) {
        int_text((uint32_t)(tune < 0 ? -tune : tune), n);
        text_cat(t, tune < 0 ? "-" : "+");
        text_cat(t, n);
    }
    centred(30, y, t, ink);
    for (i = 0; i < LOUD_MAX; i++)
        cv_rect(70 + 4 * (int32_t)i, y + 12 - (int32_t)i, 3, 1 + (int32_t)i, i < song.frog_loud[ui.drum] ? ink : mix(c, ink, 7));
    centred(150, y, CLICK_WORD[song.frog_click % NCLICKS], ink);
    centred(210, y, BARS[song.frog_bars % 3u], ink);
    if (pos > 0.0f && frog_tick(&song, frog_nearest(&song, pos)) > (uint32_t)pos)      /* the one sounding, not the one to come */
        at = (at + len - 1u) % len;
    for (i = 0; i < len; i++) {
        int32_t x = 15 * (int32_t)(i & 15u), yy = LOOP_Y + h * (int32_t)(i >> 4) - top;
        uint32_t bits = song.frog_hit[i];
        uint16_t back = i / 4u & 1u ? base : third;
        if (i == at)
            back = mix(back, C_WHITE, 14);
        cv_rect(x + 1, yy, 14, h - 1, bits >> ui.drum & 1u ? c : back);
        for (d = 0; d < NDRUMS; d++)     /* the others, a spot each in two rows of four */
            if (bits >> d & 1u && d != ui.drum)
                cv_rect(x + 2 + 3 * (int32_t)(d & 3u), yy + (d < 4u ? h / 2 : 0), 2, h / 2 - (h > 5), bits >> ui.drum & 1u ? ink : DRUM_RGB[d]);
        if (i == rv.cursor) {
            cv_rect(x, yy - 1, 16, 1, C_WHITE);
            cv_rect(x, yy + h - 1, 16, 1, C_WHITE);
            cv_rect(x, yy - 1, 1, h, C_WHITE);
            cv_rect(x + 15, yy - 1, 1, h, C_WHITE);
        }
    }
}

static void draw_road(void)
{
    static const char *const LANE_NAME[NLANES] = {"", "E", "&", "A"};
    static const uint8_t EDGE[5] = {0, ROAD_TOP + LANE_TALL, ROAD_TOP + 3 * LANE_TALL, ROAD_TOP + 5 * LANE_TALL, 240};         /* no strip ends in a lane: it would cut a car in two */
    uint32_t strip, i, now = plat_ms(), n;
    int32_t x, y;
    float pos = frogs.pos, t = pos / (float)RACE_PPQ;      /* one moment for the whole screen */
    char beat[2] = {(char)('1' + (uint32_t)t % 4u), 0};
    road_moved(pos);
    n = (uint32_t)t;
    for (strip = 0; strip < 4u; strip++) {
        int32_t top = EDGE[strip];
        cv_begin(240, (uint32_t)(EDGE[strip + 1u] - top), RGB(52, 54, 68));
        if (!strip) {                    /* the pond, and its lily pads */
            cv_rect(0, 0, 240, ROAD_TOP, RGB(28, 110, 170));
            for (i = 0; i < 12u; i++)
                cv_rect((int32_t)((i * 53u + now / 90u) % 250u) - 10, 3 + (int32_t)(i * 7u % 16u), 8, 1, RGB(90, 180, 220));
            for (i = 0; i < 4u; i++) {
                limb(PAD_X(i) - 5.0f, 11.0f, PAD_X(i) + 5.0f, 11.0f, 9.0f, i == n % 4u ? RGB(110, 210, 120) : RGB(40, 150, 90));
                if (rv.home >> i & 1u)
                    draw_frog(PAD_X(i), 11.0f, 0.0f, 0.0f, 0);
            }
            cv_rect(0, 0, 240, 2, RGB(250, 215, 60));      /* (the web page knows this world by it) */
        }
        cv_rect(0, ROAD_TOP - top, 240, 2, RGB(210, 210, 200));
        cv_rect(0, ROAD_END - 2 - top, 240, 2, RGB(210, 210, 200));
        for (i = 1; i < NLANES; i++)
            for (x = 4; x < 240; x += 24)
                cv_rect(x, ROAD_TOP + LANE_TALL * (int32_t)i - 1 - top, 13, 2, i == 2u ? RGB(250, 205, 70) : RGB(170, 172, 180));
        for (i = 0; i < NLANES; i++)     /* the count, on the road: 1 e & a */
            cv_text(5, ROAD_END - LANE_TALL * (int32_t)i - LANE_TALL / 2 - 8 - top, &FONT_B, i ? LANE_NAME[i] : beat, RGB(112, 116, 134));
        cv_rect(0, ROAD_END - top, 240, FOOT_Y - ROAD_END, RGB(70, 160, 60));
        for (x = 3, y = 0; x < 240; x += 9, y = (y + 7) % 13)
            cv_rect(x, ROAD_END + 3 + y - top, 1, 4, RGB(140, 215, 90));
        for (i = 0; i < 2u; i++)         /* a flat frog is under the cars, the others jump over what they must */
            if (rv.way[(n + i) & 1u].n == n + i && rv.way[(n + i) & 1u].hit < NLANES && t - (float)(n + i) >= lane_beat(rv.way[(n + i) & 1u].hit))
                draw_crossing(&rv.way[(n + i) & 1u], t - (float)(n + i), top);
        for (i = 0; i < NLANES; i++)
            draw_lane(i, pos, top);
        for (i = 0; i < NFRESH && i < rv.nfresh; i++) {    /* a car has come in */
            uint32_t age = now - rv.fresh[i].at, lane = rv.fresh[i].step & 3u, k;
            float cy = (float)(ROAD_END - LANE_TALL * (int32_t)lane - LANE_TALL / 2 - top), r = 16.0f + 0.07f * (float)age;
            if (age < 260u)
                for (k = 0; k < 8u; k++) {
                    float a = fm_sin_turns((float)k * 0.125f), b = fm_sin_turns((float)k * 0.125f + 0.25f);
                    limb(MID_X + r * a, cy + 0.8f * r * b, MID_X + (r + 6.0f) * a, cy + 0.8f * (r + 6.0f) * b, 1.2f, DRUM_RGB[rv.fresh[i].drum]);
                }
        }
        for (i = 0; i < 2u; i++) {
            const way_t *w = &rv.way[(n + i) & 1u];
            float at = t - (float)(n + i);
            if (w->n == n + i && at >= START && (w->hit == NLANES || at < lane_beat(w->hit)))
                draw_crossing(w, at, top);
        }
        draw_foot(pos, top);
        draw_msg(now, 0, top);
        cv_blit(0, (uint32_t)top);
        input();
    }
}

static void road_view_init(void)
{
    rv.way[0].n = rv.way[1].n = NO_STEP;
    rv.rec = 1;
}

#ifdef PLAT_HOST
static int road_expect(const char *what, int *got)
{
    uint32_t i, k, n;
    if (!strcmp(what, "drum"))
        *got = ui.drum;
    else if (!strcmp(what, "cursor"))
        *got = rv.cursor;
    else if (!strcmp(what, "clicks"))
        *got = (int)frogs.clicks;
    else if (!strcmp(what, "bars"))
        *got = 1 << song.frog_bars;
    else if (!strcmp(what, "cars"))      /* in the loop */
        for (*got = 0, i = 0; i < frog_len(&song); i++)
            for (k = 0; k < NDRUMS; k++)
                *got += song.frog_hit[i] >> k & 1;
    else if (!strncmp(what, "carsat", 6))            /* a sixteenth's, a bit each */
        *got = song.frog_hit[atoi(what + 6) % (int)FROG_STEPS];
    else if (!strncmp(what, "drumhits", 8))
        *got = (int)frogs.hits[atoi(what + 8) % NDRUMS];
    else if (!strncmp(what, "tune", 4) && what[4])
        *got = song.frog_tune[atoi(what + 4) % NDRUMS];
    else if (!strncmp(what, "drumloud", 8))
        *got = song.frog_loud[atoi(what + 8) % NDRUMS];
    else if (!strcmp(what, "click"))
        *got = song.frog_click;
    else if (!strcmp(what, "kit"))
        *got = song.frog_kit;
    else if (!strcmp(what, "swing"))
        *got = song.frog_swing;
    else if (!strcmp(what, "rec"))
        *got = rv.rec;
    else if (!strcmp(what, "squashed") || !strcmp(what, "dodges"))         /* of the next 16 crossings: run over; not straight up */
        for (*got = 0, n = 8; n < 24u; n++) {
            way_t w;
            plan(n, &w);
            if (what[0] == 's')
                *got += w.hit < NLANES;
            else
                *got += w.col[0] != 6u || w.col[1] != 6u || w.col[2] != 6u || w.col[3] != 6u;
        }
    else
        return 0;
    return 1;
}
#endif
