/* SPDX-License-Identifier: MPL-2.0 */
/* The garden's picture and controls: four flowers in the morning sun, and the bees. In app.c, by its canvas. */
#pragma once

static const char *const KIND_NAME[NKINDS] = {"POPPY", "DAISY", "BELLFLOWER", "SUNFLOWER", "TULIP", "WATER LILY"};
/* a kind's looks: its petals' length, half width, where they are widest (1: the middle, more: towards the tip) and how
 * pointed; their colours from the middle out; the middle's */
static const struct { float len, half, far, sharp; uint16_t deep, edge, heart, seed; } LOOKS[NKINDS] = {
    {23.0f, 12.0f, 2.2f, 0.5f, RGB(170, 12, 24), RGB(255, 84, 48), RGB(44, 24, 50), RGB(130, 210, 90)},
    {24.0f, 6.0f, 1.8f, 0.5f, RGB(214, 206, 236), RGB(255, 255, 255), RGB(255, 200, 30), RGB(236, 140, 10)},
    {24.0f, 9.0f, 0.9f, 1.0f, RGB(50, 40, 170), RGB(120, 130, 255), RGB(230, 240, 255), RGB(255, 226, 110)},
    {25.0f, 7.0f, 1.0f, 1.0f, RGB(240, 130, 0), RGB(255, 224, 40), RGB(98, 50, 20), RGB(190, 110, 40)},
    {28.0f, 8.6f, 1.0f, 0.9f, RGB(196, 20, 110), RGB(255, 130, 180), RGB(255, 236, 130), RGB(60, 90, 40)},
    {25.0f, 9.0f, 1.2f, 1.1f, RGB(250, 190, 240), RGB(166, 60, 200), RGB(255, 214, 60), RGB(255, 246, 190)}};
#define PROF 32
static uint8_t petal_wide[NKINDS][PROF + 1];               /* a petal's half width along it, 0 .. 255 */
static uint16_t morning[64];
static uint8_t knoll[240], hills[240];                     /* the near one, and those behind */
static struct {
    float open[NFLOWERS];                                  /* as drawn: it follows the song's, slowly */
    uint8_t light[NFLOWERS][PETALS_MAX];                   /* a petal's light after its tone, fading */
    uint8_t shake[NFLOWERS];                               /* after a knock */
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
        morning[i] = swap16(i < 44u ? mix(RGB(112, 196, 236), RGB(206, 240, 236), i * 32u / 44u) : mix(RGB(206, 240, 236), RGB(255, 240, 200), (i - 44u) * 32u / 20u));
    for (i = 0; i < 240u; i++)
        knoll[i] = (uint8_t)(180.0f + 9.0f * fm_sin_turns((float)i / 210.0f + 0.4f) + 4.0f * fm_sin_turns((float)i / 83.0f));
    for (i = 0; i < 240u; i++)
        hills[i] = (uint8_t)(160.0f + 6.0f * fm_sin_turns((float)i / 97.0f + 0.6f) + 4.0f * fm_sin_turns((float)i / 41.0f));
    for (k = 0; k < NKINDS; k++)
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

/* every key plays its tone, and lets a bee out */
static void garden_key(uint32_t k)
{
    char t[8];
    gctl.key[gctl.w & 15u] = (uint8_t)k;
    gctl.w++;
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
        f->tall = (uint8_t)clamp(f->tall + e, 1, TALL_MAX);
        note_name(garden_note(&song, ui.flower), t);
        app_say("HEIGHT", t);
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

/* four new flowers: of different kinds and heights, at most one of them a bud */
static void shuffle_garden(void)
{
    uint32_t i, j, kinds = 0, talls = 0, bud;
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
        for (j = 1u + (rnd() >> 9) % TALL_MAX; talls >> j & 1u; j = j % TALL_MAX + 1u)
            ;
        talls |= 1u << j;
        f->tall = (uint8_t)j;
        f->petals = (uint8_t)(PETALS_MIN + (rnd() >> 9) % (PETALS_MAX - PETALS_MIN + 1u));
        f->open = (uint8_t)(i == bud ? 0u : 4u + (rnd() >> 9) % (OPEN_MAX - 3u));
    }
    gv.has_other = 1;
}

/* ----------------------------------------------------------------- screen --- */
/* a petal of a kind from x0, y0 along ux, uy; light 0..255: its tone has just sounded */
static void draw_petal(float x0, float y0, float ux, float uy, float len, float half, uint32_t kind, uint32_t light, int32_t top)
{
    float x1 = x0 + ux * len, y1 = y0 + uy * len, k = PROF / len;
    int32_t xa = (int32_t)(fm_minf(x0, x1) - half), xb = (int32_t)(fm_maxf(x0, x1) + half) + 1, x, y;
    int32_t ya = (int32_t)(fm_minf(y0, y1) - half), yb = (int32_t)(fm_maxf(y0, y1) + half) + 1;
    uint16_t deep = mix(LOOKS[kind].deep, C_WHITE, light >> 3), edge = mix(LOOKS[kind].edge, C_WHITE, light >> 3);
    uint16_t line = mix(LOOKS[kind].deep, RGB(40, 30, 90), 9);
    xa = xa < 0 ? 0 : xa;
    xb = xb > 239 ? 239 : xb;
    ya = ya < top ? top : ya;
    yb = yb > top + STRIP - 1 ? top + STRIP - 1 : yb;
    for (y = ya; y <= yb; y++) {
        uint16_t *p = &cv_px[(y - top) * 240];
        float py = (float)y - y0, a = ((float)xa - x0) * ux + py * uy, b = ((float)xa - x0) * uy - py * ux;
        for (x = xa; x <= xb; x++, a += ux, b += uy) {
            float side = fm_fabsf(b), in, at;
            uint32_t i;
            uint16_t c;
            if (a <= 0.0f || a >= len || side >= half)
                continue;
            at = a * k;
            i = (uint32_t)at;
            in = ((float)petal_wide[kind][i] + (at - (float)i) * (float)((int32_t)petal_wide[kind][i + 1u] - petal_wide[kind][i])) * half * (1.0f / 255.0f) - side;
            if (in <= 0.0f)
                continue;
            c = mix(deep, edge, i);
            if (side < 0.7f && a < 0.7f * len)
                c = mix(c, LOOKS[kind].deep, 14);          /* the crease */
            if (in < 2.0f)                                 /* a darker rim, so that petals stand out from each other */
                c = in < 1.0f ? mix(swap16(p[x]), line, (uint32_t)(32.0f * in)) : mix(line, c, (uint32_t)(32.0f * (in - 1.0f)));
            p[x] = swap16(c);
        }
    }
}

static float wind(uint32_t f, uint32_t now)                /* how far a flower's head is swayed */
{
    float shake = gv.shake[f] ? 0.02f * (float)gv.shake[f] * fm_sin_turns((float)(now % 130u) / 130.0f) : 0.0f;
    return (0.8f + 0.45f * garden.tall[f]) * fm_sin_turns((float)((now + f * 900u) % 4300u) / 4300.0f) + shake;
}

/* where petal i of a flower points, in turns: together, upright, while it is closed; all the way round when open */
static float petal_turn(uint32_t f, uint32_t i)
{
    float n = (float)song.flower[f].petals, o = gv.open[f];
    return ((float)i - 0.5f * (n - 1.0f)) / n * (0.10f + 0.90f * o);
}

static void draw_flower(uint32_t f, float x, float y, uint32_t now, int32_t top)
{
    const flower_t *w = &song.flower[f];
    uint32_t kind = w->kind % NKINDS, i, n = w->petals, j;
    float o = gv.open[f], grown = fm_clampf(garden.tall[f], 0.15f, 1.0f), root = 36.0f + 56.0f * (float)f, px = root, py = SOIL_Y;
    float half = LOOKS[kind].half * (n > 5u ? 1.0f - 0.07f * (float)(n - 5u) : 1.0f + 0.12f * (float)(5u - n)) * (0.62f + 0.38f * o);
    float len = LOOKS[kind].len * (0.84f + 0.16f * o) * grown;
    int32_t back;
    for (i = 1; i <= 6u; i++) {                            /* the stem, bent by the wind */
        float t = (float)i / 6.0f, qx = root + (x - root) * t * t + 3.0f * fm_sin_turns(0.5f * t + 0.5f * (float)(f & 1u)), qy = SOIL_Y + (y - SOIL_Y) * t;
        limb(px, py - (float)top, qx, qy - (float)top, 1.6f, RGB(46, 140, 60));
        px = qx;
        py = qy;
    }
    for (i = 0; i < 2u; i++) {                             /* two leaves */
        float s = i ? 1.0f : -1.0f, up = (SOIL_Y - y) * (i ? 0.34f : 0.16f);
        draw_leaf(root + (x - root) * 0.1f, SOIL_Y - up, s * 0.82f, -0.57f, (13.0f + 0.9f * garden.tall[f]) * grown, 4.5f * grown, RGB(96, 200, 84), RGB(30, 116, 60), 0, 0, top);
    }
    if (y > (float)(top + STRIP) + 32.0f || y < (float)top - 32.0f)
        return;
    for (back = 1; back >= 0; back--)                      /* every other petal lies behind */
        for (i = 0; i < n; i++) {
            float a = petal_turn(f, i), ux = fm_sin_turns(a), uy = -fm_sin_turns(a + 0.25f);
            if ((i & 1u) == (uint32_t)back)
                draw_petal(x, y, ux, uy, len, half * grown, kind, gv.light[f][i], top);
        }
    if (o < 0.6f)                                          /* what holds a bud together */
        for (i = 0; i < 3u; i++) {
            float a = ((float)i - 1.0f) * (0.07f + 0.25f * o);
            draw_leaf(x, y + 2.0f, fm_sin_turns(a), -fm_sin_turns(a + 0.25f), 15.0f * grown, 5.0f, RGB(96, 200, 84), RGB(36, 130, 60), 0, 0, top);
        }
    if (o > 0.12f) {
        float r = (kind == KIND_SUN ? 9.5f : 6.5f) * fm_minf(1.0f, o * 1.4f);
        disc(x, y, r, 0.0f, LOOKS[kind].heart, 0, 0, top);
        for (j = 0; j < 6u && r > 4.0f; j++)
            cv_rect((int32_t)(x + 0.62f * r * fm_sin_turns((float)j / 6.0f)) - 1, (int32_t)(y + 0.62f * r * fm_sin_turns((float)j / 6.0f + 0.25f)) - 1 - top, 2, 2, LOOKS[kind].seed);
    }
    (void)now;
}

/* a key's colour, all the way round the rainbow in an octave */
static uint16_t tone_rgb(uint32_t key)
{
    static const uint16_t C[7] = {RGB(255, 80, 100), RGB(255, 150, 40), RGB(255, 226, 60), RGB(80, 220, 110), RGB(50, 200, 255), RGB(130, 110, 255), RGB(255, 90, 220)};
    uint32_t v = key % 12u * 7u * 32u / 12u;
    return mix(C[v / 32u], C[(v / 32u + 1u) % 7u], v % 32u);
}

static void draw_bee(float x, float y, int side, uint32_t key, float young, uint32_t light, uint32_t now, int still, int32_t top)
{
    uint16_t c = tone_rgb(key);
    float flap = still && (now >> 9) % 3u ? 0.6f : (now / 34u) & 1u ? 1.0f : 0.35f, s = side ? 1.0f : -1.0f;
    int32_t i, x0 = (int32_t)x, y0 = (int32_t)y - top;
    if (y < (float)top - 40.0f || y > (float)(top + STRIP) + 40.0f)
        return;
    if (young > 0.0f) {                                    /* still a tone: a ball of light, and rings going out from it */
        float r = 5.0f + 30.0f * (1.0f - young);
        for (i = 0; i < 28; i++)
            cv_rect((int32_t)(x + r * fm_sin_turns((float)i / 28.0f)) - 1, (int32_t)(y + r * fm_sin_turns((float)i / 28.0f + 0.25f)) - 1 - top, 2, 2, mix(c, C_WHITE, (uint32_t)(20.0f * young)));
        disc(x, y, 3.0f + 5.0f * young, 12.0f, mix(c, C_WHITE, 14), c, (uint32_t)(30.0f * young), top);
        if (young > 0.55f)
            return;
    }
    disc(x, y, 5.0f, 7.0f, c, c, 9u + (light >> 4), top);      /* its note's light round it */
    disc(x - 2.0f - 1.5f * s, y - 6.0f, 1.5f + 3.0f * flap, 1.5f, RGB(236, 246, 255), RGB(200, 226, 255), 20, top);
    disc(x + 2.0f - 1.5f * s, y - 6.5f, 1.5f + 3.0f * flap, 1.5f, RGB(250, 253, 255), RGB(200, 226, 255), 20, top);
    disc(x - 2.5f * s, y, 4.6f, 0.0f, RGB(255, 204, 30), 0, 0, top);
    disc(x + 1.5f * s, y, 4.8f, 0.0f, RGB(255, 214, 40), 0, 0, top);
    cv_rect(x0 - (side ? 4 : -2), y0 - 4, 2, 9, RGB(60, 34, 20));
    cv_rect(x0 - (side ? 0 : 1), y0 - 4, 2, 9, RGB(60, 34, 20));
    cv_rect(x0 + (side ? 3 : -5), y0 - 2, 2, 2, RGB(40, 20, 20));      /* the eye, a feeler, the sting */
    cv_rect(x0 + (side ? 5 : -5), y0 - 6, 1, 3, RGB(60, 34, 20));
    cv_rect(x0 + (side ? 6 : -7), y0 - 7, 2, 2, c);
    cv_rect(x0 + (side ? -9 : 8), y0, 2, 1, RGB(60, 34, 20));
}

static void garden_moved(void)                             /* what the picture remembers from one frame to the next */
{
    uint32_t i, k, now = plat_ms();
    float slow = fm_minf(1.0f, (float)(now - gv.drawn) * (1.0f / 260.0f));
    gv.drawn = now;
    for (i = 0; i < NFLOWERS; i++) {
        uint32_t t = garden.tones[i], n = garden.knocks[i];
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
    uint32_t now = plat_ms(), i, k, strip, asleep = 0;
    float fx[NFLOWERS], fy[NFLOWERS], bx[BEE_SLOTS], by[BEE_SLOTS], young[BEE_SLOTS], t;
    uint8_t side[BEE_SLOTS], show[BEE_SLOTS];
    bee_t b[BEE_SLOTS];
    int32_t x, y;
    garden_moved();
    for (i = 0; i < NFLOWERS; i++) {                       /* one moment for all three strips */
        garden_head(i, &fx[i], &fy[i]);
        fx[i] += wind(i, now);
    }
    t = garden.now;
    for (i = 0; i < BEE_SLOTS; i++) {
        float on, ax, ay;
        b[i] = garden.bee[i];
        show[i] = b[i].is != BEE_NONE;
        if (!show[i])
            continue;
        on = garden_bee_at(&b[i], t, &bx[i], &by[i]);
        garden_bee_at(&b[i], t + 0.3f, &ax, &ay);
        side[i] = ax >= bx[i];
        young[i] = b[i].visits || b[i].is == BEE_SIT ? 0.0f : fm_clampf(1.0f - (t - b[i].t0) * 0.36f, 0.0f, 1.0f);
        if (b[i].is == BEE_ROAM && b[i].y0 < 225.0f)
            young[i] = 0.0f;
        if (on > 0.0f) {
            k = b[i].flower % NFLOWERS;
            bx[i] += on * wind(k, now);
            if (b[i].is == BEE_SIT && gv.open[k] < 0.15f && b[i].petal < PETALS_MAX) {      /* shut in: asleep */
                show[i] = 0;
                asleep |= 1u << k;
            } else if (!song.flower[k].open) {
                by[i] -= 24.0f * on;                       /* on top of the bud */
            } else {
                float a = petal_turn(k, b[i].petal ? (uint32_t)(b[i].petal - 1u) % song.flower[k].petals : 0u);
                bx[i] += on * 13.0f * fm_sin_turns(a);
                by[i] -= on * 13.0f * fm_sin_turns(a + 0.25f);
                if (b[i].is == BEE_SIT)
                    side[i] = fm_sin_turns(a) >= 0.0f;
            }
        }
    }
    for (strip = 0; strip < 240 / STRIP; strip++) {
        int32_t top = (int32_t)strip * STRIP;
        cv_begin(240, STRIP, C_BLACK);
        for (y = 0; y < STRIP; y++) {
            uint16_t *p = &cv_px[y * 240];
            int32_t v = (y + top) * 22, yy = y + top;
            uint16_t grass = swap16(mix(RGB(126, 206, 96), RGB(58, 150, 74), (uint32_t)clamp((yy - 168) * 32 / 72, 0, 32)));
            for (x = 0; x < 240; x++)
                p[x] = yy > knoll[x] ? grass : yy > hills[x] ? swap16(RGB(164, 222, 170)) : morning[clamp((v + (((x ^ y) & 1) * 2 + (y & 1)) * 16) >> 6, 0, 63)];
        }
        disc(206.0f, 30.0f, 15.0f, 26.0f, RGB(255, 246, 190), RGB(255, 244, 200), 18, top);
        for (i = 0; i < 2u; i++) {                         /* clouds */
            float cx = (float)((now / (130u + 50u * i) + i * 150u) % 320u) - 40.0f, cy = 34.0f + 34.0f * (float)i;
            disc(cx - 11.0f, cy + 2.0f, 7.0f, 0.0f, RGB(238, 250, 255), 0, 0, top);
            disc(cx, cy - 2.0f, 10.0f, 0.0f, RGB(244, 252, 255), 0, 0, top);
            disc(cx + 12.0f, cy + 2.0f, 7.0f, 0.0f, RGB(238, 250, 255), 0, 0, top);
        }
        for (i = 0; i < 40u; i++) {                        /* blades of grass, and small flowers: one for every few visits */
            x = (int32_t)(i * 97u % 239u);
            y = 192 + (int32_t)(i * 31u % 44u) - top;
            if (i < 22u)
                cv_rect(x, y - 3, 1, 4, RGB(44, 132, 66));
            else if (i - 22u < garden.visits / 3u) {
                uint16_t c = i % 3u == 0u ? RGB(255, 255, 255) : i % 3u == 1u ? RGB(255, 226, 90) : RGB(255, 160, 210);
                cv_rect(x - 1, y, 3, 1, c);
                cv_rect(x, y - 1, 1, 3, c);
            }
        }
        for (i = 0; i < NFLOWERS; i++) {                   /* the soil, lit under the picked one */
            float root = 36.0f + 56.0f * (float)i;
            limb(root - 9.0f, SOIL_Y + 2.0f - (float)top, root + 9.0f, SOIL_Y + 2.0f - (float)top, i == ui.flower ? 7.0f : 5.0f, i == ui.flower ? C_WHITE : RGB(104, 66, 44));
            if (i == ui.flower)
                limb(root - 9.0f, SOIL_Y + 2.0f - (float)top, root + 9.0f, SOIL_Y + 2.0f - (float)top, 5.0f, RGB(104, 66, 44));
            draw_flower(i, fx[i], fy[i], now, top);
        }
        for (i = 0; i < NFLOWERS; i++)
            if (asleep >> i & 1u)
                for (k = 0; k < 2u; k++) {                 /* z, z */
                    float z = (float)((now + k * 900u) % 1800u) / 1800.0f;
                    cv_text((int32_t)(fx[i] + 8.0f + 9.0f * z), (int32_t)(fy[i] - 26.0f - 16.0f * z) - top, &FONT_XS, "Z", RGB(70, 60, 130));
                }
        for (i = 0; i < BEE_SLOTS; i++)
            if (show[i])
                draw_bee(bx[i], by[i], side[i], b[i].key, young[i], gv.key_light[b[i].key % 27u], now + i * 17u, b[i].is == BEE_SIT, top);
        draw_msg(now, 0, top);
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
    else if (!strncmp(what, "tall", 4))
        *got = song.flower[atoi(what + 4) % NFLOWERS].tall;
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
