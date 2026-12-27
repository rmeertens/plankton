/* SPDX-License-Identifier: MPL-2.0 */
/* VavePlankton's controls and screen. The engine (dsp/engine.c) keeps time and makes the sound.
 *   ENV   the next world: the arrows, the leaves, the birds, the race, the garden, the road
 * The arrows:
 *   keys F3 .. F5    pick one of the 25 cells, bottom left to top right, hear it, and turn its arrow by 45 degrees
 *   SELECT           turn that arrow, both ways      K1 .. K4    each plankton's speed, or off
 *   ALGORITHM        tempo (with GLO held: key)      PRESET      scale
 * The leaves:
 *   white keys       pick a leaf, and hear it: F G A B C D are the six from bottom left to top right
 *   SELECT           turn that leaf                  K1          its length, and with it its note
 *   K2  K3  K4       the launcher's angle, its speed, and how often it launches
 *   ALGORITHM        key (with GLO held: tempo)      PRESET      scale          SEL  the instrument
 * The birds:
 *   white keys       the lower octave's F G A B C D shoot bird 1 .. 6, the upper octave's switch it on (it fires by itself) and off
 *   SELECT           pick a bird                     SEL         its drone's sound
 *   K1 .. K4         its angle, and with it its note; its volume; its speed, and with it how intense it is; on or off
 *   GLO + K3  K4     how long all flights take, how long all drones ring on
 *   ALGORITHM        key (with GLO held: tempo)      PRESET      scale
 * The race (ArpegiRacer, racer_view.h): a bird, a runner, a car, a boat and a mole play one chord as five arpeggios
 *   keys             the chord: one key gives the scale's chord on it, more held together are the chord themselves
 *   SELECT           pick a racer (SEL: the next one)
 *   K1 .. K4         its instrument, its loudness, its pattern, its speed or off      ARP  its octaves
 *   SEQ              the tour: four chords of the key, a bar each, until a key is pressed
 *   ALGORITHM        tempo (with GLO held: key)      PRESET      scale
 * The garden (FlowerGrow, garden_view.h): bees made of notes, over four water lilies
 *   keys             a soft tone, which flies off as a bee
 *   SELECT           pick a flower                   SEL         open it, close it
 *   K1 .. K4         its size, and with it its note; how far it is open; its petals: the tones a bee gets; its kind and sound
 *   REC              the last bee out flies off; held with a key, that key's bees; for three seconds, all of them
 *   ALGORITHM        key (with GLO held: tempo)      PRESET      scale
 * The road (Frogbeat, road_view.h): a drum machine. A frog crosses the road in a bar, and each drum in the loop is a car in its lane
 *   keys             a drum each; it is played, and its car put where it is played
 *   SELECT           pick a drum (with GLO held: a place in the loop)      SEL   the picked drum's car there, on or off
 *   REC              takes the picked drum's cars away; held with a drum's key, that drum's; for three seconds, all of them
 *   K1 .. K4         the picked drum's pitch, its loudness; the metronome; 1, 2 or 4 bars (OCT- / OCT+ too)
 *   GLO + ARP        all the cars away
 *   ALGORITHM        tempo (with GLO held: swing)    PRESET      the drum kit
 * All:
 *   PLAY  start / stop     HOME  back to the start (no fish, no birds, no bees, a whole castle)     OCT- / OCT+  octave
 *   ARP   shuffle the arrows, the leaves, the birds' ways, the flowers or the beat     SEQ  undo the shuffle (again: redo)     SAVE  keep it all */
#include "fastmath.h"
#include "dsp/engine.h"
#include "dsp/birds.h"
#include "dsp/garden.h"
#include "dsp/frog.h"

#define SONG_MAGIC 0x504C4B33u           /* "PLK3" */
#define SONG_MAGIC_V2 0x504C4B32u        /* the arrows and the leaves (SONG_V2) */
#define SONG_MAGIC_V1 0x504C4B31u        /* the arrows alone (SONG_V1) */
typedef struct {
    uint32_t magic;
    song_t song;
} saved_t;

static const char *const SPRITE_NAME[NSPRITES] = {"WHALE", "JELLYFISH", "TURTLE", "SHRIMP"};
static const char *const SPEED_NAME[NSPEEDS] = {"OFF", "1 BAR", "1/2 BAR", "1/4 BAR", "1/16"};
static const char *const SCALE_NAME[NSCALES] = {"MAJOR 5", "MINOR 5", "HIRAJOSHI", "WHOLE", "MAJOR", "DORIAN"};
static const char *const RACER_NAME[NRACERS] = {"BIRD", "RUNNER", "CAR", "BOAT", "MOLE"};
static const char *const RACE_SOUND_NAME[NINST] = {"SWELL", "E PIANO", "MARIMBA", "GLASS", "KALIMBA", "SYNTH", "BELL", "FLUTE", "BASS"};
static const char *const RACE_SPEED_NAME[NRSPEEDS] = {"OFF", "1/2", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
static const char *const PAT_NAME[NPATS] = {"UP", "DOWN", "UP+DOWN", "SKIP", "RANDOM"};

static struct {
    char msg[2][24];
    uint32_t msg_until;
    uint32_t keys, btn;                  /* held at the last input */
    uint32_t sel;                        /* the cell being edited */
    uint32_t hits[NCELLS];               /* play.hits as last drawn */
    uint8_t flash[NCELLS];               /* a cell's light after a note, fading */
    uint8_t other[NCELLS];               /* the arrows before the last shuffle */
    uint8_t has_other, dirty;
    uint8_t bird;                        /* the bird being edited */
    uint8_t leaf;                        /* the leaf being edited */
    uint8_t leaf_flash[NLEAVES];
    float leaf_heat[NLEAVES];            /* 0 green .. 1 red: each fish adds some, and it fades */
    uint8_t leaf_other[2 * NLEAVES + 1], has_leaf_other;   /* the leaves before the last shuffle: angles, lengths */
    uint8_t racer;                       /* the racer being edited */
    uint8_t race_flash[NRACERS];
    uint8_t flower;                      /* the flower being edited */
    uint8_t drum;                        /* the drum being edited */
    uint32_t aim_until;                  /* the next fish's way is shown until then */
    uint32_t drawn_at, seed;
} ui;

/* ------------------------------------------------------------------ sound --- */
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port))    /* nothing listens to MIDI, but its queue must not fill up */
        ;
    eng_render(lr, n, master_q12);
}

void app_panic(void)
{
    ctl.running = 0;
    eng_silence();
}

static int song_ok(const song_t *s)
{
    uint32_t i;
    for (i = 0; i < NCELLS; i++)
        if (s->arrow[i] > 7u)
            return 0;
    for (i = 0; i < NSPRITES; i++)
        if (s->speed[i] >= NSPEEDS)
            return 0;
    for (i = 0; i < NLEAVES; i++)
        if (s->leaf_ang[i] >= ANGLES || s->leaf_len[i] < 1u || s->leaf_len[i] > LEN_MAX)
            return 0;
    for (i = 0; i < NRACERS; i++)
        if (s->racer[i].speed >= NRSPEEDS || s->racer[i].pat >= NPATS || s->racer[i].oct < 1u || s->racer[i].oct > RACE_OCT ||
            s->racer[i].sound >= NINST || s->racer[i].loud > LOUD_MAX)
            return 0;
    for (i = 0; i < RACE_KEYS; i++)
        if (s->race_key[i] >= NKEYS)
            return 0;
    if (s->race_n < 1u || s->race_n > RACE_KEYS || s->race_tour > 1u)
        return 0;
    if (s->key > 11u || s->world >= NWORLDS || s->aim < AIM_MIN || s->aim > AIM_MAX || s->push < 1u || s->push > PUSH_MAX ||
        s->rate >= NSPEEDS || s->sound >= NSPRITES)
        return 0;
    if (!birds_ok(s) || !garden_ok(s) || !frog_ok(s))
        return 0;
    return s->bpm >= BPM_MIN && s->bpm <= BPM_MAX && s->scale < NSCALES && s->octave >= -1 && s->octave <= 1;
}

/* what is saved is SONG_MAGIC and the song, no byte more. A new world adds its fields at the song's end, so a shorter
 * save is one from before that world: what it lacks keeps its default. The first two versions had magics of their own */
void app_init(void)
{
    saved_t s;
    uint32_t have = 0;
    int n;
    eng_defaults(&song);
    n = plat_store_load(OBJ_SONG, &s, sizeof s);
    if (n > 4) {
        if (s.magic == SONG_MAGIC && n >= (int)(4u + SONG_V2))
            have = (uint32_t)n - 4u;
        else if (s.magic == SONG_MAGIC_V2 && n >= (int)(4u + SONG_V2))
            have = SONG_V2;              /* (it was saved with two bytes of padding) */
        else if (s.magic == SONG_MAGIC_V1 && n >= (int)(4u + SONG_V1))
            have = SONG_V1;
    }
    if (have) {
        song_t t = song;
        memcpy(&t, &s.song, have < sizeof t ? have : sizeof t);
        if (have >= SONG_V2 + sizeof t.race_was && have <= offsetof(song_t, racer)) {        /* a race of three: what it set, in its new place */
            uint32_t i;
            for (i = 0; i < NRACERS; i++)
                t.racer[i] = song.racer[i];
            for (i = 0; i < 3u; i++) {
                t.racer[RACE_RUNNER + i].speed = t.race_was[0][i];
                t.racer[RACE_RUNNER + i].pat = t.race_was[1][i];
                t.racer[RACE_RUNNER + i].oct = t.race_was[2][i];
            }
        }
        if (t.world >= NWORLDS)
            t.world = WORLD_ARROWS;      /* a world this version lacks: the rest is still good */
        if (song_ok(&t))
            song = t;
    }
    eng_init();
}

/* ---------------------------------------------------------------- messages --- */
static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}

static void int_text(uint32_t v, char *b)
{
    char t[12];
    int n = 0;
    do
        t[n++] = (char)('0' + v % 10u);
    while ((v /= 10u) && n < 11);
    while (n)
        *b++ = t[--n];
    *b = 0;
}

void app_say(const char *a, const char *b)
{
    uint32_t i;
    char t[50];
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    if (ann_on()) {                      /* and to a screen reader */
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        text_cat(t, " ");
        text_cat(t, ui.msg[1]);
        ann_say(t, 0, ANN_NOW);
    }
}

static void note_name(int32_t note, char *b)
{
    static const char *const N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    char o[12];
    b[0] = 0;
    text_cat(b, N[note % 12]);
    int_text((uint32_t)(note / 12 - 1), o);
    text_cat(b, o);
}

/* ------------------------------------------------------------------ input --- */
static uint32_t rnd(void)
{
    ui.seed ^= ui.seed << 13;
    ui.seed ^= ui.seed >> 17;
    ui.seed ^= ui.seed << 5;
    return ui.seed;
}

/* new arrows. Random ones mostly end in a loop of two or three cells, so the best of many tries is kept: the longest
 * loop from where the fastest plankton is */
static void shuffle(void)
{
    song_t t = song;
    uint8_t best[NCELLS];
    uint32_t i, tries, len, most = 0;
    ui.seed ^= plat_ms() * 2654435761u + 1u;
    if (!ui.seed)
        ui.seed = 1;
    for (tries = 0; tries < 150u && most < 12u; tries++) {
        for (i = 0; i < NCELLS; i++)
            t.arrow[i] = (uint8_t)((rnd() >> 9) & 7u);
        len = eng_loop_len(&t, play.cur[3] % NCELLS);
        if (len > most) {
            most = len;
            for (i = 0; i < NCELLS; i++)
                best[i] = t.arrow[i];
        }
    }
    for (i = 0; i < NCELLS; i++) {
        ui.other[i] = song.arrow[i];
        song.arrow[i] = best[i];
    }
    ui.has_other = 1;
}

static void swap_arrows(void)
{
    uint32_t i;
    for (i = 0; i < NCELLS; i++) {
        uint8_t a = song.arrow[i];
        song.arrow[i] = ui.other[i];
        ui.other[i] = a;
    }
}

/* new leaves: of a few random trees, the one where the next fish plays the most, and on the most leaves */
static void shuffle_leaves(void)
{
    song_t t = song;
    uint32_t i, tries, most = 0;
    ui.seed ^= plat_ms() * 2654435761u + 1u;
    if (!ui.seed)
        ui.seed = 1;
    for (i = 0; i < NLEAVES; i++) {
        ui.leaf_other[i] = song.leaf_ang[i];
        ui.leaf_other[NLEAVES + i] = song.leaf_len[i];
    }
    for (tries = 0; tries < 16u; tries++) {
        leaf_t l[NLEAVES];
        fish_t f;
        float hit;
        uint32_t n = 0, seen = 0;
        for (i = 0; i < NLEAVES; i++) {
            uint32_t a = 6u + (rnd() >> 9) % 14u;
            t.leaf_ang[i] = (uint8_t)(i & 1u ? a : ANGLES - a);
            t.leaf_len[i] = (uint8_t)(2u + (rnd() >> 9) % 7u);
            eng_leaf(&t, i, &l[i]);
        }
        eng_launch(&t, &f);
        while (f.on == 1u && f.age < 5000u) {
            int k = eng_fly(&f, l, &hit);
            if (k >= 0) {
                n++;
                if (!(seen >> k & 1u))
                    n += 4u;
                seen |= 1u << k;
            }
        }
        if (!tries || n > most) {
            most = n;
            for (i = 0; i < NLEAVES; i++) {
                song.leaf_ang[i] = t.leaf_ang[i];
                song.leaf_len[i] = t.leaf_len[i];
            }
        }
    }
    ui.has_leaf_other = 1;
}

static void swap_leaves(void)
{
    uint32_t i;
    for (i = 0; i < NLEAVES; i++) {
        uint8_t a = song.leaf_ang[i], b = song.leaf_len[i];
        song.leaf_ang[i] = ui.leaf_other[i];
        song.leaf_len[i] = ui.leaf_other[NLEAVES + i];
        ui.leaf_other[i] = a;
        ui.leaf_other[NLEAVES + i] = b;
    }
}

static void save(void)
{
    saved_t s;
    s.magic = SONG_MAGIC;
    s.song = song;
    if (plat_store_save(OBJ_SONG, &s, 4u + sizeof s.song) == 0) {
        ui.dirty = 0;
        app_say("SAVED", "");
    } else {
        app_say("SAVE", "FAILED");
    }
}

/* stopped, or while the picked racer stands still, a change is heard in one note of its own */
static void race_ping(void)
{
    ctl.racer = ui.racer;
    if (!ctl.running || !eng_race_every(&song, ui.racer))
        ctl.preview = ((ctl.preview >> 8) + 1u) << 8 | (uint32_t)eng_race_note(&song, ui.racer, 0);
}

/* the race's chord: the keys held together, lowest first; a key pressed alone starts a new one */
static void race_key(uint32_t k, int more)
{
    static const char *const N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    int32_t c[RACE_KEYS];
    uint32_t i, n = more ? song.race_n : 0u;
    char t[24];
    if (n == RACE_KEYS)
        return;
    for (i = 0; i < n; i++)
        if (song.race_key[i] == k)
            return;
    for (i = n; i > 0u && song.race_key[i - 1u] > k; i--)
        song.race_key[i] = song.race_key[i - 1u];
    song.race_key[i] = (uint8_t)k;
    song.race_n = (uint8_t)(n + 1u);
    song.race_tour = 0;
    ui.dirty = 1;
    n = eng_race_chord(&song, 0, c);
    t[0] = 0;
    if (song.race_n == 1u) {
        text_cat(t, N[c[0] % 12]);
        text_cat(t, c[1] - c[0] == 3 ? c[2] - c[0] == 6 ? " DIM" : " MINOR" : c[1] - c[0] == 4 && c[2] - c[0] == 7 ? " MAJOR" : "");
    } else {
        for (i = 0; i < n; i++) {
            text_cat(t, i ? " " : "");
            text_cat(t, N[c[i] % 12]);
        }
    }
    app_say(t, "");
    race_ping();
}

static void race_pick(int32_t e)
{
    ui.racer = (uint8_t)((ui.racer + e % NRACERS + NRACERS) % NRACERS);
    app_say(RACER_NAME[ui.racer], "");
    race_ping();
}

/* a button that does something else in the race; 0: the same as elsewhere */
static int race_button(uint32_t b)
{
    racer_t *r = &song.racer[ui.racer];
    switch (b) {
    case B_SEL:
        race_pick(1);
        return 1;
    case B_ARP:
        r->oct = (uint8_t)(r->oct % RACE_OCT + 1u);
        ui.dirty = 1;
        app_say("OCTAVES", r->oct == 1u ? "1" : r->oct == 2u ? "2" : "3");
        return 1;
    case B_SEQ:
        song.race_tour = !song.race_tour;
        ui.dirty = 1;
        app_say("TOUR", song.race_tour ? "ON" : "OFF");
        return 1;
    default:
        return 0;
    }
}

/* SELECT picks a racer, KNOB1 .. KNOB4 change it. Its lane shows them, so the message is for the screen reader alone */
static void race_knob(uint32_t k, int32_t e)
{
    racer_t *r = &song.racer[ui.racer];
    char t[12];
    switch (k) {
    case EN_SELECT:
        race_pick(e);
        return;
    case EN_K1:
        r->sound = (uint8_t)((r->sound + e % NINST + NINST) % NINST);
        app_say("SOUND", RACE_SOUND_NAME[r->sound]);
        break;
    case EN_K2:
        r->loud = (uint8_t)clamp(r->loud + e, 0, LOUD_MAX);
        int_text(r->loud, t);
        app_say("LOUDNESS", t);
        break;
    case EN_K3:
        r->pat = (uint8_t)((r->pat + e % NPATS + NPATS) % NPATS);
        app_say("PATTERN", PAT_NAME[r->pat]);
        break;
    default:
        r->speed = (uint8_t)clamp(r->speed + e, 0, NRSPEEDS - 1);
        app_say("SPEED", RACE_SPEED_NAME[r->speed]);
        break;
    }
    ui.msg_until = 0;
    if (k == EN_K1 || k == EN_K2)
        race_ping();
}

/* birds_view.h */
static void shuffle_birds(void);
static void swap_birds(void);
static int birds_shuffled(void);
static void bird_sound(void);
static void bird_pick(int32_t e);
static void bird_key(uint32_t b, int upper);
static void bird_knob(uint32_t k, int32_t e);
/* garden_view.h */
static void shuffle_garden(void);
static void swap_garden(void);
static int garden_shuffled(void);
static void garden_toggle(void);
static void garden_key(uint32_t k);
static void garden_knob(uint32_t k, int32_t e);
static void garden_leds(uint32_t *lit, uint32_t *mid);
static void garden_rec_held(uint32_t btn, uint32_t pressed);
/* road_view.h */
static void shuffle_road(void);
static void swap_road(void);
static int road_shuffled(void);
static void road_key(uint32_t k);
static int road_button(uint32_t b);
static int road_knob(uint32_t k, int32_t e);
static void road_rec_held(uint32_t btn);
static void road_leds(uint32_t *lit, uint32_t *mid);
static int road_rec(void);

static void button(uint32_t b)
{
    int32_t o;
    static const char *const WORLD_NAME[NWORLDS] = {"ARROWS", "LEAVES", "BIRDS", "ARPEGIRACER", "FLOWERGROW", "FROGBEAT"};
    int leaves = song.world == WORLD_LEAVES, flock = song.world == WORLD_BIRDS, plot = song.world == WORLD_GARDEN, road = song.world == WORLD_ROAD;
    if ((song.world == WORLD_RACE && race_button(b)) || (road && road_button(b)))
        return;
    switch (b) {
    case B_ENV:
        song.world = (uint8_t)((song.world + 1u) % NWORLDS);
        app_say(WORLD_NAME[song.world], "");
        break;
    case B_SEL:
        if (plot) {
            garden_toggle();
        } else if (flock) {
            bird_sound();
        } else if (leaves) {
            song.sound = (uint8_t)((song.sound + 1u) % NSPRITES);
            ui.dirty = 1;
            ctl.preview = ((ctl.preview >> 8) + 1u) << 8 | ui.leaf;
            app_say("SOUND", SPRITE_NAME[song.sound]);
        }
        break;
    case B_PLAY:
        ctl.running = !ctl.running;
        app_say(ctl.running ? "PLAY" : "STOP", "");
        break;
    case B_HOME:
        ctl.home++;
        app_say("HOME", "");
        break;
    case B_ARP:
        if (road)
            shuffle_road();
        else if (plot)
            shuffle_garden();
        else if (flock)
            shuffle_birds();
        else if (leaves)
            shuffle_leaves();
        else
            shuffle();
        ui.dirty = 1;
        app_say("SHUFFLE", "");
        break;
    case B_SEQ:
        if (road ? road_shuffled() : plot ? garden_shuffled() : flock ? birds_shuffled() : leaves ? ui.has_leaf_other : ui.has_other) {
            if (road)
                swap_road();
            else if (plot)
                swap_garden();
            else if (flock)
                swap_birds();
            else if (leaves)
                swap_leaves();
            else
                swap_arrows();
            ui.dirty = 1;
            app_say("SWAP", "BACK");
        }
        break;
    case B_SAVE:
        save();
        break;
    case B_OCTDN:
    case B_OCTUP:
        o = clamp(song.octave + (b == B_OCTUP ? 1 : -1), -1, 1);
        if (o != song.octave)
            ui.dirty = 1;
        song.octave = (int8_t)o;
        app_say("OCTAVE", o < 0 ? "-1" : o ? "+1" : "0");
        break;
    default:
        break;
    }
}

static void leaf_knob(uint32_t k, int32_t e)
{
    char t[12];
    switch (k) {
    case EN_SELECT:
        song.leaf_ang[ui.leaf] = (uint8_t)(((int32_t)song.leaf_ang[ui.leaf] + e % ANGLES + ANGLES) % ANGLES);
        int_text(song.leaf_ang[ui.leaf] * 5u, t);
        app_say("LEAF ANGLE", t);
        break;
    case EN_K1:
        song.leaf_len[ui.leaf] = (uint8_t)clamp(song.leaf_len[ui.leaf] + e, 1, LEN_MAX);
        note_name(eng_leaf_note(&song, ui.leaf), t);
        app_say("LEAF LENGTH", t);
        ctl.preview = ((ctl.preview >> 8) + 1u) << 8 | ui.leaf;
        break;
    case EN_K2:
        song.aim = (uint8_t)clamp(song.aim + e, AIM_MIN, AIM_MAX);
        int_text(song.aim * 5u, t);
        app_say("LAUNCH ANGLE", t);
        ui.aim_until = plat_ms() + 1800u;
        break;
    case EN_K3:
        song.push = (uint8_t)clamp(song.push + e, 1, PUSH_MAX);
        int_text(song.push, t);
        app_say("LAUNCH SPEED", t);
        ui.aim_until = plat_ms() + 1800u;
        break;
    default:
        song.rate = (uint8_t)clamp(song.rate + e, SPD_OFF, NSPEEDS - 1);
        app_say("LAUNCH EVERY", SPEED_NAME[song.rate]);
        break;
    }
}

static void knob(uint32_t k, int32_t e)
{
    static const char *const KEY_NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    char t[12];
    int32_t v;
    int leaves = song.world == WORLD_LEAVES, flock = song.world == WORLD_BIRDS, plot = song.world == WORLD_GARDEN;
    if (flock && k == EN_SELECT) {       /* (picking changes nothing that is saved) */
        bird_pick(e);
        return;
    }
    if (song.world == WORLD_ROAD && road_knob(k, e))
        return;
    ui.dirty = 1;
    if (k == EN_ALGO && (leaves || flock || plot) == !(plat_buttons() >> B_GLO & 1u)) {
        song.key = (uint8_t)((song.key + e % 12 + 12) % 12);
        app_say("KEY", KEY_NAME[song.key]);
    } else if (plot && k != EN_ALGO && k != EN_PRESET) {
        garden_knob(k, e);
    } else if (flock && k != EN_ALGO && k != EN_PRESET) {
        bird_knob(k, e);
    } else if (leaves && k != EN_ALGO && k != EN_PRESET) {
        leaf_knob(k, e);
    } else if (song.world == WORLD_RACE && k != EN_ALGO && k != EN_PRESET) {
        race_knob(k, e);
    } else if (k == EN_SELECT) {
        song.arrow[ui.sel] = (uint8_t)((uint32_t)(song.arrow[ui.sel] + e) & 7u);
    } else if (k == EN_ALGO) {
        song.bpm = (uint8_t)clamp(song.bpm + e, BPM_MIN, BPM_MAX);
        int_text(song.bpm, t);
        app_say("TEMPO", t);
    } else if (k == EN_PRESET) {
        song.scale = (uint8_t)clamp(song.scale + e, 0, NSCALES - 1);
        app_say("SCALE", SCALE_NAME[song.scale]);
    } else {
        k -= EN_K1;
        v = clamp(song.speed[k] + e, SPD_OFF, NSPEEDS - 1);
        song.speed[k] = (uint8_t)v;
        app_say(SPRITE_NAME[k], SPEED_NAME[v]);
    }
}

/* the leaves' keys: from each F six white keys, F G A B C D */
static const uint8_t KEY_LEAF[12] = {0, 255, 1, 255, 2, 255, 3, 4, 255, 5, 255, 255};

static void input(void)
{
    uint32_t keys = plat_keys(), btn = plat_buttons(), down = keys & ~ui.keys, pressed = btn & ~ui.btn, k, lit = 0, mid = 0;
    int32_t e;
    char t[8];
    int leaves = song.world == WORLD_LEAVES, flock = song.world == WORLD_BIRDS, race = song.world == WORLD_RACE, plot = song.world == WORLD_GARDEN;
    int road = song.world == WORLD_ROAD;
    for (k = 0; road && k < NKEYS; k++)
        if (down >> k & 1u)
            road_key(k);
    if (road)
        road_rec_held(btn);
    for (k = 0; plot && k < NKEYS; k++)
        if (down >> k & 1u)
            garden_key(k);
    garden_rec_held(plot ? btn : 0u, plot ? pressed : 0u);
    for (k = 0; race && k < NKEYS; k++)
        if (down >> k & 1u) {
            race_key(k, (keys & ~down) != 0u || (down & ((1u << k) - 1u)) != 0u);     /* (two at once: one chord) */
        }
    for (k = 0; !race && !plot && !road && k < NKEYS; k++)
        if (down >> k & 1u && (leaves || flock ? KEY_LEAF[k % 12u] < NLEAVES : k < NCELLS)) {
            if (flock) {
                if (k < 24u)
                    bird_key(KEY_LEAF[k % 12u], k >= 12u);
                continue;
            }
            if (leaves) {
                ui.leaf = KEY_LEAF[k % 12u];
                ctl.preview = ((ctl.preview >> 8) + 1u) << 8 | ui.leaf;
                note_name(eng_leaf_note(&song, ui.leaf), t);
                app_say("LEAF", t);
                continue;
            }
            ui.sel = k;
            song.arrow[k] = (uint8_t)((song.arrow[k] + 1u) & 7u);
            ui.dirty = 1;
            ctl.preview = ((ctl.preview >> 8) + 1u) << 8 | k;
            note_name(eng_note(&song, k), t);
            app_say(t, "");
        }
    for (k = 0; k < NB; k++)
        if (pressed >> k & 1u)
            button(k);
    for (k = 0; k < NE; k++)
        if ((e = plat_enc((int)k)) != 0)
            knob(k, e);
    ui.keys = keys;
    ui.btn = btn;
    leaves = song.world == WORLD_LEAVES;
    flock = song.world == WORLD_BIRDS;
    race = song.world == WORLD_RACE;
    plot = song.world == WORLD_GARDEN;
    road = song.world == WORLD_ROAD;
    if (road)
        road_leds(&lit, &mid);
    if (plot)                            /* the keys whose bees are about dim, bright as their note sounds */
        garden_leds(&lit, &mid);
    if (race) {                          /* the chord's keys dim, each racer's note bright as it sounds */
        for (k = 0; !song.race_tour && k < song.race_n; k++)
            mid |= 1u << song.race_key[k];
        for (k = 0; k < NRACERS; k++)
            if (ui.race_flash[k] > 120u)
                lit |= 1u << ((uint32_t)(play.race_note[k] - 53 + 60) % 12u + (k == RACE_CAR || k == RACE_MOLE ? 0u : 12u));
    }
    for (k = 0; !race && !plot && !road && k < NKEYS; k++) {
        uint32_t l = KEY_LEAF[k % 12u];
        if (flock) {                     /* below: bright in the air, dim the picked one; above: dim when on */
            if (l >= NBIRDS || k >= 24u)
                continue;
            lit |= (k < 12u && birds.bird[l].on ? 1u : 0u) << k;
            mid |= (k < 12u ? l == ui.bird : song.bird_loop >> l & 1u ? 1u : 0u) << k;
            continue;
        }
        if (leaves ? l < NLEAVES && ui.leaf_flash[l] > 120u : k < NCELLS && ui.flash[k] > 120u)
            lit |= 1u << k;
        if (leaves ? l == ui.leaf : k == ui.sel)
            mid |= 1u << k;
    }
    plat_glow(1);
    plat_leds(btn | (ctl.running ? 1u << B_PLAY : 0u) | (ui.dirty ? 1u << B_SAVE : 0u) | ((road && road_rec()) || (plot && garden_bees()) ? 1u << B_REC : 0u), keys | lit);
    plat_lights_mid(0, mid);
}

void app_input_only(void) { input(); }

/* ----------------------------------------------------------------- shapes --- */
/* a shape is a map of 0 .. 255: up to 127 the glow around it, above that the body and how deep inside */
#define CELL 48
#define AW 40                            /* an arrow's map, and a plankton's */
#define PW 56
#define FRAMES 4
static uint8_t arrow_map[8][AW * AW] PLAT_POOL;
static uint8_t plankton_map[NSPRITES][FRAMES][PW * PW] PLAT_POOL;
static const int8_t DIR_X[8] = {0, 1, 1, 1, 0, -1, -1, -1}, DIR_Y[8] = {-1, -1, 0, 1, 1, 1, 0, -1};   /* on the screen */

/* inside: how far within the edge (pixels, negative outside); glow: how far the light reaches */
static uint8_t shade(float inside, float glow)
{
    float v;
    if (inside >= 0.0f)
        v = 140.0f + 14.0f * inside;
    else {
        v = 1.0f + inside / glow;
        v = v > 0.0f ? 90.0f * v * v : 0.0f;
        if (inside > -1.0f)                  /* the edge, smoothed over a pixel */
            v += (140.0f - v) * (1.0f + inside);
    }
    return (uint8_t)fm_clampf(v, 0.0f, 255.0f);
}

static void make_shapes(void)
{
    static const struct { float r, lobe, glow; uint8_t n; } P[NSPRITES] = {
        {15.0f, 0.10f, 11.0f, 2}, {12.0f, 0.18f, 11.0f, 5}, {11.0f, 0.14f, 10.0f, 8}, {8.0f, 0.24f, 11.0f, 3}};
    uint32_t d, s, f, i, x, y;
    for (d = 0; d < 8u; d++) {
        float k = d & 1u ? 0.70710678f : 1.0f, ux = (float)DIR_X[d] * k, uy = (float)DIR_Y[d] * k;
        for (y = 0; y < AW; y++)
            for (x = 0; x < AW; x++) {
                float px = (float)x - (AW - 1) * 0.5f, py = (float)y - (AW - 1) * 0.5f;
                float a = px * ux + py * uy, b = fm_fabsf(px * uy - py * ux);      /* along the arrow, and beside it */
                float ball = 6.5f - fm_sqrtf((a + 5.0f) * (a + 5.0f) + b * b);
                float tip = a > -5.0f ? fm_minf((14.0f - a) * 0.34f - b, 14.0f - a) : -99.0f;
                arrow_map[d][y * AW + x] = shade(fm_maxf(ball, tip), 6.0f);
            }
    }
    for (s = 0; s < NSPRITES; s++)
        for (f = 0; f < FRAMES; f++) {
            float turn = (float)f / FRAMES, tc = fm_cosf(turn * FM_TWO_PI), ts = fm_sinf(turn * FM_TWO_PI);
            for (y = 0; y < PW; y++)
                for (x = 0; x < PW; x++) {
                    float px = (float)x - (PW - 1) * 0.5f, py = (float)y - (PW - 1) * 0.5f;
                    float r = fm_sqrtf(px * px + py * py), cx = px / r, cy = py / r, c = 1.0f, q = 0.0f, t;
                    for (i = 0; i < P[s].n; i++) {       /* cos and sin of n times the angle */
                        t = c * cx - q * cy;
                        q = c * cy + q * cx;
                        c = t;
                    }
                    plankton_map[s][f][y * PW + x] =
                        shade(P[s].r * (1.0f + P[s].lobe * (c * tc + q * ts)) - r, P[s].glow);
                }
        }
}

/* ----------------------------------------------------------------- screen --- */
#define STRIP 80
static const uint16_t BODY[NSPRITES] = {RGB(255, 110, 60), RGB(255, 226, 70), RGB(150, 255, 90), RGB(200, 255, 255)};
static const uint16_t GLOW[NSPRITES] = {RGB(255, 60, 190), RGB(255, 180, 20), RGB(60, 230, 110), RGB(90, 235, 255)};
static uint16_t water[64];               /* deep to light, byte-swapped as the canvas is */

static inline uint16_t mix(uint16_t a, uint16_t b, uint32_t w)       /* a towards b, w 0..32; both plain RGB565 */
{
    uint32_t x = (a | (uint32_t)a << 16) & 0x07E0F81Fu, y = (b | (uint32_t)b << 16) & 0x07E0F81Fu;
    x = (x + (((y - x) * w) >> 5)) & 0x07E0F81Fu;
    return (uint16_t)(x | x >> 16);
}

static void stamp(const uint8_t *m, int32_t w, int32_t x0, int32_t y0, uint16_t body, uint16_t glow)
{
    int32_t x, y;
    for (y = 0; y < w; y++) {
        int32_t yy = y0 + y;
        if (yy < 0 || yy >= STRIP)
            continue;
        for (x = 0; x < w; x++) {
            uint32_t v = m[y * w + x];
            uint16_t *p;
            if (v < 4u || x0 + x < 0 || x0 + x >= 240)
                continue;
            p = &cv_px[yy * 240 + x0 + x];
            if (v < 128u)
                *p = swap16(mix(swap16(*p), glow, v >> 2));
            else
                *p = swap16(mix(glow, body, v >= 192u ? 32u : (v - 128u) >> 1));
        }
    }
}

/* where a plankton is, in pixels: its cell's centre and on towards the next, the short way over an edge */
static void sprite_at(uint32_t s, int32_t *x, int32_t *y, uint32_t *dir)
{
    uint32_t c = play.cur[s] % NCELLS, n = play.next[s] % NCELLS, d;
    float f = play.frac[s];
    for (d = 0; d < 7u && eng_step(c, d) != n; d++)
        ;
    *dir = d;
    *x = (int32_t)(((float)(c % GRID) + 0.5f + f * (float)DIR_X[d]) * CELL);
    *y = (int32_t)(((float)(GRID - 1u - c / GRID) + 0.5f + f * (float)DIR_Y[d]) * CELL);
}

static void draw_plankton(uint32_t s, uint32_t frame, int32_t x, int32_t y, uint32_t dir)
{
    int32_t fx = DIR_X[dir] * 5, fy = DIR_Y[dir] * 5, px = -DIR_Y[dir] * 3, py = DIR_X[dir] * 3;
    stamp(plankton_map[s][frame], PW, x - PW / 2, y - PW / 2, BODY[s], GLOW[s]);
    cv_rect(x + fx + px - 1, y + fy + py - 1, 3, 3, RGB(20, 20, 60));     /* two eyes, looking ahead */
    cv_rect(x + fx - px - 1, y + fy - py - 1, 3, 3, RGB(20, 20, 60));
}

/* the last message, on a ground only as wide as its words */
static void draw_msg(uint32_t now, int32_t y, int32_t top)
{
    int32_t x;
    if (!ui.msg_until || now >= ui.msg_until)
        return;
    y -= top;
    cv_rect(0, y, 20 + text_w(&FONT_B, ui.msg[0]) + (ui.msg[1][0] ? 8 + text_w(&FONT_B, ui.msg[1]) : 0), 28, RGB(6, 14, 60));
    x = cv_text(10, y + 6, &FONT_B, ui.msg[0], C_WHITE);
    cv_text(x + 8, y + 6, &FONT_B, ui.msg[1], RGB(255, 226, 70));
}

#define REC_ALL 3000u                    /* ms REC is held to clear it all */
#define REC_COUNTS 600u                  /* and when the countdown shows: a longer press than for one drum or bee */
/* REC has been held for so many ms (0: it is not, or not for this): 3, 2, 1, and the road, or the garden, is cleared */
static void draw_countdown(uint32_t held, int32_t top)
{
    static const uint16_t DIGIT[3] = {0x2C97, 0x73E7, 0x73CF};         /* 1, 2, 3: five rows of three, from the top left */
    const uint16_t red = RGB(255, 80, 70);
    uint32_t left, i;
    int32_t y = 58 - top;
    if (held < REC_COUNTS || held >= REC_ALL)
        return;
    left = REC_ALL - held;
    cv_rect(50, y, 140, 92, C_WHITE);
    cv_rect(52, y + 2, 136, 88, RGB(6, 14, 60));
    cv_text(120 - text_w(&FONT_B, "CLEAR ALL") / 2, y + 7, &FONT_B, "CLEAR ALL", C_WHITE);
    for (i = 0; i < 15u; i++)
        if (DIGIT[(left - 1u) / 1000u] >> (14u - i) & 1u)
            cv_rect(105 + 10 * (int32_t)(i % 3u), y + 27 + 9 * (int32_t)(i / 3u), 10, 9, red);
    cv_rect(62, y + 79, 116, 5, RGB(50, 58, 110));
    cv_rect(62, y + 79, (int32_t)(116u * left / REC_ALL), 5, red);
}

#include "leaf_view.h"
#include "racer_view.h"
#include "birds_view.h"
#include "garden_view.h"
#include "road_view.h"

static void draw(void)
{
    static const uint8_t BUBBLE_X[6] = {30, 66, 110, 151, 190, 222};
    uint32_t now = plat_ms(), s, c, i, strip, frame = (now >> 7) % FRAMES, dir[NSPRITES];
    int32_t sx[NSPRITES], sy[NSPRITES], x, y, k, j;
    for (s = 0; s < NSPRITES; s++)
        sprite_at(s, &sx[s], &sy[s], &dir[s]);
    for (c = 0; c < NCELLS; c++) {
        uint32_t h = play.hits[c];
        ui.flash[c] = h != ui.hits[c] ? 255u : (uint8_t)(ui.flash[c] - (ui.flash[c] + 7u) / 8u);
        ui.hits[c] = h;
    }
    for (strip = 0; strip < 240 / STRIP; strip++) {
        int32_t top = (int32_t)strip * STRIP;
        cv_begin(240, STRIP, C_BLACK);
        for (y = 0; y < STRIP; y++) {                      /* the water: lit from the middle, dithered */
            int32_t dy = y + top - 130;
            uint16_t *p = &cv_px[y * 240];
            for (x = 0; x < 240; x++) {
                int32_t dx = x - 120, v = 60 * 64 - (dx * dx + dy * dy) / 9 + (((x ^ y) & 1) * 2 + (y & 1)) * 16;
                p[x] = water[clamp(v >> 6, 0, 63)];
            }
        }
        for (i = 0; i < 6u; i++) {                         /* bubbles rise */
            uint32_t speed = 38u + 9u * (i * 5u % 6u);
            y = 250 - (int32_t)((now / speed + i * 97u) % 260u) - top;
            x = BUBBLE_X[i] + (int32_t)(4.0f * fm_sin_turns((float)((now + i * 700u) % 3000u) / 3000.0f));
            cv_rect(x - 1, y - 2, 3, 1, RGB(120, 190, 255));
            cv_rect(x - 1, y + 2, 3, 1, RGB(120, 190, 255));
            cv_rect(x - 2, y - 1, 1, 3, RGB(120, 190, 255));
            cv_rect(x + 2, y - 1, 1, 3, RGB(120, 190, 255));
        }
        for (c = 0; c < NCELLS; c++) {
            uint16_t body = C_WHITE, glow = RGB(170, 220, 255);
            x = (int32_t)(c % GRID) * CELL + CELL / 2;
            y = (int32_t)(GRID - 1u - c / GRID) * CELL + CELL / 2 - top;
            if (y < -CELL || y > STRIP + CELL)
                continue;
            if (c == ui.sel) {                             /* the cell being edited: a frame round it */
                cv_rect(x - 22, y - 22, 44, 2, C_WHITE);
                cv_rect(x - 22, y + 20, 44, 2, C_WHITE);
                cv_rect(x - 22, y - 22, 2, 44, C_WHITE);
                cv_rect(x + 20, y - 22, 2, 44, C_WHITE);
            }
            if (ui.flash[c]) {
                s = play.hit_by[c] % NSPRITES;
                body = mix(body, BODY[s], ui.flash[c] >> 3);
                glow = mix(glow, GLOW[s], ui.flash[c] >> 3);
            }
            stamp(arrow_map[song.arrow[c] & 7u], AW, x - AW / 2, y - AW / 2, body, glow);
        }
        for (s = 0; s < NSPRITES; s++) {
            if (song.speed[s] == SPD_OFF)
                continue;
            for (k = -240; k <= 240; k += 240)             /* leaving over an edge it comes in at the other */
                for (j = -240; j <= 240; j += 240)
                    if (sx[s] + k > -PW && sx[s] + k < 240 + PW && sy[s] + j > -PW && sy[s] + j < 240 + PW)
                        draw_plankton(s, frame, sx[s] + k, sy[s] + j - top, dir[s]);
        }
        draw_msg(now, ui.sel >= NCELLS - GRID ? 212 : 0, top);     /* (below while the top row is edited) */
        cv_blit(0, (uint32_t)top);
        input();                                           /* a frame takes tens of ms: a quick tap must not fall in it */
    }
}

void app_ui_init(void)
{
    uint32_t i;
    for (i = 0; i < 64u; i++)
        water[i] = swap16(mix(RGB(8, 24, 140), RGB(60, 180, 255), i >> 1));
    make_shapes();
    leaf_view_init();
    racer_view_init();
    birds_view_init();
    garden_view_init();
    road_view_init();
    ui.sel = NCELLS / 2;
    ui.racer = RACE_MOLE;
    ui.seed = 0x2545F491u;
    ctl.running = 1;
}

void app_frame(void)
{
    uint32_t now = plat_ms();
    char t[80], n[12];
    input();
    if (ann_on() && ann_where()) {       /* a screen reader has just joined, or asks where it is */
        t[0] = 0;
        text_cat(t, APP_NAME);
        text_cat(t, ctl.running ? ". PLAYING. TEMPO " : ". STOPPED. TEMPO ");
        int_text(song.bpm, n);
        text_cat(t, n);
        text_cat(t, ". SCALE ");
        text_cat(t, SCALE_NAME[song.scale]);
        text_cat(t, song.world == WORLD_LEAVES ? ". LEAVES" : song.world == WORLD_BIRDS ? ". BIRDS" : song.world == WORLD_RACE ? ". ARPEGIRACER" : song.world == WORLD_GARDEN ? ". FLOWERGROW" : song.world == WORLD_ROAD ? ". FROGBEAT" : ". ARROWS");
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(now);
    if (now - ui.drawn_at >= 30u) {
        ui.drawn_at = now;
        if (song.world == WORLD_LEAVES)
            draw_leaves();
        else if (song.world == WORLD_RACE)
            draw_race();
        else if (song.world == WORLD_BIRDS)
            draw_birds();
        else if (song.world == WORLD_GARDEN)
            draw_garden();
        else if (song.world == WORLD_ROAD)
            draw_road();
        else
            draw();
    }
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    uint32_t i;
    if (!strcmp(what, "sel"))
        *got = (int)ui.sel;
    else if (!strcmp(what, "running"))
        *got = (int)ctl.running;
    else if (!strcmp(what, "notes"))
        *got = (int)play.notes;
    else if (!strcmp(what, "dirty"))
        *got = ui.dirty;
    else if (!strcmp(what, "bpm"))
        *got = song.bpm;
    else if (!strcmp(what, "loop"))      /* the fastest plankton's loop, in cells */
        *got = (int)eng_loop_len(&song, play.cur[3]);
    else if (!strcmp(what, "world"))
        *got = song.world;
    else if (!strcmp(what, "key"))
        *got = song.key;
    else if (!strcmp(what, "leaf"))
        *got = ui.leaf;
    else if (!strcmp(what, "aim"))
        *got = song.aim;
    else if (!strcmp(what, "push"))
        *got = song.push;
    else if (!strcmp(what, "rate"))
        *got = song.rate;
    else if (!strcmp(what, "sound"))
        *got = song.sound;
    else if (!strcmp(what, "launched"))
        *got = (int)play.launched;
    else if (!strcmp(what, "bounced"))
        for (*got = 0, i = 0; i < NLEAVES; i++)
            *got += (int)play.leaf_hits[i];
    else if (!strncmp(what, "leafheat", 8))      /* in percent */
        *got = (int)(100.0f * ui.leaf_heat[atoi(what + 8) % NLEAVES]);
    else if (!strcmp(what, "racer"))
        *got = ui.racer;
    else if (!strcmp(what, "tour"))
        *got = song.race_tour;
    else if (!strcmp(what, "chordkeys"))
        *got = song.race_n;
    else if (!strncmp(what, "racehits", 8))
        *got = (int)play.race_hits[atoi(what + 8) % NRACERS];
    else if (!strncmp(what, "racespeed", 9))
        *got = song.racer[atoi(what + 9) % NRACERS].speed;
    else if (!strncmp(what, "racepat", 7))
        *got = song.racer[atoi(what + 7) % NRACERS].pat;
    else if (!strncmp(what, "raceoct", 7))
        *got = song.racer[atoi(what + 7) % NRACERS].oct;
    else if (!strncmp(what, "raceevery", 9))         /* 0: it stands still */
        *got = (int)eng_race_every(&song, (uint32_t)atoi(what + 9) % NRACERS);
    else if (!strncmp(what, "racesound", 9))
        *got = song.racer[atoi(what + 9) % NRACERS].sound;
    else if (!strncmp(what, "raceloud", 8))
        *got = song.racer[atoi(what + 8) % NRACERS].loud;
    else if (!strncmp(what, "molenote", 8))
        *got = eng_race_note(&song, RACE_MOLE, (uint32_t)atoi(what + 8));
    else if (!strncmp(what, "flynote", 7))           /* the bird's */
        *got = eng_race_note(&song, RACE_BIRD, (uint32_t)atoi(what + 7));
    else if (!strncmp(what, "runnernote", 10))       /* the arpeggios' notes by number: the runner's, the car's, the boat's */
        *got = eng_race_note(&song, RACE_RUNNER, (uint32_t)atoi(what + 10));
    else if (!strncmp(what, "carnote", 7))
        *got = eng_race_note(&song, RACE_CAR, (uint32_t)atoi(what + 7));
    else if (!strncmp(what, "boatnote", 8))
        *got = eng_race_note(&song, RACE_BOAT, (uint32_t)atoi(what + 8));
    else if (!strncmp(what, "leafnote", 8))
        *got = eng_leaf_note(&song, (uint32_t)atoi(what + 8) % NLEAVES);
    else if (!strncmp(what, "leafang", 7))
        *got = song.leaf_ang[atoi(what + 7) % NLEAVES];
    else if (!strncmp(what, "leaflen", 7))
        *got = song.leaf_len[atoi(what + 7) % NLEAVES];
    else if (!strncmp(what, "arrow", 5))
        *got = song.arrow[atoi(what + 5) % NCELLS];
    else if (!strncmp(what, "speed", 5))
        *got = song.speed[atoi(what + 5) % NSPRITES];
    else if (!strncmp(what, "hits", 4))
        *got = (int)play.hits[atoi(what + 4) % NCELLS];
    else
        return birds_expect(what, got) || garden_expect(what, got) || road_expect(what, got);
    return 1;
}
#endif
