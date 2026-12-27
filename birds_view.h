/* SPDX-License-Identifier: MPL-2.0 */
/* The birds' picture and controls: a castle at dusk, the sling, the birds in the air and the six of them waiting below. In
 * app.c, by its canvas. */
#pragma once

static const char *const DRONE_NAME[NDRONES] = {"HUM", "REED", "ORGAN", "GLASS", "GROWL", "CHOIR"};
static const uint16_t BIRD_RGB[NBIRDS] = {RGB(255, 92, 80), RGB(255, 208, 60), RGB(90, 200, 255), RGB(120, 235, 120), RGB(255, 140, 220),
                                          RGB(245, 245, 255)};
static uint16_t dusk[64];
static uint8_t hill[240];
#define TRAIL 14
#define NDEBRIS 12
static struct {
    uint32_t aim_until, trail_at, seen_broken, seen_castle;
    uint8_t tx[NBIRDS][TRAIL], ty[NBIRDS][TRAIL];      /* the way behind each bird; ty 255: none */
    struct { float x, y, vx, vy; uint8_t on; } bit[NDEBRIS];
    uint8_t fall[NCOLS], from[NCOLS];                  /* blocks coming down: pixels to go, and from which row up */
    uint8_t other[2 * NBIRDS], has_other;              /* angles and speeds before the last shuffle */
    uint8_t was_on;
} bv;

static void birds_view_init(void)
{
    uint32_t i;
    for (i = 0; i < 64u; i++)
        dusk[i] = swap16(i < 40u ? mix(RGB(52, 28, 96), RGB(214, 84, 110), i * 32u / 40u) : mix(RGB(214, 84, 110), RGB(255, 176, 96), (i - 40u) * 32u / 24u));
    for (i = 0; i < 240u; i++)
        hill[i] = (uint8_t)(184.0f + 11.0f * fm_sin_turns((float)i / 170.0f + 0.1f) + 5.0f * fm_sin_turns((float)i / 61.0f));
    memset(bv.ty, 255, sizeof bv.ty);
}

/* --------------------------------------------------------------- controls --- */
static void bird_say(uint32_t b, const char *what)
{
    char t[24], n[12];
    t[0] = 0;
    text_cat(t, "BIRD ");
    int_text(b + 1u, n);
    text_cat(t, n);
    app_say(t, what);
}

/* does it fire: again and again, or only when its key is pressed */
static void bird_fire(uint32_t b, int on)
{
    song.bird_loop = (uint8_t)((song.bird_loop & ~(1u << b)) | (on ? 1u << b : 0u));
    ui.dirty = 1;
    bird_say(b, on ? "ON" : "OFF");
}

/* the lower octave's white keys F G A B C D shoot a bird, the upper octave's switch it on and off */
static void bird_key(uint32_t b, int upper)
{
    char t[8];
    ui.bird = (uint8_t)b;
    ctl.running = 1;
    if (upper) {
        bird_fire(b, !(song.bird_loop >> b & 1u));
        return;
    }
    bctl.shoot[b]++;
    note_name(birds_note(&song, b), t);
    bird_say(b, t);
}

static void bird_pick(int32_t e)
{
    ui.bird = (uint8_t)(((int32_t)ui.bird + e % NBIRDS + NBIRDS) % NBIRDS);
    bird_say(ui.bird, song.bird_loop >> ui.bird & 1u ? "ON" : "OFF");
    bv.aim_until = plat_ms() + 1200u;
}

static void bird_sound(void)
{
    uint8_t *s = &song.bird_sound[ui.bird];
    *s = (uint8_t)((*s + 1u) % NDRONES);
    ui.dirty = 1;
    app_say("DRONE", DRONE_NAME[*s]);
}

/* the picked bird's settings; with GLO held K3 and K4 are for all the birds */
static void bird_knob(uint32_t k, int32_t e)
{
    char t[24], n[12];
    uint32_t b = ui.bird;
    int all = plat_buttons() >> B_GLO & 1u;
    ui.dirty = 1;
    if (all && k == EN_K3) {
        song.bird_time = (uint8_t)clamp(song.bird_time + e, 1, TIME_MAX);
        int_text(song.bird_time, t);
        app_say("FLIGHT TIME", t);
    } else if (all && k == EN_K4) {
        song.bird_ring = (uint8_t)clamp(song.bird_ring + e, 1, RING_MAX);
        int_text(song.bird_ring, t);
        app_say("RING ON", t);
    } else if (k == EN_K1) {
        song.bird_ang[b] = (uint8_t)clamp(song.bird_ang[b] + e, AIM_MIN, AIM_MAX);
        int_text(song.bird_ang[b] * 5u, t);
        note_name(birds_note(&song, b), n);
        text_cat(t, " ");
        text_cat(t, n);
        app_say("ANGLE", t);
        bv.aim_until = plat_ms() + 1800u;
    } else if (k == EN_K2) {
        song.bird_vol[b] = (uint8_t)clamp(song.bird_vol[b] + e, 0, LOUD_MAX);
        int_text(song.bird_vol[b], t);
        app_say("VOLUME", t);
    } else if (k == EN_K3) {
        song.bird_push[b] = (uint8_t)clamp(song.bird_push[b] + e, 1, PUSH_MAX);
        int_text(song.bird_push[b], t);
        app_say("SPEED", t);
        bv.aim_until = plat_ms() + 1800u;
    } else {
        bird_fire(b, e > 0);
    }
}

static int birds_shuffled(void) { return bv.has_other; }

static void swap_birds(void)
{
    uint32_t i;
    for (i = 0; i < NBIRDS; i++) {
        uint8_t a = song.bird_ang[i], p = song.bird_push[i];
        song.bird_ang[i] = bv.other[i];
        song.bird_push[i] = bv.other[NBIRDS + i];
        bv.other[i] = a;
        bv.other[NBIRDS + i] = p;
    }
}

/* new angles and speeds: for each bird a way that ends on the screen, well out from the sling */
static void shuffle_birds(void)
{
    uint32_t i, tries, c, r;
    ui.seed ^= plat_ms() * 2654435761u + 1u;
    if (!ui.seed)
        ui.seed = 1;
    for (i = 0; i < NBIRDS; i++) {
        bv.other[i] = song.bird_ang[i];
        bv.other[NBIRDS + i] = song.bird_push[i];
        for (tries = 0; tries < 12u; tries++) {
            bird_t f;
            song.bird_ang[i] = (uint8_t)(3u + (rnd() >> 9) % 13u);
            song.bird_push[i] = (uint8_t)(6u + (rnd() >> 9) % 14u);
            birds_shoot(&song, i, &f);
            while (f.on && birds_fly(&f, birds.height, birds.castle % NLEVELS, 0.03f, &c, &r) == BIRD_FLEW)
                ;
            if (f.x > 90.0f && f.x < 238.0f)
                break;
        }
    }
    bv.has_other = 1;
}

/* ----------------------------------------------------------------- screen --- */
/* a disc r wide with light round it to r + glow, strength 0..32 */
static void disc(float cx, float cy, float r, float glow, uint16_t body, uint16_t halo, uint32_t strength, int32_t top)
{
    float o = r + glow;
    int32_t x, y, xa = clamp((int32_t)(cx - o), 0, 239), xb = clamp((int32_t)(cx + o) + 1, 0, 239);
    int32_t ya = (int32_t)(cy - o), yb = (int32_t)(cy + o) + 1;
    ya = ya < top ? top : ya;
    yb = yb > top + STRIP - 1 ? top + STRIP - 1 : yb;
    for (y = ya; y <= yb; y++) {
        uint16_t *p = &cv_px[(y - top) * 240];
        float dy = (float)y - cy;
        for (x = xa; x <= xb; x++) {
            float dx = (float)x - cx, d2 = dx * dx + dy * dy, d;
            if (d2 >= o * o)
                continue;
            d = r - fm_sqrtf(d2 + 1e-3f);
            if (d >= 1.0f)
                p[x] = swap16(body);
            else if (d > 0.0f)
                p[x] = swap16(mix(swap16(p[x]), body, (uint32_t)(32.0f * d)));
            else if (strength)
                p[x] = swap16(mix(swap16(p[x]), halo, (uint32_t)((1.0f + d / (glow + 0.01f)) * (float)strength)));
        }
    }
}

/* a bird looking along ux, uy; level: how loud its drone is */
static void draw_bird(float x, float y, float ux, float uy, uint16_t c, float level, uint32_t now, int flying, int32_t top)
{
    int32_t i, side = ux < 0.0f ? -1 : 1, xi, yi;
    float flap = flying ? fm_sin_turns((float)(now % 240u) / 240.0f) : 0.0f;
    if (y < (float)top - 30.0f || y > (float)(top + STRIP) + 30.0f)
        return;
    disc(x, y, 7.0f, 3.0f + 15.0f * level, c, c, (uint32_t)(26.0f * level), top);
    disc(x - 1.0f * (float)side, y + 3.0f, 4.0f, 0.0f, mix(c, C_WHITE, 18), c, 0, top);        /* the belly */
    for (i = 0; i < 7; i++)                                /* the beak */
        cv_rect((int32_t)(x + ux * (6.0f + (float)i)) - (i < 4), (int32_t)(y + uy * (6.0f + (float)i)) - (6 - i) / 3 - top, 1 + (i < 4), 1 + 2 * ((6 - i) / 3),
                RGB(255, 160, 30));
    for (i = 0; i < 9; i++)                                /* the wing, and two tail feathers */
        cv_rect((int32_t)x - side * (i - 1), (int32_t)(y - flap * (float)i) - top, 1, 4 - i / 3, mix(c, RGB(40, 10, 60), 12));
    cv_rect((int32_t)(x - ux * 9.0f) - 1, (int32_t)(y - uy * 9.0f) - 2 - top, 3, 2, mix(c, RGB(40, 10, 60), 14));
    cv_rect((int32_t)(x - ux * 9.0f) - 1, (int32_t)(y - uy * 9.0f) + 1 - top, 3, 2, mix(c, RGB(40, 10, 60), 14));
    xi = (int32_t)x + side * 3;
    yi = (int32_t)y - 3 - top;
    cv_rect(xi - 1, yi - 1, 4, 4, C_WHITE);
    cv_rect(xi + (side > 0), yi, 2, 2, RGB(30, 10, 40));
    cv_rect(xi - 2, yi - 3, 5, 1, RGB(50, 16, 40));        /* a stern brow */
}

static void draw_block(int32_t x, int32_t y, uint32_t c, uint32_t r, int32_t top)
{
    uint16_t s = (c + r) & 1u ? RGB(150, 138, 160) : RGB(134, 122, 148);
    y -= top;
    if (y < -BLOCK || y > STRIP)
        return;
    cv_rect(x, y, BLOCK, BLOCK, RGB(78, 66, 98));
    cv_rect(x, y, BLOCK - 1, BLOCK - 1, s);
    cv_rect(x, y, BLOCK - 1, 1, RGB(196, 184, 200));
    if ((c * 2u + r) % 5u == 2u) {                         /* a lit window */
        cv_rect(x + 3, y + 3, 4, 6, RGB(60, 40, 76));
        cv_rect(x + 4, y + 4, 2, 5, RGB(255, 206, 96));
    }
}

static void draw_castle(int32_t top)
{
    uint32_t c, r;
    for (c = 0; c < NCOLS; c++) {
        uint32_t h = birds.height[c];
        int32_t x = CASTLE_X + (int32_t)c * BLOCK, y = 0;
        for (r = 0; r < h; r++) {
            y = (int32_t)GROUND_Y - (int32_t)(r + 1u) * BLOCK - (r >= bv.from[c] ? bv.fall[c] : 0);
            draw_block(x, y, c, r, top);
        }
        if (h) {                                           /* battlements */
            cv_rect(x, y - 4 - top, 4, 4, RGB(150, 138, 160));
            cv_rect(x + 7, y - 4 - top, 4, 4, RGB(150, 138, 160));
        }
    }
}

static void draw_obstacles(int32_t top)
{
    uint32_t i;
    int32_t y;
    for (i = 0; i < NOBST; i++) {
        const obst_t *o = &OBST[birds.castle % NLEVELS][i];
        if (o->x1) {
            for (y = o->y0; y < o->y1; y += 6)             /* planks */
                cv_rect(o->x0, y - top, o->x1 - o->x0, y + 6 > o->y1 ? o->y1 - y : 5, (y / 6) & 1 ? RGB(150, 92, 50) : RGB(170, 108, 60));
            cv_rect(o->x0, o->y0 - top, o->x1 - o->x0, 2, RGB(226, 166, 104));
            cv_rect(o->x0, o->y0 - top, 2, o->y1 - o->y0, RGB(96, 56, 36));
            cv_rect(o->x1 - 2, o->y0 - top, 2, o->y1 - o->y0, RGB(96, 56, 36));
        } else if (o->y1) {
            disc(o->x0, o->y0, o->y1, 0.0f, RGB(236, 70, 96), C_BLACK, 0, top);
            disc((float)o->x0 - 4.0f, (float)o->y0 - 4.0f, 3.0f, 0.0f, RGB(255, 170, 180), C_BLACK, 0, top);
            for (y = 0; y < 14; y++)
                cv_rect(o->x0 + ((y >> 2) & 1), o->y0 + o->y1 + y - top, 1, 1, RGB(250, 220, 220));
        }
    }
}

/* the sling, its band drawn back the way the picked bird goes */
static void draw_sling(int32_t top)
{
    int32_t i;
    for (i = 0; i < 24; i++)
        cv_rect(28, (int32_t)GROUND_Y - 24 + i - top, 4, 1, RGB(110, 62, 34));
    for (i = 0; i < 12; i++) {
        cv_rect(28 - i / 2, (int32_t)GROUND_Y - 24 - i - top, 3, 1, RGB(140, 82, 44));
        cv_rect(29 + i / 2, (int32_t)GROUND_Y - 24 - i - top, 3, 1, RGB(140, 82, 44));
    }
}

static void birds_moved(uint32_t now)                      /* what the picture remembers from one frame to the next */
{
    uint32_t i, k;
    if (birds.castle != bv.seen_castle) {
        char t[12];
        bv.seen_castle = birds.castle;
        int_text(birds.castle + 1u, t);
        app_say("CASTLE", t);
    }
    if (birds.broken != bv.seen_broken) {
        uint32_t c = birds.broke_col % NCOLS;
        bv.seen_broken = birds.broken;
        bv.from[c] = birds.broke_row;
        bv.fall[c] = BLOCK;
        for (i = 0, k = 0; i < NDEBRIS && k < 5u; i++)
            if (!bv.bit[i].on) {
                bv.bit[i].on = 24;
                bv.bit[i].x = (float)(CASTLE_X + (int32_t)c * BLOCK + 5);
                bv.bit[i].y = GROUND_Y - (float)(birds.broke_row * BLOCK + 5);
                bv.bit[i].vx = (float)k - 2.0f;
                bv.bit[i].vy = -2.5f - 0.4f * (float)(rnd() >> 9 & 3u);
                k++;
            }
    }
    for (i = 0; i < NDEBRIS; i++)
        if (bv.bit[i].on) {
            bv.bit[i].on--;
            bv.bit[i].vy += 0.35f;
            bv.bit[i].x += bv.bit[i].vx;
            bv.bit[i].y += bv.bit[i].vy;
        }
    for (i = 0; i < NCOLS; i++)
        bv.fall[i] = (uint8_t)(bv.fall[i] > 2u ? bv.fall[i] - 2u : 0u);
    for (i = 0; i < NBIRDS; i++)
        if (birds.bird[i].on && birds.bird[i].age < 60u && !(bv.was_on >> i & 1u))
            memset(bv.ty[i], 255, TRAIL);
    if (now - bv.trail_at >= 110u) {
        bv.trail_at = now;
        for (i = 0; i < NBIRDS; i++) {
            const bird_t *f = &birds.bird[i];
            for (k = TRAIL - 1u; k; k--) {
                bv.tx[i][k] = bv.tx[i][k - 1u];
                bv.ty[i][k] = bv.ty[i][k - 1u];
            }
            bv.tx[i][0] = (uint8_t)clamp((int32_t)f->x, 0, 255);
            bv.ty[i][0] = f->on && f->y >= 0.0f && f->x >= 0.0f && f->x < 240.0f ? (uint8_t)f->y : 255u;
        }
    }
    for (i = 0; i < NBIRDS; i++)
        bv.was_on = (uint8_t)((bv.was_on & ~(1u << i)) | (birds.bird[i].on ? 1u << i : 0u));
}

#define NAIM 40                          /* dots at most, to show the way */
static void draw_birds(void)
{
    uint32_t now = plat_ms(), i, k, strip, dots = 0, c, r;
    uint8_t ax[NAIM], ay[NAIM];
    float level[NBIRDS];
    bird_t f, b[NBIRDS];
    int32_t x, y;
    birds_moved(now);
    for (i = 0; i < NBIRDS; i++) {                         /* one moment for all three strips */
        b[i] = birds.bird[i];
        level[i] = birds.level[i];
    }
    if (now < bv.aim_until) {                              /* the picked bird's way, until it runs into something */
        birds_shoot(&song, ui.bird, &f);
        for (k = 0; dots < NAIM && f.on; k++) {
            if (k % 8u == 7u && f.y >= 0.0f && f.x < 240.0f) {
                ax[dots] = (uint8_t)f.x;
                ay[dots++] = (uint8_t)f.y;
            }
            if (birds_fly(&f, birds.height, birds.castle % NLEVELS, 0.035f, &c, &r) != BIRD_FLEW)
                break;
        }
    }
    for (strip = 0; strip < 240 / STRIP; strip++) {
        int32_t top = (int32_t)strip * STRIP;
        cv_begin(240, STRIP, C_BLACK);
        for (y = 0; y < STRIP; y++) {
            uint16_t *p = &cv_px[y * 240];
            int32_t v = (y + top) * 20;
            if (y + top >= (int32_t)GROUND_Y) {
                cv_rect(0, y, 240, 1, y + top < (int32_t)GROUND_Y + 2 ? RGB(130, 190, 90) : RGB(38, 44, 66));
                continue;
            }
            for (x = 0; x < 240; x++)
                p[x] = y + top > hill[x] ? swap16(RGB(96, 48, 104)) : dusk[clamp((v + (((x ^ y) & 1) * 2 + (y & 1)) * 16) >> 6, 0, 63)];
        }
        disc(66.0f, 142.0f, 17.0f, 26.0f, RGB(255, 226, 150), RGB(255, 200, 120), 12, top);
        for (i = 0; i < 9u; i++)                           /* the first stars */
            cv_rect((int32_t)(i * 67u % 233u) + 3, (int32_t)(i * 29u % 58u) + 6 - top, 1 + (((now >> 9) + i) % 5u == 0u), 1, RGB(255, 236, 220));
        draw_obstacles(top);
        draw_castle(top);
        draw_sling(top);
        for (i = 0; i < NBIRDS; i++)
            for (k = 0; k < TRAIL; k++)
                if (bv.ty[i][k] != 255u && k % 2u == 0u) {
                    int32_t s = k < 5u ? 3 : 2;
                    cv_rect(bv.tx[i][k] - 1, bv.ty[i][k] - 1 - top, s, s, mix(BIRD_RGB[i], C_WHITE, 14));
                }
        for (i = 0; i < dots; i++)
            cv_rect(ax[i] - 1, ay[i] - 1 - top, 2, 2, C_WHITE);
        if (!b[ui.bird].on)                                /* the picked bird sits in the sling */
            draw_bird(BIRD_X0, BIRD_Y0, 1.0f, 0.0f, BIRD_RGB[ui.bird], fm_minf(level[ui.bird], 1.0f), now, 0, top);
        for (i = 0; i < NBIRDS; i++)
            if (b[i].on) {
                float v = fm_sqrtf(b[i].vx * b[i].vx + b[i].vy * b[i].vy) + 0.01f;
                draw_bird(b[i].x, b[i].y, b[i].vx / v, b[i].vy / v, BIRD_RGB[i], fm_minf(level[i], 1.0f), now + i * 90u, 1, top);
                if (b[i].y < -8.0f)                        /* above the screen: a mark where it is */
                    cv_rect((int32_t)b[i].x - 3, 1 - top, 7, 3, BIRD_RGB[i]);
            }
        for (i = 0; i < NDEBRIS; i++)
            if (bv.bit[i].on)
                cv_rect((int32_t)bv.bit[i].x - 1, (int32_t)bv.bit[i].y - 1 - top, 3, 3, RGB(196, 184, 200));
        for (i = 0; i < NBIRDS; i++) {                     /* the six: a bar as loud as each drone with a mark at its volume, a ring round those that fire, the picked one framed */
            int32_t cx = 20 + 40 * (int32_t)i, cy = 228 - top;
            if (top < 160)
                break;
            if (i == ui.bird) {
                cv_rect(cx - 19, cy - 11, 38, 1, C_WHITE);
                cv_rect(cx - 19, cy + 10, 38, 1, C_WHITE);
                cv_rect(cx - 19, cy - 11, 1, 22, C_WHITE);
                cv_rect(cx + 18, cy - 11, 1, 22, C_WHITE);
            }
            if (song.bird_loop >> i & 1u)
                disc((float)cx - 6.0f, 228.0f, 9.0f, 0.0f, C_WHITE, 0, 0, top);
            disc((float)cx - 6.0f, 228.0f, 7.5f, 0.0f, RGB(38, 44, 66), 0, 0, top);
            disc((float)cx - 6.0f, 228.0f, 6.0f, 0.0f, BIRD_RGB[i], 0, 0, top);
            cv_rect(cx + 8, cy - 7, 5, 15, RGB(70, 78, 108));
            k = (uint32_t)fm_clampf(level[i] * 10.5f, 0.0f, 15.0f);
            cv_rect(cx + 8, cy + 8 - (int32_t)k, 5, (int32_t)k, BIRD_RGB[i]);
            cv_rect(cx + 6, cy + 7 - (int32_t)song.bird_vol[i] * 14 / LOUD_MAX, 9, 1, C_WHITE);
        }
        draw_msg(now, 0, top);
        cv_blit(0, (uint32_t)top);
        input();
    }
}

#ifdef PLAT_HOST
static int birds_expect(const char *what, int *got)
{
    uint32_t i;
    if (!strcmp(what, "bird"))
        *got = ui.bird;
    else if (!strcmp(what, "shot"))
        *got = (int)birds.shot;
    else if (!strcmp(what, "broken"))
        *got = (int)birds.broken;
    else if (!strcmp(what, "knocked"))
        *got = (int)birds.knocks;
    else if (!strcmp(what, "castle"))
        *got = (int)birds.castle;
    else if (!strcmp(what, "birdloop"))
        *got = song.bird_loop;
    else if (!strcmp(what, "birdtime"))
        *got = song.bird_time;
    else if (!strcmp(what, "birdring"))
        *got = song.bird_ring;
    else if (!strcmp(what, "flying"))
        for (*got = 0, i = 0; i < NBIRDS; i++)
            *got += birds.bird[i].on;
    else if (!strncmp(what, "drone", 5))                   /* a drone's loudness, in hundredths */
        *got = (int)(100.0f * birds.level[atoi(what + 5) % NBIRDS]);
    else if (!strncmp(what, "birdnote", 8))
        *got = birds_note(&song, (uint32_t)atoi(what + 8) % NBIRDS);
    else if (!strncmp(what, "birdang", 7))
        *got = song.bird_ang[atoi(what + 7) % NBIRDS];
    else if (!strncmp(what, "birdpush", 8))
        *got = song.bird_push[atoi(what + 8) % NBIRDS];
    else if (!strncmp(what, "birdvol", 7))
        *got = song.bird_vol[atoi(what + 7) % NBIRDS];
    else if (!strncmp(what, "birdsound", 9))
        *got = song.bird_sound[atoi(what + 9) % NBIRDS];
    else
        return 0;
    return 1;
}
#endif
