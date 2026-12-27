/* SPDX-License-Identifier: MPL-2.0 */
/* The road's picture and its controls (Frogbeat): four lanes, one for each beat of a bar, from the bottom up. A frog crosses
 * in a bar and lands in each lane on its beat; a drum in the loop is a car that passes the middle of its beat's lane as it
 * sounds, so the frog looks ahead, and sits or hops on the sixteenths to keep clear of it. At the top four lily pads, for the
 * last four bars. At the foot the picked drum's settings (KNOB1 .. KNOB4) and the loop, a row a bar. In app.c, by its canvas. */
#pragma once

#define NLANES 4
#define LANE_TALL 40
#define ROAD_TOP 22                      /* above it the pond, below it the grass */
#define ROAD_END (ROAD_TOP + NLANES * LANE_TALL)
#define FOOT_Y 202                       /* the settings, and under them the loop */
#define LOOP_Y 218
#define MID_X 120.0f                     /* where a car is as it sounds */
#define CAR_WAY 280.0f                   /* pixels a car goes in a beat */
#define JAM 170.0f                       /* the longest that cars of one sixteenth may be, together */
#define FROG_COLS 25                     /* where the frog can be, 8 pixels apart */
#define MID_COL (FROG_COLS / 2)
#define COL_X(c) (MID_X + 8.0f * (float)((int32_t)(c) - MID_COL))
#define HOP_COLS 10                      /* the farthest it hops sideways */
#define BAR_STEPS 16u
#define NO_WAY (1 << 28)
#define REST 0.05f                       /* beats it is on the ground between two hops */
#define PAD_X(bar) (48.0f + 48.0f * (float)(bar))
#define NFRESH 8
#define START (-0.25f)                   /* the frog sets off this much of a beat before the bar */

static const char *const DRUM_NAME[NDRUMS] = {"KICK", "SNARE", "CLAP", "HAT", "OPEN", "TOM", "BELL", "SHAKE"};
static const uint16_t DRUM_RGB[NDRUMS] = {RGB(255, 96, 64), RGB(110, 170, 255), RGB(255, 214, 40), RGB(70, 240, 230),
                                          RGB(250, 250, 250), RGB(120, 235, 110), RGB(255, 140, 210), RGB(200, 150, 255)};
static const uint8_t CAR_LEN[NDRUMS] = {46, 32, 32, 18, 34, 44, 30, 16};         /* truck, sports car, taxi, scooter, convertible, bus, ice cream van, bicycle */
static const uint8_t KEY_DRUM[27] = {0, 255, 1, 255, 2, 255, 3, 4, 255, 5, 255, 6, 7, 255, 8, 255, 9, 255, 10, 11, 255, 12, 255, 13, 14, 255, 15};

/* a crossing of the frog's, planned as it sets off. Crossing n is bar n's, and lands in the lowest lane on its first beat */
typedef struct {
    uint32_t n;
    uint8_t col[BAR_STEPS], lane[BAR_STEPS];               /* where it is on each sixteenth */
    uint16_t hops;                       /* a bit for each sixteenth it jumps off after, and does not sit out */
    uint8_t hit;                         /* the sixteenth where a car gets it; BAR_STEPS: none */
} way_t;

static struct {
    way_t way[2];                        /* by the crossing's lowest bit */
    uint32_t home;                       /* a bit for each of these four bars whose frog is over */
    uint32_t four;
    uint32_t loop;                       /* the loop the ways were planned for (loop_mark) */
    float pos;
    uint32_t hits[NDRUMS];
    uint8_t flash[NDRUMS];
    struct { uint32_t step; uint8_t drum; uint32_t at; } fresh[NFRESH];         /* just played: cars, but the frog lets them pass */
    uint32_t nfresh;
    uint8_t other[FROG_STEPS], has_other;    /* the loop before the last shuffle or clearing */
    uint8_t cursor;                      /* the sixteenth that SEL changes */
    uint8_t rec;                         /* REC: 0 up, 1 held, 2 held and used with a key */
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

static int road_rec(void)                                  /* its light: the picked drum has cars to take away */
{
    uint32_t i;
    for (i = 0; i < FROG_STEPS; i++)
        if (song.frog_hit[i] >> ui.drum & 1u)
            return 1;
    return 0;
}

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
static void make_beat(void)
{
    static const char *const ODDS[NDRUMS] = {
        "9010002083300020", "0000900100009001", "0000200000003000", "8283828382838283",
        "0010001000200030", "0000000000100012", "0020010000200100", "0202020202020202"};
    uint32_t i, d, on = 0x1Bu, len = frog_len(&song);           /* kick, snare, hats, always; the others by chance */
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

/* the lower eight white keys play the drums, and put a car where they are played; with REC held, and on the upper eight,
 * a key takes that drum's cars away */
static void road_key(uint32_t k)
{
    uint32_t d = KEY_DRUM[k % 27u], step;
    if (d == 255u)
        return;
    ui.drum = (uint8_t)(d % NDRUMS);
    if (d >= NDRUMS || plat_buttons() >> B_REC & 1u) {
        rv.rec = rv.rec ? 2 : 0;
        clear_road(1u << ui.drum, DRUM_NAME[ui.drum]);
        return;
    }
    if (!ctl.running) {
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

/* REC takes the picked drum's cars away as it is let go, unless it was held for a key */
static void road_rec_held(uint32_t btn)
{
    if (btn >> B_REC & 1u) {
        rv.rec = rv.rec ? rv.rec : 1;
        return;
    }
    if (rv.rec == 1u)
        clear_road(1u << ui.drum, DRUM_NAME[ui.drum]);
    rv.rec = 0;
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
        if (!(plat_buttons() >> B_GLO & 1u)) {
            ui.drum = (uint8_t)(((int32_t)d + e % NDRUMS + NDRUMS) % NDRUMS);
            if (!ctl.running)
                road_play(ui.drum, NO_STEP);
            return 1;
        }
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

static float step_beat(uint32_t step) { return (float)frog_tick(&song, step) / (float)RACE_PPQ; }        /* of its bar */

/* the cars of one bar: when each sixteenth's pass the middle, and how far they reach from their own; 0: none */
static struct { float at, half; } cars[BAR_STEPS];

static void look(uint32_t n)
{
    uint32_t i;
    for (i = 0; i < BAR_STEPS; i++) {
        uint32_t step = BAR_STEPS * n + i, bits = cars_at(step) & ~fresh_at(step);
        cars[i].at = step_beat(i);
        cars[i].half = bits ? 0.5f * fm_minf(cars_long(bits), JAM) + 7.0f : 0.0f;
    }
}

/* is there one over that place in a lane, from sixteenth i on for that many beats. (The lane's cars of other bars are far off) */
static int busy(uint32_t i, uint32_t lane, float x, float beats)
{
    uint32_t k;
    x = lane & 1u ? MID_X - x : x - MID_X;                 /* (odd lanes go to the left) */
    for (k = 4u * lane; k < 4u * lane + 4u; k++) {
        float at = CAR_WAY * (cars[i].at - cars[k].at);
        if (cars[k].half > 0.0f && x > at - cars[k].half && x < at + CAR_WAY * beats + cars[k].half)
            return 1;
    }
    return 0;
}

/* the best way over from sixteenth `from` on, where it is or is about to land: clear of the cars if it can be, each lane on
 * its beat or not far off it, near the middle, in few hops and short ones. Worked out from the last sixteenth back */
static void plan(uint32_t n, way_t *w, uint32_t from)
{
    static int32_t cost[BAR_STEPS + 1u][NLANES][FROG_COLS];
    static uint8_t next[BAR_STEPS][NLANES][FROG_COLS];     /* the column; | 64: a lane on; | 128: by a hop */
    int32_t c, k, best = 0;
    uint32_t i, lane;
    look(n);
    for (lane = 0; lane < NLANES; lane++)
        for (c = 0; c < FROG_COLS; c++)
            cost[BAR_STEPS][lane][c] = lane == NLANES - 1u ? 0 : NO_WAY;
    for (i = BAR_STEPS; i-- > 0u;)
        for (lane = 0; lane < NLANES; lane++) {
            float wait = (i + 1u < BAR_STEPS ? cars[i + 1u].at : 4.0f) - cars[i].at;
            uint32_t late = i >= 4u * lane + 4u ? i - 4u * lane - 3u : 4u * lane > i ? 4u * lane - i : 0u;
            int side = (int)(n * 2654435761u >> (8u + lane) & 1u);
            for (c = 0; c < FROG_COLS; c++) {
                int32_t off = c < MID_COL ? MID_COL - c : c - MID_COL, least = NO_WAY, v;
                next[i][lane][c] = (uint8_t)c;
                cost[i][lane][c] = NO_WAY;
                if (late > 2u || (!i && lane))
                    continue;
                for (k = c > HOP_COLS ? c - HOP_COLS : 0; k <= c + HOP_COLS && k < FROG_COLS; k++) {
                    int32_t far = k < c ? c - k : k - c;
                    v = cost[i + 1u][lane][k] + 6 + far;
                    if (v < least) {
                        least = v;
                        next[i][lane][c] = (uint8_t)(k | 128);
                    }
                    if (lane + 1u < NLANES && (v = cost[i + 1u][lane + 1u][k] + far) < least) {
                        least = v;
                        next[i][lane][c] = (uint8_t)(k | 192);
                    }
                }
                if (cost[i + 1u][lane][c] < least && !busy(i, lane, COL_X(c), wait)) {
                    least = cost[i + 1u][lane][c];
                    next[i][lane][c] = (uint8_t)c;
                }
                if (least < NO_WAY)
                    cost[i][lane][c] = least + off + 60 * (int32_t)late + (busy(i, lane, COL_X(c), REST) ? 5000 : 0) +
                                       (side ? c > MID_COL : c < MID_COL);       /* not always the same side */
            }
        }
    lane = 0;
    if (from) {
        best = w->col[from];
        lane = w->lane[from];
    } else {
        for (c = 1; c < FROG_COLS; c++)
            if (cost[0][0][c] < cost[0][0][best])
                best = c;
        w->hops = 0;
    }
    w->n = n;
    w->hit = BAR_STEPS;
    w->hops &= (uint16_t)((1u << from) - 1u);
    for (i = from; i < BAR_STEPS; i++) {
        uint32_t to = next[i][lane][best];
        w->col[i] = (uint8_t)best;
        w->lane[i] = (uint8_t)lane;
        if (w->hit == BAR_STEPS && busy(i, lane, COL_X(best), REST))
            w->hit = (uint8_t)i;
        w->hops |= (uint16_t)((to >> 7) << i);
        lane += to >> 6 & 1u;
        best = (int32_t)(to & 63u);
    }
}

/* a new beat, and one the frog can cross: in 8 tries nearly always */
static void shuffle_road(void)
{
    uint32_t tries, n, ok = 0;
    way_t w;
    road_keep();
    ui.seed ^= plat_ms() * 2654435761u + 1u;
    if (!ui.seed)
        ui.seed = 1;
    for (tries = 0; tries < 8u && !ok; tries++) {
        make_beat();
        for (ok = 1, n = 0; n < 1u << song.frog_bars; n++) {
            plan(n, &w, 0);
            ok &= w.hit == BAR_STEPS;
        }
    }
}

static uint32_t loop_mark(void)                            /* changes with the loop */
{
    uint32_t i, h = 2166136261u + song.frog_bars + 4u * song.frog_swing;
    for (i = 0; i < frog_len(&song); i++)
        h = (h ^ song.frog_hit[i]) * 16777619u;
    return h;
}

static void road_moved(float pos)
{
    uint32_t i, bar = (uint32_t)pos / RACE_BAR, n, mark = loop_mark();
    float t = pos / (float)RACE_PPQ;
    if (pos < rv.pos) {                  /* back at the start */
        rv.way[0].n = rv.way[1].n = NO_STEP;
        rv.home = rv.four = rv.nfresh = 0;
    }
    rv.pos = pos;
    if (bar / 4u != rv.four) {
        rv.four = bar / 4u;
        rv.home = 0;
    }
    for (i = 0; i < 2u; i++) {
        way_t *w = &rv.way[(bar + i) & 1u];
        float at = t - 4.0f * (float)(bar + i);
        n = bar + i;
        if (at < START)
            continue;
        if (w->n != n) {
            plan(n, w, 0);
        } else if (mark != rv.loop) {    /* other cars: another way, from where it lands next */
            uint32_t from = 0;
            while (from < BAR_STEPS && step_beat(from) <= at)
                from++;
            if (at < 0.0f || !ctl.running) {
                plan(n, w, 0);
            } else if (from < BAR_STEPS && w->hit >= from) {
                plan(n, w, from);
                w->hit = BAR_STEPS;      /* (cars put down around it: this once they do it no harm) */
            }
        }
    }
    rv.loop = mark;
    if (bar % 4u && rv.way[(bar - 1u) & 1u].n == bar - 1u && rv.way[(bar - 1u) & 1u].hit == BAR_STEPS)
        rv.home |= 1u << ((bar - 1u) % 4u);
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
        hull(&k, 0, 29, 12, grey);
        for (i = 4; i < 28; i += 6)
            plate(&k, i, -10, 1, 20, RGB(140, 146, 160));
        plate(&k, 29, -4, 3, 8, dark);
        hull(&k, 31, 15, 11, c);
        plate(&k, 39, -9, 4, 18, glass);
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
        plate(&k, 5, -10, 30, 2, glass);
        plate(&k, 5, 8, 30, 2, glass);
        plate(&k, 8, -4, 10, 8, mix(c, dark, 10));
        plate(&k, 23, -4, 10, 8, mix(c, dark, 10));
        plate(&k, 38, -9, 4, 18, glass);
        break;
    default:                             /* an ice cream van */
        hull(&k, 0, len, 11, C_WHITE);
        plate(&k, 0, -11, 21, 4, c);
        plate(&k, 0, 7, 21, 4, c);
        plate(&k, 23, -8, 4, 16, glass);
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
    uint32_t bar = (uint32_t)pos / RACE_BAR, i, d;
    if (y < -LANE_TALL || y > STRIP + LANE_TALL)
        return;
    for (i = 0; i < 12u; i++) {          /* its four sixteenths, in the last bar, this one and the next */
        uint32_t step = BAR_STEPS * (bar + i / 4u) + 4u * lane + i % 4u - BAR_STEPS, bits = cars_at(step), now = fresh_at(step) & bits;
        float x = MID_X + CAR_WAY * (float)dir * (pos - (float)frog_tick(&song, step)) / (float)RACE_PPQ, all = cars_long(bits), k, at;
        if (!bits || (!bar && i < 4u) || x < -150.0f || x > 390.0f)
            continue;
        k = all > JAM ? JAM / all : 1.0f;                  /* too many: bumper on bumper */
        at = -0.5f * all * k;
        for (d = 0; d < NDRUMS; d++) {
            float len = (float)CAR_LEN[d];
            if (!(bits >> d & 1u))
                continue;
            if (!(now >> d & 1u && (float)frog_tick(&song, step) > pos))       /* (one just played is not on its way: it is there) */
                draw_car_of(d, dir > 0 ? x + at : x - at - len, y, dir, x > 30.0f && x < 210.0f ? rv.flash[d] : 0u);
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
    float x0 = COL_X(w->col[0]), y0 = 192.0f, x1 = x0, y1 = (float)ROAD_END - 0.5f * LANE_TALL, t0 = START, t1 = 0.0f, k;
    uint32_t i = 0;
    while (i < BAR_STEPS && t >= step_beat(i))
        i++;
    if (i > w->hit) {
        draw_flat(COL_X(w->col[w->hit]), y1 - LANE_TALL * (float)w->lane[w->hit], top);
        return;
    }
    if (i) {                             /* on the ground at i - 1, and on from there */
        x0 = x1 = COL_X(w->col[i - 1u]);
        y0 = y1 = y1 - LANE_TALL * (float)w->lane[i - 1u];
        t0 = step_beat(i - 1u) + REST;
        t1 = i < BAR_STEPS ? step_beat(i) : 4.0f;
        if (i == BAR_STEPS) {
            x1 = PAD_X(w->n % 4u);
            y1 = 11.0f;
        } else if (w->hops >> (i - 1u) & 1u) {
            x1 = COL_X(w->col[i]);
            y1 = (float)ROAD_END - 0.5f * LANE_TALL - LANE_TALL * (float)w->lane[i];
        } else {
            t = t0;
        }
    }
    k = fm_clampf((t - t0) / fm_maxf(t1 - t0, 0.02f), 0.0f, 1.0f);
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
    static const char *const LANE_NAME[NLANES] = {"1", "2", "3", "4"};
    static const uint8_t EDGE[5] = {0, ROAD_TOP + LANE_TALL, ROAD_TOP + 3 * LANE_TALL, ROAD_TOP + 5 * LANE_TALL, 240};         /* no strip ends in a lane: it would cut a car in two */
    uint32_t strip, i, now = plat_ms(), n;
    int32_t x, y;
    float pos = frogs.pos, t = pos / (float)RACE_PPQ;      /* one moment for the whole screen */
    road_moved(pos);
    n = (uint32_t)pos / RACE_BAR;        /* the bar */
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
        for (i = 0; i < NLANES; i++)     /* the beats, on the road; this one bright */
            cv_text(5, ROAD_END - LANE_TALL * (int32_t)i - LANE_TALL / 2 - 8 - top, &FONT_B, LANE_NAME[i], i == (uint32_t)t % 4u ? RGB(200, 204, 220) : RGB(112, 116, 134));
        cv_rect(0, ROAD_END - top, 240, FOOT_Y - ROAD_END, RGB(70, 160, 60));
        for (x = 3, y = 0; x < 240; x += 9, y = (y + 7) % 13)
            cv_rect(x, ROAD_END + 3 + y - top, 1, 4, RGB(140, 215, 90));
        for (i = 0; i < 2u; i++) {       /* a flat frog is under the cars, the others jump over what they must */
            const way_t *w = &rv.way[(n + i) & 1u];
            if (w->n == n + i && w->hit < BAR_STEPS && t - 4.0f * (float)(n + i) >= step_beat(w->hit))
                draw_crossing(w, t - 4.0f * (float)(n + i), top);
        }
        for (i = 0; i < NLANES; i++)
            draw_lane(i, pos, top);
        for (i = 0; i < NFRESH && i < rv.nfresh; i++) {    /* a car has come in */
            uint32_t age = now - rv.fresh[i].at, lane = rv.fresh[i].step / 4u & 3u, k;
            float cy = (float)(ROAD_END - LANE_TALL * (int32_t)lane - LANE_TALL / 2 - top), r = 16.0f + 0.07f * (float)age;
            if (age < 260u)
                for (k = 0; k < 8u; k++) {
                    float a = fm_sin_turns((float)k * 0.125f), b = fm_sin_turns((float)k * 0.125f + 0.25f);
                    limb(MID_X + r * a, cy + 0.8f * r * b, MID_X + (r + 6.0f) * a, cy + 0.8f * (r + 6.0f) * b, 1.2f, DRUM_RGB[rv.fresh[i].drum]);
                }
        }
        for (i = 0; i < 2u; i++) {
            const way_t *w = &rv.way[(n + i) & 1u];
            float at = t - 4.0f * (float)(n + i);
            if (w->n == n + i && at >= START && (w->hit == BAR_STEPS || at < step_beat(w->hit)))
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
    else if (!strcmp(what, "frogbar"))   /* the crossing under way */
        *got = (int)((uint32_t)frogs.pos / RACE_BAR);
    else if (!strcmp(what, "flat"))      /* the frog on its way is, or will be */
        *got = rv.way[(uint32_t)frogs.pos / RACE_BAR & 1u].hit < BAR_STEPS;
    else if (!strcmp(what, "froglane"))
        *got = (int)((uint32_t)frogs.pos / RACE_PPQ % 4u);
    else if (!strcmp(what, "squashed") || !strcmp(what, "dodges"))         /* of 16 crossings: run over; not straight up */
        for (*got = 0, n = 8; n < 24u; n++) {
            way_t w;
            plan(n, &w, 0);
            if (what[0] == 's') {
                *got += w.hit < BAR_STEPS;
                continue;
            }
            for (i = 0; i < BAR_STEPS && w.col[i] == MID_COL && w.lane[i] == i / 4u; i++)
                ;
            *got += i < BAR_STEPS;
        }
    else
        return 0;
    return 1;
}
#endif
