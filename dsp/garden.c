/* SPDX-License-Identifier: MPL-2.0 */
#include "garden.h"
#include "plat.h"
#include "fastmath.h"

#define SR 44100.0f

garden_ctl_t gctl;
garden_play_t garden;

static uint32_t seen_w, count, seed = 0x6B79A3C5u;

static const uint8_t KIND_INST[NKINDS] = {1, 3, 6, 4, 7, 0};    /* electric piano, glass, bell, kalimba, flute, swell */
static const float KIND_LEVEL[NKINDS] = {0.75f, 1.0f, 0.9f, 1.0f, 0.9f, 1.15f};

void garden_defaults(song_t *s)
{
    static const flower_t F[NFLOWERS] = {{8, 8, 6, 0}, {4, 7, 8, 1}, {6, 0, 7, 2}, {2, 8, 5, 4}};
    uint32_t i;
    for (i = 0; i < NFLOWERS; i++)
        s->flower[i] = F[i];
}

int garden_ok(const song_t *s)
{
    uint32_t i;
    for (i = 0; i < NFLOWERS; i++)
        if (s->flower[i].size < 1u || s->flower[i].size > LILY_MAX || s->flower[i].open > OPEN_MAX ||
            s->flower[i].petals < PETALS_MIN || s->flower[i].petals > PETALS_MAX || s->flower[i].kind >= NKINDS)
            return 0;
    return 1;
}

static uint32_t rnd(void)
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed >> 7;
}

/* ------------------------------------------------------------------ notes --- */
int32_t garden_note(const song_t *s, uint32_t f) { return eng_degree(s, 48, LILY_MAX - (uint32_t)s->flower[f].size); }

int32_t garden_key_note(const song_t *s, uint32_t key) { return eng_snap(s, 53 + (int32_t)key) + 12 * s->octave; }

/* the flower's notes go up its chord; the bee's own comes between them, in the octave above the flower's */
int32_t garden_tone(const song_t *s, uint32_t f, uint32_t key, uint32_t petal)
{
    static const uint8_t UP[PETALS_MAX / 2] = {0, 2, 4, 3};
    int32_t low = garden_note(s, f);
    if (petal & 1u)
        return low + (garden_key_note(s, key) - low + 120) % 12;
    return eng_degree(s, 48, LILY_MAX - (uint32_t)s->flower[f].size + UP[petal / 2u % (PETALS_MAX / 2)]);
}

/* ------------------------------------------------------------------- bees --- */
void garden_head(uint32_t f, float *x, float *y)
{
    *x = f & 1u ? 178.0f : 62.0f;
    *y = f & 2u ? 178.0f : 62.0f;
}

float garden_bee_at(const bee_t *b, float now, float *x, float *y)
{
    float x1 = b->x1, y1 = b->y1, t = 1.0f, on = 0.0f, s, bow;
    if (b->is == BEE_FLY || b->is == BEE_SIT)
        garden_head(b->flower, &x1, &y1);
    if (b->is != BEE_SIT)
        t = fm_clampf((now - b->t0) / fm_maxf(b->t1 - b->t0, 0.5f), 0.0f, 1.0f);
    s = t * t * (3.0f - 2.0f * t);
    if (b->is == BEE_FLY || b->is == BEE_SIT)
        on = s;
    bow = 4.0f * t * (1.0f - t);                       /* not straight, and dancing a little */
    *x = b->x0 + (x1 - b->x0) * s + 7.0f * bow * fm_sin_turns(0.31f * (now - b->t0));
    *y = b->y0 + (y1 - b->y0) * s - 16.0f * bow + 5.0f * bow * fm_sin_turns(0.23f * (now - b->t0) + 0.2f);
    return on;
}

uint32_t garden_bees(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < BEE_SLOTS; i++)
        n += garden.bee[i].is != BEE_NONE && garden.bee[i].is != BEE_AWAY;
    return n;
}

/* off from where it is now. The arrival is on an eighth, so that its tones are in time */
static void leave(bee_t *b, float now, uint8_t is, uint32_t steps)
{
    float x, y;
    garden_bee_at(b, now, &x, &y);
    b->x0 = x;
    b->y0 = y;
    b->t0 = now;
    b->t1 = (float)(((uint32_t)now + steps + 1u) & ~1u);
    b->is = is;
    b->petal = 0;
}

static void send_away(bee_t *b, float now)
{
    leave(b, now, BEE_AWAY, 9);
    b->x1 = b->x0 < 120.0f ? b->x0 - 50.0f : b->x0 + 50.0f;
    b->y1 = -30.0f;
}

/* on to a flower that no other bee has or is after: the further open, the likelier. None: about in the air for a while */
static void choose(bee_t *b, float now, uint32_t not)
{
    uint32_t i, all = 0, pick, w[NFLOWERS];
    float x, y, fx, fy;
    for (i = 0; i < NFLOWERS; i++)
        w[i] = i == not ? 0u : 1u + song.flower[i].open;
    for (i = 0; i < BEE_SLOTS; i++)
        if (garden.bee[i].is == BEE_FLY || garden.bee[i].is == BEE_SIT)
            w[garden.bee[i].flower] = 0;
    for (i = 0; i < NFLOWERS; i++)
        all += w[i];
    if (all) {
        pick = rnd() % all;
        for (i = 0; pick >= w[i]; i++)
            pick -= w[i];
        garden_bee_at(b, now, &x, &y);
        garden_head(i, &fx, &fy);
        leave(b, now, BEE_FLY, BEE_MARGIN + (uint32_t)(fm_sqrtf((x - fx) * (x - fx) + (y - fy) * (y - fy)) * (1.0f / 50.0f)));
        b->flower = (uint8_t)i;
        return;
    }
    leave(b, now, BEE_ROAM, BEE_MARGIN + rnd() % 3u);
    b->x1 = 18.0f + (float)(rnd() % 204u);
    b->y1 = 30.0f + (float)(rnd() % 180u);
}

static void hatch(uint32_t key, float now)
{
    bee_t *b = 0;
    uint32_t i;
    if (garden_bees() >= NBEES) {                      /* a full garden: the oldest goes */
        for (i = 0; i < BEE_SLOTS; i++)
            if (garden.bee[i].is != BEE_NONE && garden.bee[i].is != BEE_AWAY && (!b || garden.bee[i].born < b->born))
                b = &garden.bee[i];
        send_away(b, now);
        b = 0;
    }
    for (i = 0; i < BEE_SLOTS; i++) {                  /* a free slot, or of those leaving the first to have left */
        bee_t *c = &garden.bee[i];
        if (c->is == BEE_NONE) {
            b = c;
            break;
        }
        if (c->is == BEE_AWAY && (!b || c->t0 < b->t0))
            b = c;
    }
    b->is = BEE_ROAM;
    b->key = (uint8_t)key;
    b->visits = 0;
    b->born = ++count;
    b->x0 = b->x1 = KEY_X(key);
    b->y0 = b->y1 = 226.0f;
    b->t0 = b->t1 = now;
    choose(b, now, NFLOWERS);
}

/* bees sent off by hand. Stopped, nothing flies, so then they are gone at once */
static void send_off(uint32_t what, float now)
{
    bee_t *last = 0;
    uint32_t i;
    for (i = 0; i < BEE_SLOTS; i++)
        if (garden.bee[i].is != BEE_NONE && garden.bee[i].is != BEE_AWAY && (!last || garden.bee[i].born > last->born))
            last = &garden.bee[i];
    for (i = 0; i < BEE_SLOTS; i++) {
        bee_t *b = &garden.bee[i];
        if (b->is == BEE_NONE || b->is == BEE_AWAY || !(what == BEES_ALL || (what == BEES_LAST ? b == last : b->key == what - BEES_OF)))
            continue;
        if (ctl.running)
            send_away(b, now);
        else
            b->is = BEE_NONE;
    }
}

void garden_home(void)
{
    uint32_t i;
    for (i = 0; i < BEE_SLOTS; i++)
        garden.bee[i].is = BEE_NONE;
    for (i = 0; i < NFLOWERS; i++)
        garden.size[i] = 0.0f;                         /* they grow anew */
}

void garden_ping(uint32_t f)
{
    uint32_t k = song.flower[f].kind % NKINDS;
    eng_soft(KIND_INST[k], garden_note(&song, f), 0.7f * KIND_LEVEL[k], f & 1u ? 0.74f : 0.26f);
}

void garden_grow(uint32_t frames)
{
    float k = 1.0f - fm_expf(-(float)frames / (0.7f * SR));
    uint32_t i;
    for (i = 0; i < NFLOWERS; i++)
        garden.size[i] += ((float)song.flower[i].size - garden.size[i]) * k;
}

void garden_keys(float now, int here)
{
    if (!here) {
        seen_w = gctl.w;
        return;
    }
    if (gctl.w - seen_w > 16u)
        seen_w = gctl.w - 16u;
    while (seen_w != gctl.w) {
        uint32_t key = gctl.key[seen_w++ & 15u];
        if (key >= 27u) {
            send_off(key, now);
            continue;
        }
        eng_soft(INST_SOFT, garden_key_note(&song, key), 0.95f, KEY_X(key) * (1.0f / 240.0f));
        hatch(key, now);
    }
}

void garden_step(uint32_t step)
{
    uint32_t i;
    for (i = 0; i < BEE_SLOTS; i++) {
        bee_t *b = &garden.bee[i];
        const flower_t *f = &song.flower[b->flower % NFLOWERS];
        float pan = b->flower & 1u ? 0.74f : 0.26f, now = (float)step;
        if (b->is == BEE_NONE || (b->is != BEE_SIT && now < b->t1))
            continue;
        if (b->is == BEE_AWAY) {
            b->is = BEE_NONE;
            continue;
        }
        if (b->is == BEE_ROAM) {
            choose(b, now, NFLOWERS);
            continue;
        }
        if (b->is == BEE_FLY) {
            b->is = BEE_SIT;
            b->next = step;
            b->petal = 0;
            if (!f->open) {                            /* a bud: a knock, and on */
                eng_soft(4, garden_note(&song, b->flower), 0.3f, pan);
                garden.knocks[b->flower]++;
                b->next = step + 2u;
                b->petal = PETALS_MAX;
            }
        }
        if (step < b->next)
            continue;
        if (!f->open && b->petal < PETALS_MAX) {       /* closed on it: it sleeps */
            b->next = step + 2u;
            continue;
        }
        if (b->petal < f->petals) {
            float soft = 1.0f - 0.45f * (float)b->petal / (float)PETALS_MAX;     /* each a little softer than the last */
            eng_soft(KIND_INST[f->kind % NKINDS], garden_tone(&song, b->flower, b->key, b->petal),
                     KIND_LEVEL[f->kind % NKINDS] * soft * (0.35f + 0.65f * (float)f->open / OPEN_MAX), pan);
            garden.petal[b->flower] = b->petal;
            garden.tones[b->flower]++;
            if (b->petal & 1u)
                garden.key_tones[b->key % 27u]++;
            b->petal++;
            b->next = step + 2u;
            continue;
        }
        garden.visits++;
        if (++b->visits >= BEE_STAY)
            send_away(b, now);
        else
            choose(b, now, b->flower);
    }
}
