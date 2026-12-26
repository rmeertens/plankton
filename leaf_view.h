/* SPDX-License-Identifier: MPL-2.0 */
/* The leaves' picture: a tree in green light, its leaves, the launcher in the water and the fish. In app.c, by its canvas. */
#pragma once

static const uint16_t LEAF_EDGE[3] = {RGB(60, 225, 60), RGB(250, 225, 50), RGB(245, 50, 30)};     /* by heat: green, yellow, red */
static const uint16_t LEAF_DEEP[3] = {RGB(40, 130, 30), RGB(150, 130, 20), RGB(135, 25, 15)};
#define HEAT_HIT 0.2f                    /* of what a leaf lacks to red, what a fish adds */
#define HEAT_FADE 10.0f                  /* seconds until about a third of its heat is left */
static uint16_t meadow[64];
static uint8_t leaf_wide[65];            /* a leaf's half width along it, 0 .. 255 */

static void leaf_view_init(void)
{
    uint32_t i;
    for (i = 0; i < 64u; i++)
        meadow[i] = swap16(mix(RGB(118, 210, 62), RGB(40, 92, 26), i >> 1));
    for (i = 0; i <= 64u; i++) {
        float t = (float)i / 64.0f, a = fm_sqrtf(t) * (1.0f - t) * 2.598f;     /* round by the stem, a point at the tip */
        leaf_wide[i] = (uint8_t)(255.0f * a);
    }
}

/* the leaves' colours: warmer by every fish since the last frame, and greener with time */
static void leaf_heat(uint32_t now)
{
    static uint32_t seen[NLEAVES], at;
    float keep = fm_maxf(0.0f, 1.0f - (float)(now - at) / (1000.0f * HEAT_FADE));
    uint32_t i;
    for (i = 0; i < NLEAVES; i++) {
        uint32_t h = play.leaf_struck[i], n = h - seen[i];
        ui.leaf_heat[i] *= keep;
        for (n = n > 8u ? 8u : n; n; n--)
            ui.leaf_heat[i] += HEAT_HIT * (1.0f - ui.leaf_heat[i]);
        seen[i] = h;
    }
    at = now;
}

static uint16_t heat_color(const uint16_t *c, float heat)
{
    uint32_t h = (uint32_t)(64.0f * heat);
    return h < 32u ? mix(c[0], c[1], h) : mix(c[1], c[2], h - 32u);
}

/* a leaf from x, y pointing along ux, uy; light 0..255: just struck; picked: a white edge */
static void draw_leaf(float x0, float y0, float ux, float uy, float len, float half, uint16_t edge, uint16_t deep, uint32_t light,
                      int picked, int32_t top)
{
    float x1 = x0 + ux * len, y1 = y0 + uy * len, k = 64.0f / len;
    int32_t xa = (int32_t)(fm_minf(x0, x1) - half), xb = (int32_t)(fm_maxf(x0, x1) + half) + 1, x, y;
    int32_t ya = (int32_t)(fm_minf(y0, y1) - half), yb = (int32_t)(fm_maxf(y0, y1) + half) + 1;
    uint16_t lit = mix(edge, C_WHITE, light >> 4), low = mix(deep, edge, light >> 3);
    xa = xa < 0 ? 0 : xa;
    xb = xb > 239 ? 239 : xb;
    ya = ya < top ? top : ya;
    yb = yb > top + STRIP - 1 ? top + STRIP - 1 : yb;
    for (y = ya; y <= yb; y++) {
        uint16_t *p = &cv_px[(y - top) * 240];
        float py = (float)y - y0, a = ((float)xa - x0) * ux + py * uy, b = ((float)xa - x0) * uy - py * ux;
        for (x = xa; x <= xb; x++, a += ux, b += uy) {
            float w, in, side;
            if (a < 0.0f || a > len)
                continue;
            side = fm_fabsf(b);
            w = (float)leaf_wide[(uint32_t)(a * k)] * half * (1.0f / 255.0f);
            in = w - side;
            if (side < 0.9f)
                p[x] = swap16(picked ? C_WHITE : RGB(150, 150, 140));          /* the rib, which the fish bounce off */
            else if (in > 0.0f) {
                uint16_t c = mix(low, lit, (uint32_t)(32.0f * side / w));
                if (picked && in < 2.0f)
                    c = C_WHITE;
                p[x] = swap16(in < 1.0f ? mix(swap16(p[x]), c, (uint32_t)(32.0f * in)) : c);
            }
        }
    }
}

/* a fish: a round body, a tail behind, an eye ahead */
static void draw_fish(const fish_t *f, uint32_t now, int32_t top)
{
    float v = fm_sqrtf(f->vx * f->vx + f->vy * f->vy) + 1.0f, ux = f->vx / v, uy = f->vy / v;
    float wag = 0.16f * fm_sin_turns((float)(now % 200u) / 200.0f), tx = -ux + wag * uy, ty = -uy - wag * ux;
    int32_t x, y, x0 = (int32_t)f->x, y0 = (int32_t)f->y - top;
    if (y0 < -18 || y0 > STRIP + 18)
        return;
    for (y = -16; y <= 16; y++) {
        uint16_t *p;
        if (y0 + y < 0 || y0 + y >= STRIP)
            continue;
        p = &cv_px[(y0 + y) * 240];
        for (x = -16; x <= 16; x++) {
            float px = (float)x, py = (float)y, r2 = px * px + py * py;
            float a = px * tx + py * ty, b = px * ty - py * tx, ta = (a - 10.0f) * 0.2f, tb = b * 0.42f;
            if (x0 + x < 0 || x0 + x > 239)
                continue;
            if (r2 < 49.0f)
                p[x0 + x] = swap16(mix(RGB(255, 70, 215), RGB(150, 15, 150), (uint32_t)(r2 * 0.65f)));
            else if (ta * ta + tb * tb < 1.0f)
                p[x0 + x] = swap16(RGB(250, 235, 90));
        }
    }
    x = x0 + (int32_t)(ux * 3.5f);
    y = y0 + (int32_t)(uy * 3.5f) - 2;
    cv_rect(x - 1, y - 1, 4, 4, C_WHITE);
    cv_rect(x, y, 2, 2, RGB(30, 10, 60));
}

static void bubble(int32_t x, int32_t y, uint16_t c)
{
    cv_rect(x - 1, y - 3, 3, 1, c);
    cv_rect(x - 1, y + 3, 3, 1, c);
    cv_rect(x - 3, y - 1, 1, 3, c);
    cv_rect(x + 3, y - 1, 1, 3, c);
    cv_rect(x + 1, y - 1, 1, 1, C_WHITE);
}

/* the way the next fish will go, worked out as the engine will, a dot every 40 ms, until its second bounce */
#define NAIM 40
static uint32_t aim_dots(uint8_t *xs, uint8_t *ys)
{
    leaf_t l[NLEAVES];
    fish_t f;
    float hit;
    uint32_t i, n = 0, t;
    for (i = 0; i < NLEAVES; i++)
        eng_leaf(&song, i, &l[i]);
    eng_launch(&song, &f);
    for (t = 0; f.on && f.bounces < 2u && n < NAIM; t++) {
        if (t % 28u == 0u && f.x >= 0.0f && f.x < 240.0f && f.y >= 0.0f && f.y < 240.0f) {
            xs[n] = (uint8_t)f.x;
            ys[n++] = (uint8_t)f.y;
        }
        eng_fly(&f, l, &hit);
    }
    return n;
}

static void draw_leaves(void)
{
    static uint32_t seen_hits[NLEAVES], seen_splash, splash_at;
    static const uint8_t BX[9] = {14, 41, 66, 92, 118, 176, 197, 214, 231};
    uint32_t now = plat_ms(), i, strip, dots = 0;
    uint8_t ax[NAIM], ay[NAIM];
    fish_t fish[NFISH];
    leaf_t l[NLEAVES];
    int32_t x, y, wave[60], sx = (int32_t)play.splash_x;
    float turn = (float)song.aim / ANGLES;
    for (i = 0; i < NFISH; i++)                            /* one moment for all three strips */
        fish[i] = play.fish[i];
    for (i = 0; i < NLEAVES; i++) {
        uint32_t h = play.leaf_hits[i];
        eng_leaf(&song, i, &l[i]);
        ui.leaf_flash[i] = h != seen_hits[i] ? 255u : (uint8_t)(ui.leaf_flash[i] - (ui.leaf_flash[i] + 5u) / 6u);
        seen_hits[i] = h;
    }
    leaf_heat(now);
    if (play.splashes != seen_splash) {
        seen_splash = play.splashes;
        splash_at = now;
    }
    for (i = 0; i < 60u; i++) {                            /* the water's edge, and a splash's ring running out */
        float w = 1.5f * fm_sin_turns((float)((now + i * 90u) % 2600u) / 2600.0f), age = (float)(now - splash_at) / 1000.0f, d;
        if (seen_splash && age < 0.8f) {
            d = fm_fabsf((float)((int32_t)i * 4 + 2 - sx)) - 70.0f * age;
            w -= fm_maxf(0.0f, 9.0f - fm_fabsf(d)) * (0.8f - age);
        }
        wave[i] = (int32_t)(WATER_Y + w);
    }
    if (now < ui.aim_until)
        dots = aim_dots(ax, ay);
    for (strip = 0; strip < 240 / STRIP; strip++) {
        int32_t top = (int32_t)strip * STRIP;
        cv_begin(240, STRIP, C_BLACK);
        for (y = 0; y < STRIP; y++) {
            uint16_t *p = &cv_px[y * 240];
            int32_t v = (y + top) * 17, half = 1 + (y + top) / 26;
            for (x = 0; x < 240; x++)
                p[x] = meadow[clamp((v + (((x ^ y) & 1) * 2 + (y & 1)) * 16) >> 6, 0, 63)];
            if (y + top > 14)                              /* the stem, wider to the ground */
                cv_rect(154 - half, y, 2 * half + 1, 1, RGB(120, 56, 20));
        }
        for (i = 0; i < 9u; i++)
            bubble(BX[i] + (int32_t)(5.0f * fm_sin_turns((float)((now + i * 700u) % 3000u) / 3000.0f)),
                   250 - (int32_t)((now / (34u + 7u * (i * 5u % 9u)) + i * 83u) % 270u) - top, RGB(170, 240, 120));
        for (i = 0; i < NLEAVES; i++)
            draw_leaf(l[i].x, l[i].y, l[i].ux, l[i].uy, l[i].len, 7.0f + l[i].len * 0.14f, heat_color(LEAF_EDGE, ui.leaf_heat[i]),
                      heat_color(LEAF_DEEP, ui.leaf_heat[i]), ui.leaf_flash[i], i == ui.leaf, top);
        for (i = 0; i < dots; i++)
            cv_rect(ax[i] - 1, ay[i] - 1 - top, 2, 2, C_WHITE);
        for (i = 0; i < NFISH; i++)
            if (fish[i].on)
                draw_fish(&fish[i], now, top);
        draw_leaf(26.0f, 218.0f, fm_sin_turns(turn), -fm_sin_turns(turn + 0.25f), 48.0f, 13.0f, RGB(90, 235, 90), RGB(30, 120, 40),
                  0, now < ui.aim_until, top);
        for (x = 0; x < 240; x++)                          /* the water, over the feet of it all */
            for (y = wave[x >> 2] - top < 0 ? 0 : wave[x >> 2] - top; y < STRIP; y++) {
                uint16_t *p = &cv_px[y * 240 + x];
                *p = y + top < wave[x >> 2] + 2 ? swap16(RGB(150, 230, 235)) : swap16(mix(swap16(*p), RGB(50, 150, 185), 20));
            }
        draw_msg(now, 0, top);
        cv_blit(0, (uint32_t)top);
        input();
    }
}
