/* SPDX-License-Identifier: MPL-2.0 */
/* The garden's picture and controls: a pond from above, four water lilies on their pads, and the bees over them. In app.c,
 * by its canvas. */
#pragma once

static const char *const KIND_NAME[NKINDS] = {"RED LILY", "WHITE LILY", "BLUE LILY", "GOLD LILY", "PINK LILY", "VIOLET LILY"};
/* a kind's looks: its petals' half width for their length, where they are widest (1: the middle, more: towards the tip) and
 * how pointed; their colours from the middle out; the inner petals' tips */
static const struct { float half, far, sharp; uint16_t deep, edge, inner; } LOOKS[NKINDS + 1] = {
    {0.34f, 1.2f, 0.8f, RGB(150, 6, 50), RGB(250, 70, 80), RGB(255, 130, 120)},
    {0.29f, 1.3f, 0.9f, RGB(226, 220, 170), RGB(255, 255, 255), RGB(255, 255, 240)},
    {0.24f, 1.0f, 1.1f, RGB(60, 50, 190), RGB(130, 160, 255), RGB(190, 206, 255)},
    {0.32f, 1.4f, 0.8f, RGB(236, 130, 10), RGB(255, 222, 70), RGB(255, 240, 150)},
    {0.32f, 1.1f, 0.9f, RGB(255, 226, 236), RGB(250, 100, 170), RGB(255, 170, 210)},
    {0.27f, 0.9f, 1.0f, RGB(110, 20, 150), RGB(206, 120, 250), RGB(232, 180, 255)},
    {0.32f, 0.9f, 1.0f, RGB(50, 130, 56), RGB(156, 220, 100), 0}};                             /* (the green round a bud) */
#define PROF 32
#define NRINGS 10
static uint8_t petal_wide[NKINDS + 1][PROF + 1];               /* a petal's half width along it, 0 .. 255 */
static uint16_t pond[64];
static int16_t pond_x[60];                                 /* how much darker the water is, by column: one for four pixels */
static struct {
    float open[NFLOWERS];                                  /* as drawn: it follows the song's, slowly */
    uint8_t light[NFLOWERS][PETALS_MAX];                   /* a petal's light after its tone, fading */
    uint8_t shake[NFLOWERS];                               /* after a knock */
    struct { float x, y; uint32_t at; uint16_t c; } ring[NRINGS];        /* on the water, going out: one for each tone */
    uint32_t nring, seen_keys;
    uint8_t rec;                                           /* REC: 0 up, 1 held, 2 held and used, with a key or for all */
    uint32_t rec_at;                                       /* when it went down */
    uint32_t tones[NFLOWERS], knocks[NFLOWERS], key_tones[27];
    uint8_t key_light[27];
    flower_t other[NFLOWERS];                              /* the flowers before the last shuffle */
    uint8_t has_other;
    uint32_t drawn;
} gv;

static void garden_view_init(void)
{
    uint32_t i, k;
    for (i = 0; i < 64u; i++)
        pond[i] = swap16(mix(RGB(10, 72, 92), RGB(56, 172, 164), i >> 1));
    for (i = 0; i < 60u; i++)
        pond_x[i] = (int16_t)(((int32_t)i * 4 - 98) * ((int32_t)i * 4 - 98) / 10);
    for (k = 0; k <= NKINDS; k++)
        for (i = 0; i <= PROF; i++) {                      /* sin(pi t^far)^sharp */
            float t = (float)i / PROF, s = i && i < PROF ? fm_sin_turns(0.5f * fm_exp2f(LOOKS[k].far * fm_log2f(t))) : 0.0f;
            petal_wide[k][i] = (uint8_t)(255.0f * (s > 1e-4f ? fm_exp2f(LOOKS[k].sharp * fm_log2f(s)) : 0.0f));
        }
}

/* --------------------------------------------------------------- controls --- */
static void garden_ping_ui(void) { ctl.preview = ((ctl.preview >> 8) + 1u) << 8 | ui.flower; }

static void garden_pick(int32_t e)
{
    char t[24], n[8];
    ui.flower = (uint8_t)((ui.flower + e % NFLOWERS + NFLOWERS) % NFLOWERS);
    note_name(garden_note(&song, ui.flower), n);
    t[0] = 0;
    text_cat(t, n);
    app_say(KIND_NAME[song.flower[ui.flower].kind], t);
    garden_ping_ui();
}

static void garden_toggle(void)
{
    flower_t *f = &song.flower[ui.flower];
    f->open = f->open ? 0 : OPEN_MAX;
    ui.dirty = 1;
    app_say(KIND_NAME[f->kind], f->open ? "OPEN" : "CLOSED");
}

static void garden_tell(uint32_t what)
{
    gctl.key[gctl.w & 15u] = (uint8_t)what;
    gctl.w++;
}

/* bees fly off, and how many stay is said: BEES_LAST, BEES_ALL, or BEES_OF + a key */
static void garden_off(uint32_t what)
{
    uint32_t i, left = garden_bees();
    char t[12];
    if (what == BEES_ALL)
        left = 0;
    else if (what == BEES_LAST)
        left -= left > 0u;
    else
        for (i = 0; i < BEE_SLOTS; i++)
            left -= garden.bee[i].is != BEE_NONE && garden.bee[i].is != BEE_AWAY && garden.bee[i].key == what - BEES_OF && left > 0u;
    garden_tell(what);
    int_text(left, t);
    app_say(left ? t : "NO", left == 1u ? "BEE" : "BEES");
}

/* REC: let go soon, the last bee out flies off; with a key, that key's; held for three seconds, all of them, and it counts
 * down to that; let go while it counts, they stay */
static void garden_rec_held(uint32_t btn, uint32_t pressed)
{
    uint32_t held = plat_ms() - gv.rec_at;
    if (pressed >> B_REC & 1u) {
        gv.rec = 1;
        gv.rec_at = plat_ms();
        return;
    }
    if (btn >> B_REC & 1u) {
        if (gv.rec == 1u && held >= REC_ALL) {
            gv.rec = 2;
            garden_off(BEES_ALL);
        }
        return;
    }
    if (gv.rec == 1u && song.world == WORLD_GARDEN && held < REC_COUNTS)
        garden_off(BEES_LAST);
    gv.rec = 0;
}

/* every key plays its tone, and lets a bee out; with REC held its bees fly off */
static void garden_key(uint32_t k)
{
    char t[8];
    if (plat_buttons() >> B_REC & 1u) {
        gv.rec = 2;
        garden_off(BEES_OF + k);
        return;
    }
    garden_tell(k);
    ctl.running = 1;
    if (ann_on()) {
        note_name(garden_key_note(&song, k), t);
        app_say("BEE", t);
        ui.msg_until = 0;                                  /* (the bee itself is to be seen) */
    }
}

static void garden_knob(uint32_t k, int32_t e)
{
    flower_t *f = &song.flower[ui.flower];
    char t[12];
    switch (k) {
    case EN_SELECT:
        garden_pick(e);
        return;
    case EN_K1:
        f->size = (uint8_t)clamp(f->size + e, 1, LILY_MAX);
        note_name(garden_note(&song, ui.flower), t);
        app_say("SIZE", t);
        garden_ping_ui();
        break;
    case EN_K2:
        f->open = (uint8_t)clamp(f->open + e, 0, OPEN_MAX);
        int_text(f->open, t);
        app_say(f->open ? "OPEN" : "CLOSED", f->open ? t : "");
        break;
    case EN_K3:
        f->petals = (uint8_t)clamp(f->petals + e, PETALS_MIN, PETALS_MAX);
        int_text(f->petals, t);
        app_say("PETALS", t);
        break;
    default:
        f->kind = (uint8_t)((f->kind + e % NKINDS + NKINDS) % NKINDS);
        app_say(KIND_NAME[f->kind], "");
        garden_ping_ui();
        break;
    }
}

static int garden_shuffled(void) { return gv.has_other; }

static void swap_garden(void)
{
    uint32_t i;
    for (i = 0; i < NFLOWERS; i++) {
        flower_t f = song.flower[i];
        song.flower[i] = gv.other[i];
        gv.other[i] = f;
    }
}

/* four new flowers: of different kinds and sizes, at most one of them a bud */
static void shuffle_garden(void)
{
    uint32_t i, j, kinds = 0, sizes = 0, bud;
    ui.seed ^= plat_ms() * 2654435761u + 1u;
    if (!ui.seed)
        ui.seed = 1;
    bud = (rnd() >> 9) % (2u * NFLOWERS);
    for (i = 0; i < NFLOWERS; i++) {
        flower_t *f = &song.flower[i];
        gv.other[i] = *f;
        for (j = (rnd() >> 9) % NKINDS; kinds >> j & 1u; j = (j + 1u) % NKINDS)
            ;
        kinds |= 1u << j;
        f->kind = (uint8_t)j;
        for (j = 1u + (rnd() >> 9) % LILY_MAX; sizes >> j & 1u; j = j % LILY_MAX + 1u)
            ;
        sizes |= 1u << j;
        f->size = (uint8_t)j;
        f->petals = (uint8_t)(PETALS_MIN + (rnd() >> 9) % (PETALS_MAX - PETALS_MIN + 1u));
        f->open = (uint8_t)(i == bud ? 0u : 4u + (rnd() >> 9) % (OPEN_MAX - 3u));
    }
    gv.has_other = 1;
}

/* ----------------------------------------------------------------- screen --- */
/* of the pixels *a .. *b along a row, those where v0 + step * (x - from) lies between lo and hi: what a turned shape covers
 * of the row, so that its box's corners cost nothing */
static void clip_row(float v0, float step, float lo, float hi, int32_t from, int32_t *a, int32_t *b)
{
    float s, e;
    int32_t i;
    if (step < 1e-4f && step > -1e-4f) {
        if (v0 <= lo || v0 >= hi)
            *b = *a - 1;
        return;
    }
    s = (lo - v0) / step;
    e = (hi - v0) / step;
    if (s > e) {
        float t = s;
        s = e;
        e = t;
    }
    i = from + (int32_t)fm_floorf(fm_clampf(s, -999.0f, 999.0f));
    *a = i > *a ? i : *a;
    i = from + (int32_t)fm_floorf(fm_clampf(e, -999.0f, 999.0f)) + 1;
    *b = i < *b ? i : *b;
}

/* a petal's colours along it, and half its width: the same for a whole ring of petals but the lit ones, so made only then */
static struct {
    uint32_t kind, light;
    int inner;
    float half, wide[PROF + 2];
    uint16_t line, c[PROF + 1], crease[PROF + 1];
} pet = {NKINDS + 1u, 0, 0, 0.0f, {0}, 0, {0}, {0}};

static void petal_look(uint32_t kind, uint32_t light, int inner, float half)
{
    uint16_t deep = mix(LOOKS[kind].deep, C_WHITE, light >> 3), edge = mix(inner ? LOOKS[kind].inner : LOOKS[kind].edge, C_WHITE, light >> 3);
    uint32_t i;
    light >>= 3;
    if (pet.kind == kind && pet.light == light && pet.inner == inner && pet.half == half)
        return;
    pet.kind = kind;
    pet.light = light;
    pet.inner = inner;
    pet.half = half;
    pet.line = mix(LOOKS[kind].deep, RGB(40, 30, 90), 9);
    for (i = 0; i <= PROF; i++) {
        uint16_t c = mix(deep, edge, i);
        pet.c[i] = swap16(c);
        pet.crease[i] = swap16(mix(c, LOOKS[kind].deep, 14));
        pet.wide[i] = (float)petal_wide[kind][i] * half * (1.0f / 255.0f);
    }
    pet.wide[PROF + 1] = 0.0f;
}

/* a petal of a kind from x0, y0 along ux, uy; light 0..255: its tone has just sounded; hid: what others will cover, from
 * x0, y0 on */
static void draw_petal(float x0, float y0, float ux, float uy, float len, float half, uint32_t kind, uint32_t light, int inner, float hid, int32_t top)
{
    float x1 = x0 + ux * len, y1 = y0 + uy * len, k = PROF / len;
    int32_t xa = (int32_t)(fm_minf(x0, x1) - half), xb = (int32_t)(fm_maxf(x0, x1) + half) + 1, x, y;
    int32_t ya = (int32_t)(fm_minf(y0, y1) - half), yb = (int32_t)(fm_maxf(y0, y1) + half) + 1;
    xa = xa < 0 ? 0 : xa;
    xb = xb > 239 ? 239 : xb;
    ya = ya < top ? top : ya;
    yb = yb > top + STRIP - 1 ? top + STRIP - 1 : yb;
    if (ya > yb)
        return;
    petal_look(kind, light, inner, half);
    for (y = ya; y <= yb; y++) {
        uint16_t *p = &cv_px[(y - top) * 240];
        float py = (float)y - y0, a = ((float)xa - x0) * ux + py * uy, b = ((float)xa - x0) * uy - py * ux;
        int32_t from = xa, to = xb;
        clip_row(a, ux, hid, len, xa, &from, &to);
        clip_row(b, uy, -half, half, xa, &from, &to);
        a += (float)(from - xa) * ux;
        b += (float)(from - xa) * uy;
        for (x = from; x <= to; x++, a += ux, b += uy) {
            float side = fm_fabsf(b), in, at;
            uint32_t i;
            if (a <= 0.0f || a >= len || side >= half)
                continue;
            at = a * k;
            i = (uint32_t)at;
            in = pet.wide[i] + (at - (float)i) * (pet.wide[i + 1u] - pet.wide[i]) - side;
            if (in >= 2.0f)
                p[x] = side < 0.7f && a < 0.7f * len ? pet.crease[i] : pet.c[i];
            else if (in > 0.0f)                            /* a darker rim, so that petals stand out from each other */
                p[x] = swap16(in < 1.0f ? mix(swap16(p[x]), pet.line, (uint32_t)(32.0f * in)) : mix(pet.line, swap16(pet.c[i]), (uint32_t)(32.0f * (in - 1.0f))));
        }
    }
}

static float petal_len(uint32_t f) { return (20.0f + 2.2f * garden.size[f]) * fm_clampf(garden.size[f], 0.1f, 1.0f); }

/* how a flower rocks on the water: moved, and turned */
static void rock(uint32_t f, uint32_t now, float *x, float *y, float *turn)
{
    float shake = gv.shake[f] ? 0.016f * (float)gv.shake[f] * fm_sin_turns((float)(now % 130u) / 130.0f) : 0.0f;
    *x = 1.6f * fm_sin_turns((float)((now + f * 900u) % 5300u) / 5300.0f) + shake;
    *y = 1.6f * fm_sin_turns((float)((now + f * 1300u) % 6100u) / 6100.0f);
    *turn = 0.03f * fm_sin_turns((float)((now + f * 2100u) % 9700u) / 9700.0f) + 0.09f * (float)f;
}

static float petal_turn(uint32_t f, uint32_t i, float turn) { return turn + (float)i / (float)song.flower[f].petals; }

/* its pad: a round leaf with a notch, light veins, a darker rim, and its shadow in the water */
static void dim_row(uint16_t *p, int32_t a, int32_t b)     /* the shadow, on a row's pixels a .. b */
{
    for (a = a < 0 ? 0 : a, b = b > 239 ? 239 : b; a <= b; a++)
        p[a] = swap16(mix(swap16(p[a]), RGB(2, 26, 44), 13));
}

static void draw_pad(float x0, float y0, float r, float turn, int32_t top)
{
    float ux = fm_sin_turns(turn), uy = -fm_sin_turns(turn + 0.25f), r2 = r * r, fade = 32.0f / r2;
    int32_t xm = (int32_t)x0, y, x, ya = (int32_t)(y0 - r), yb = (int32_t)(y0 + r) + 8;
    uint32_t i, k;
    ya = ya < top ? top : ya;
    yb = yb > top + STRIP - 1 ? top + STRIP - 1 : yb;
    for (y = ya; y <= yb; y++) {
        uint16_t *p = &cv_px[(y - top) * 240];
        float dy = (float)y - y0, d2 = dy * dy, sy = dy - 6.0f, s2 = sy * sy;
        int32_t w = d2 < r2 ? (int32_t)fm_sqrtf(r2 - d2) : -1, s = s2 < r2 ? (int32_t)fm_sqrtf(r2 - s2) : -1;     /* half its width here, and the shadow's */
        int32_t rim = d2 < r2 - 2.0f * r ? (int32_t)fm_sqrtf(r2 - 2.0f * r - d2) : -1, hem = d2 < r2 - 5.0f * r ? (int32_t)fm_sqrtf(r2 - 5.0f * r - d2) : -1;
        int32_t a = xm - w < 0 ? 0 : xm - w, b = xm + w > 239 ? 239 : xm + w, na = a, nb = b;
        if (s >= 0) {
            if (w < 0)
                dim_row(p, xm + 5 - s, xm + 5 + s);
            else {
                dim_row(p, xm + 5 - s, xm - w - 1);
                dim_row(p, xm + w + 1, xm + 5 + s);
            }
        }
        if (w < 0)
            continue;
        {                                                  /* the notch: its pixels na .. nb show the water */
            float dx = (float)a - (float)xm, u = dx * ux + dy * uy, q = dx * uy - dy * ux;
            clip_row(q - 0.26f * u, uy - 0.26f * ux, -999.0f, 0.0f, a, &na, &nb);
            clip_row(q + 0.26f * u, uy + 0.26f * ux, 0.0f, 999.0f, a, &na, &nb);
        }
        for (x = a; x <= b;) {
            int32_t d = x < xm ? xm - x : x - xm, n;
            uint16_t c;
            if (x >= na && x <= nb) {
                dim_row(p, na, nb);
                x = nb + 1;
                continue;
            }
            if (d > hem) {
                p[x++] = swap16(d > rim ? RGB(24, 96, 50) : RGB(120, 196, 84));
                continue;
            }
            c = swap16(mix(RGB(66, 158, 70), RGB(44, 124, 62), (uint32_t)(((float)(d * d) + d2) * fade)));
            for (n = 0; n < 4 && x <= b && x <= xm + hem && !(x >= na && x <= nb); n++)
                p[x++] = c;
        }
    }
    for (i = 1; i < 9u; i++) {                             /* the veins */
        float t = turn + (float)i / 9.0f, c = fm_sin_turns(t), s = -fm_sin_turns(t + 0.25f), px = x0, py = y0 - (float)top;
        for (k = (uint32_t)(0.86f * r); k; k--) {
            px += c;
            py += s;
            if (px >= 0.0f && px < 240.0f && py >= 0.0f && py < (float)STRIP)
                cv_px[(int32_t)py * 240 + (int32_t)px] = swap16(RGB(84, 172, 80));
        }
    }
}

/* a flower from above: open, two rings of petals round golden threads; closed, the petals drawn in over them */
static void draw_flower(uint32_t f, float x, float y, float turn, int32_t top)
{
    const flower_t *w = &song.flower[f];
    uint32_t kind = w->kind % NKINDS, i, n = w->petals;
    float o = gv.open[f], len = petal_len(f), wide = LOOKS[kind].half * len * (n > 5u ? 1.0f - 0.08f * (float)(n - 5u) : 1.0f + 0.14f * (float)(5u - n));
    float r = 0.21f * len * o, pad = len + 7.0f;
    if (y - pad > (float)(top + STRIP) || y + pad + 8.0f < (float)top)
        return;
    draw_pad(x + 2.0f, y + 3.0f, pad, 0.37f + 1.7f * turn, top);
    if (o < 0.8f)                                          /* the green leaves round a bud */
        for (i = 0; i < 4u; i++) {
            float a = turn + 0.125f + 0.25f * (float)i;
            draw_petal(x, y, fm_sin_turns(a), -fm_sin_turns(a + 0.25f), 0.62f * len, 0.2f * len, NKINDS, 0, 0, 0.0f, top);
        }
    for (i = 0; i < n; i++) {
        float a = petal_turn(f, i, turn);
        draw_petal(x, y, fm_sin_turns(a), -fm_sin_turns(a + 0.25f), len * (0.46f + 0.54f * o), wide * (0.62f + 0.38f * o), kind, gv.light[f][i], 0, o > 0.95f && n > 4u ? 0.28f * len : 0.0f, top);
    }
    for (i = 0; i < n; i++) {
        float a = petal_turn(f, i, turn) + 0.5f / (float)n;
        draw_petal(x, y, fm_sin_turns(a), -fm_sin_turns(a + 0.25f), len * (0.34f + 0.31f * o), wide * (0.5f + 0.2f * o), kind, gv.light[f][i] >> 1, 1, o > 0.95f ? 0.15f * len : 0.0f, top);
    }
    if (r < 1.5f)
        return;
    disc(x, y, r, 0.0f, RGB(240, 150, 20), 0, 0, top);
    for (i = 0; i < 11u; i++) {
        float a = turn + (float)i / 11.0f;
        cv_rect((int32_t)(x + 1.05f * r * fm_sin_turns(a)) - 1, (int32_t)(y + 1.05f * r * fm_sin_turns(a + 0.25f)) - 1 - top, 2, 2, RGB(255, 226, 90));
    }
    disc(x, y, 0.5f * r, 0.0f, RGB(255, 236, 130), 0, 0, top);
}

/* a ring w wide on the water, its strength 0 .. 32 */
static void ripple(float x0, float y0, float r, float w, uint16_t c, uint32_t strength, int32_t top)
{
    float hi = (r + w) * (r + w), lo = r > w ? (r - w) * (r - w) : 0.0f;
    int32_t y, x, side, ya = (int32_t)(y0 - r - w), yb = (int32_t)(y0 + r + w) + 1;
    ya = ya < top ? top : ya;
    yb = yb > top + STRIP - 1 ? top + STRIP - 1 : yb;
    for (y = ya; y <= yb; y++) {
        uint16_t *p = &cv_px[(y - top) * 240];
        float dy = (float)y - y0, d2 = dy * dy;
        int32_t a, b;
        if (d2 >= hi)
            continue;
        b = (int32_t)fm_sqrtf(hi - d2);
        a = d2 < lo ? (int32_t)fm_sqrtf(lo - d2) : 0;
        for (side = -1; side <= 1; side += 2)
            for (x = a + (a == 0 && side < 0); x <= b; x++) {
                int32_t xx = (int32_t)x0 + side * x;
                if (xx >= 0 && xx < 240)
                    p[xx] = swap16(mix(swap16(p[xx]), c, strength));
            }
    }
}

/* a key's colour, all the way round the rainbow in an octave */
static uint16_t tone_rgb(uint32_t key)
{
    static const uint16_t C[7] = {RGB(255, 80, 100), RGB(255, 150, 40), RGB(255, 226, 60), RGB(80, 220, 110), RGB(50, 200, 255), RGB(130, 110, 255), RGB(255, 90, 220)};
    uint32_t v = key % 12u * 7u * 32u / 12u;
    return mix(C[v / 32u], C[(v / 32u + 1u) % 7u], v % 32u);
}

/* a bee from above, flying along ux, uy; high: how far over the water, 0 .. 1 */
static void draw_bee(float x, float y, float ux, float uy, uint32_t key, float young, float high, uint32_t light, uint32_t now, int still, int32_t top)
{
    uint16_t c = tone_rgb(key), dark = RGB(56, 32, 20);
    float flap = still && (now >> 9) % 3u ? 0.25f : (now / 34u) & 1u ? 1.0f : 0.45f, yy = y - (float)top;
    int32_t i;
    if (y < (float)top - 40.0f || y > (float)(top + STRIP) + 40.0f)
        return;
    if (young > 0.0f) {                                    /* still a tone: a ball of light */
        disc(x, y, 3.0f + 5.0f * young, 14.0f, mix(c, C_WHITE, 14), c, (uint32_t)(30.0f * young), top);
        if (young > 0.55f)
            return;
    }
    for (i = -5; i <= 5; i++) {                            /* its shadow */
        int32_t sy = (int32_t)(yy + 4.0f + 7.0f * high) + i, sx = (int32_t)(x + 3.0f + 5.0f * high), w = i * i > 16 ? 3 : i * i > 8 ? 4 : 5;
        if (sy >= 0 && sy < STRIP)
            dim_row(&cv_px[sy * 240], sx - w, sx + w);
    }
    disc(x, y, 4.0f, 8.0f, c, c, 8u + (light >> 4), top);  /* its note's light round it */
    limb(x - 5.5f * ux, yy - 5.5f * uy, x + 1.5f * ux, yy + 1.5f * uy, 4.2f, RGB(255, 206, 36));
    for (i = 0; i < 3; i++) {                              /* its stripes, a sting */
        float a = -6.8f + 3.2f * (float)i, w = i ? 3.2f : 1.6f;
        limb(x + a * ux - w * uy, yy + a * uy + w * ux, x + a * ux + w * uy, yy + a * uy - w * ux, 0.6f, dark);
    }
    limb(x - 10.5f * ux, yy - 10.5f * uy, x - 9.0f * ux, yy - 9.0f * uy, 0.4f, dark);
    disc(x + 5.5f * ux, y + 5.5f * uy, 3.2f, 0.0f, dark, 0, 0, top);
    for (i = -1; i <= 1; i += 2) {                         /* a feeler and a wing on each side */
        float s = (float)i, sx = -uy * s, sy = ux * s, b = 0.75f - 0.5f * flap;
        limb(x + 7.0f * ux + 1.0f * sx, yy + 7.0f * uy + 1.0f * sy, x + 10.5f * ux + 3.0f * sx, yy + 10.5f * uy + 3.0f * sy, 0.4f, dark);
        limb(x + 1.0f * ux + 3.0f * sx, yy + 1.0f * uy + 3.0f * sy, x + (1.0f - 7.0f * b) * ux + (4.0f + 5.0f * flap) * sx,
             yy + (1.0f - 7.0f * b) * uy + (4.0f + 5.0f * flap) * sy, 2.4f, RGB(226, 244, 255));
    }
}

static void add_ring(float x, float y, uint16_t c, uint32_t now)
{
    uint32_t i = gv.nring++ % NRINGS;
    gv.ring[i].x = x;
    gv.ring[i].y = y;
    gv.ring[i].c = c;
    gv.ring[i].at = now;
}

static void garden_moved(void)                             /* what the picture remembers from one frame to the next */
{
    uint32_t i, k, now = plat_ms();
    float slow = fm_minf(1.0f, (float)(now - gv.drawn) * (1.0f / 260.0f));
    gv.drawn = now;
    for (; gv.seen_keys != gctl.w; gv.seen_keys++) {       /* a tone falls into the pond */
        uint32_t key = gctl.key[gv.seen_keys & 15u];
        if (key < 27u)
            add_ring(KEY_X(key), 226.0f, mix(tone_rgb(key), C_WHITE, 10), now);
    }
    for (i = 0; i < NFLOWERS; i++) {
        uint32_t t = garden.tones[i], n = garden.knocks[i];
        float x, y;
        garden_head(i, &x, &y);
        if (t != gv.tones[i])
            add_ring(x, y, mix(LOOKS[song.flower[i].kind % NKINDS].edge, C_WHITE, 12), now);
        gv.open[i] += ((float)song.flower[i].open / OPEN_MAX - gv.open[i]) * slow;
        for (k = 0; k < PETALS_MAX; k++)
            gv.light[i][k] = (uint8_t)(gv.light[i][k] - (gv.light[i][k] + 7u) / 8u);
        if (t != gv.tones[i])
            gv.light[i][garden.petal[i] % PETALS_MAX] = 255;
        gv.tones[i] = t;
        gv.shake[i] = n != gv.knocks[i] ? 200u : (uint8_t)(gv.shake[i] - (gv.shake[i] + 7u) / 8u);
        gv.knocks[i] = n;
    }
    for (i = 0; i < 27u; i++) {
        uint32_t t = garden.key_tones[i];
        gv.key_light[i] = t != gv.key_tones[i] ? 255u : (uint8_t)(gv.key_light[i] - (gv.key_light[i] + 4u) / 5u);
        gv.key_tones[i] = t;
    }
}

/* the keys whose bees are about, and those whose note has just sounded */
static void garden_leds(uint32_t *lit, uint32_t *mid)
{
    uint32_t i;
    for (i = 0; i < BEE_SLOTS; i++)
        if (garden.bee[i].is != BEE_NONE && garden.bee[i].is != BEE_AWAY)
            *mid |= 1u << garden.bee[i].key % 27u;
    for (i = 0; i < 27u; i++)
        if (gv.key_light[i] > 120u)
            *lit |= 1u << i;
}

static void draw_garden(void)
{
    static const uint8_t WEED[12][2] = {{120, 118}, {112, 126}, {127, 127}, {8, 121}, {15, 114}, {122, 12}, {114, 20}, {121, 231}, {128, 224}, {230, 122}, {224, 115}, {119, 110}};
    uint32_t now = plat_ms(), i, k, strip, asleep = 0;
    float fx[NFLOWERS], fy[NFLOWERS], ft[NFLOWERS], bx[BEE_SLOTS], by[BEE_SLOTS], ux[BEE_SLOTS], uy[BEE_SLOTS], young[BEE_SLOTS], high[BEE_SLOTS], t;
    uint8_t show[BEE_SLOTS];
    bee_t b[BEE_SLOTS];
    int32_t x, y;
    garden_moved();
    for (i = 0; i < NFLOWERS; i++) {                       /* one moment for all three strips */
        float rx, ry;
        garden_head(i, &fx[i], &fy[i]);
        rock(i, now, &rx, &ry, &ft[i]);
        fx[i] += rx;
        fy[i] += ry;
    }
    t = garden.now;
    for (i = 0; i < BEE_SLOTS; i++) {
        float on, ax, ay, v;
        b[i] = garden.bee[i];
        show[i] = b[i].is != BEE_NONE;
        if (!show[i])
            continue;
        on = garden_bee_at(&b[i], t, &bx[i], &by[i]);
        garden_bee_at(&b[i], t + 0.4f, &ax, &ay);
        ax -= bx[i];
        ay -= by[i];
        high[i] = 1.0f - on;
        young[i] = b[i].visits || b[i].is == BEE_SIT || b[i].y0 < 225.0f ? 0.0f : fm_clampf(1.0f - (t - b[i].t0) * 0.36f, 0.0f, 1.0f);
        if (on > 0.0f) {
            float a, out;
            k = b[i].flower % NFLOWERS;
            garden_head(k, &a, &out);
            bx[i] += on * (fx[k] - a);
            by[i] += on * (fy[k] - out);
            if (b[i].is == BEE_SIT && gv.open[k] < 0.15f && b[i].petal < PETALS_MAX) {      /* shut in: asleep */
                show[i] = 0;
                asleep |= 1u << k;
            }
            a = petal_turn(k, b[i].petal ? (uint32_t)(b[i].petal - 1u) % song.flower[k].petals : 0u, ft[k]);
            out = song.flower[k].open ? on * 0.62f * petal_len(k) : 0.0f;
            bx[i] += out * fm_sin_turns(a);
            by[i] -= out * fm_sin_turns(a + 0.25f);
            if (b[i].is == BEE_SIT) {
                ax = fm_sin_turns(a);
                ay = -fm_sin_turns(a + 0.25f);
            }
        }
        v = fm_sqrtf(ax * ax + ay * ay);
        ux[i] = v > 0.01f ? ax / v : 0.0f;
        uy[i] = v > 0.01f ? ay / v : -1.0f;
    }
    for (strip = 0; strip < 240 / STRIP; strip++) {
        int32_t top = (int32_t)strip * STRIP;
        cv_begin(240, STRIP, C_BLACK);
        for (y = 0; y < STRIP; y++) {                      /* the water: lighter to the middle, dithered */
            int32_t dy = y + top - 110, lit = 52 * 64 - dy * dy / 10 + (y & 1) * 16;
            uint16_t *p = &cv_px[y * 240];
            for (x = 0; x < 60; x++, p += 4) {
                int32_t v0 = lit - pond_x[x] + (y & 1) * 32, v1 = lit - pond_x[x] + (~y & 1) * 32;
                p[0] = p[2] = pond[v0 > 0 ? v0 >> 6 : 0];
                p[1] = p[3] = pond[v1 > 0 ? v1 >> 6 : 0];
            }
        }
        for (i = 0; i < 9u; i++) {                         /* glints */
            int32_t w = 5 + (int32_t)(4.0f * fm_sin_turns((float)((now + i * 700u) % 3700u) / 3700.0f));
            cv_rect(14 + (int32_t)(i * 83u % 205u) - w, 9 + (int32_t)(i * 59u % 226u) - top, 2 * w, 1, RGB(92, 190, 186));
        }
        for (i = 0; i < NRINGS; i++) {
            uint32_t age = now - gv.ring[i].at;
            if (gv.nring > i && age < 1500u)
                ripple(gv.ring[i].x, gv.ring[i].y, 8.0f + 0.05f * (float)age, 1.2f, gv.ring[i].c, (1500u - age) / 62u, top);
        }
        for (i = 0; i < 12u && i < garden.visits / 3u; i++) {      /* duckweed: a leaf for every few visits */
            float wx = (float)WEED[i][0] + fm_sin_turns((float)((now + i * 500u) % 4700u) / 4700.0f);
            disc(wx, (float)WEED[i][1], 3.4f, 0.0f, i % 3u ? RGB(130, 204, 90) : RGB(168, 220, 110), 0, 0, top);
        }
        for (i = 0; i < NFLOWERS; i++) {
            float cx, cy;
            garden_head(i, &cx, &cy);
            if (i == ui.flower)                            /* the picked one, in a ring */
                ripple(cx, cy, 55.0f, 1.0f, C_WHITE, 32, top);
            draw_flower(i, fx[i], fy[i], ft[i], top);
        }
        for (i = 0; i < NFLOWERS; i++)
            if (asleep >> i & 1u)
                for (k = 0; k < 2u; k++) {                 /* z, z */
                    float z = (float)((now + k * 900u) % 1800u) / 1800.0f;
                    cv_text((int32_t)(fx[i] + 6.0f + 9.0f * z), (int32_t)(fy[i] - 18.0f - 16.0f * z) - top, &FONT_XS, "Z", C_WHITE);
                }
        for (i = 0; i < BEE_SLOTS; i++)
            if (show[i])
                draw_bee(bx[i], by[i], ux[i], uy[i], b[i].key, young[i], high[i], gv.key_light[b[i].key % 27u], now + i * 17u, b[i].is == BEE_SIT, top);
        draw_countdown(gv.rec == 1u ? now - gv.rec_at : 0u, top);
        draw_msg(now, ui.flower < 2u ? 212 : 0, top);      /* away from the picked one */
        cv_blit(0, (uint32_t)top);
        input();
    }
}

#ifdef PLAT_HOST
static int garden_expect(const char *what, int *got)
{
    uint32_t i;
    if (!strcmp(what, "flower"))
        *got = ui.flower;
    else if (!strcmp(what, "bees"))
        *got = (int)garden_bees();
    else if (!strcmp(what, "visits"))
        *got = (int)garden.visits;
    else if (!strcmp(what, "petaltones"))
        for (*got = 0, i = 0; i < NFLOWERS; i++)
            *got += (int)garden.tones[i];
    else if (!strncmp(what, "petaltones", 10))
        *got = (int)garden.tones[atoi(what + 10) % NFLOWERS];
    else if (!strncmp(what, "knocks", 6))
        *got = (int)garden.knocks[atoi(what + 6) % NFLOWERS];
    else if (!strcmp(what, "sitting"))
        for (*got = 0, i = 0; i < BEE_SLOTS; i++)
            *got += garden.bee[i].is == BEE_SIT;
    else if (!strcmp(what, "crowd")) {                     /* the most bees on, or after, one flower: 1 */
        uint32_t k, n;
        for (*got = 0, k = 0; k < NFLOWERS; k++) {
            for (n = 0, i = 0; i < BEE_SLOTS; i++)
                n += (garden.bee[i].is == BEE_FLY || garden.bee[i].is == BEE_SIT) && garden.bee[i].flower == k;
            *got = (int)n > *got ? (int)n : *got;
        }
    }
    else if (!strncmp(what, "flowernote", 10))
        *got = garden_note(&song, (uint32_t)atoi(what + 10) % NFLOWERS);
    else if (!strncmp(what, "beenote", 7))
        *got = garden_key_note(&song, (uint32_t)atoi(what + 7) % 27u);
    else if (!strncmp(what, "size", 4))
        *got = song.flower[atoi(what + 4) % NFLOWERS].size;
    else if (!strncmp(what, "open", 4))
        *got = song.flower[atoi(what + 4) % NFLOWERS].open;
    else if (!strncmp(what, "petals", 6))
        *got = song.flower[atoi(what + 6) % NFLOWERS].petals;
    else if (!strncmp(what, "kind", 4))
        *got = song.flower[atoi(what + 4) % NFLOWERS].kind;
    else if (!strncmp(what, "tone", 4))                    /* tone FLOWER KEY PETAL: tone0-7-1 */
        *got = garden_tone(&song, (uint32_t)atoi(what + 4) % NFLOWERS, (uint32_t)atoi(strchr(what, '-') + 1) % 27u, (uint32_t)atoi(strrchr(what, '-') + 1));
    else
        return 0;
    return 1;
}
#endif
