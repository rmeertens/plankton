/* SPDX-License-Identifier: MPL-2.0 */
#include "frog.h"
#include "plat.h"
#include "fastmath.h"

#define SR 44100.0f

frog_ctl_t fctl;
frog_play_t frogs;

/* a drum: a tone that falls to its pitch, and noise through a filter */
enum { SINE, BELLS, SQUARE, CROAK };                   /* bells: two square waves, out of tune; croak: one that bursts, as claps do */
enum { LOW, BAND, HIGH };
typedef struct {
    float hz, fall, fall_s;                            /* the pitch, how many times higher it starts, how fast it falls */
    float tone, tone_s;                                /* level and decay (seconds) */
    float noise, noise_s, cut;                         /* the same, and the filter (Hz) */
    uint8_t wave, filter, claps;                       /* claps: bursts before the last one */
} drum_t;

static const drum_t KIT[NKITS][NDRUMS] = {
    {   /* studio */
        {50.0f, 3.2f, 0.028f, 1.19f, 0.170f, 0.22f, 0.008f, 3000.0f, SINE, LOW, 0},
        {185.0f, 1.5f, 0.015f, 0.38f, 0.075f, 0.62f, 0.095f, 2300.0f, SINE, BAND, 0},
        {0.0f, 1.0f, 0.010f, 0.00f, 0.010f, 1.52f, 0.075f, 1250.0f, SINE, BAND, 3},
        {0.0f, 1.0f, 0.010f, 0.00f, 0.010f, 0.22f, 0.022f, 6800.0f, SINE, HIGH, 0},
        {0.0f, 1.0f, 0.010f, 0.00f, 0.010f, 0.23f, 0.170f, 6200.0f, SINE, HIGH, 0},
        {105.0f, 1.7f, 0.060f, 0.75f, 0.190f, 0.10f, 0.020f, 1500.0f, SINE, LOW, 0},
        {560.0f, 1.0f, 0.010f, 0.26f, 0.110f, 0.00f, 0.010f, 2600.0f, BELLS, BAND, 0},
        {0.0f, 1.0f, 0.010f, 0.00f, 0.010f, 0.60f, 0.040f, 4800.0f, SINE, BAND, 0},
        {420.0f, 1.3f, 0.004f, 0.42f, 0.018f, 0.55f, 0.012f, 1700.0f, SINE, BAND, 0},
        {2350.0f, 1.0f, 0.010f, 0.34f, 0.030f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {235.0f, 1.25f, 0.018f, 0.62f, 0.130f, 0.12f, 0.006f, 1800.0f, SINE, BAND, 0},
        {74.0f, 1.6f, 0.070f, 0.85f, 0.280f, 0.10f, 0.020f, 1000.0f, SINE, LOW, 0},
        {5200.0f, 1.0f, 0.010f, 0.05f, 0.060f, 0.25f, 0.075f, 7000.0f, SINE, HIGH, 1},
        {1830.0f, 1.0f, 0.010f, 0.05f, 0.420f, 0.14f, 0.240f, 6500.0f, BELLS, HIGH, 0},
        {1210.0f, 1.0f, 0.010f, 0.02f, 0.300f, 0.36f, 0.620f, 4600.0f, BELLS, HIGH, 0},
        {310.0f, 9.0f, 0.045f, 0.36f, 0.110f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {58.0f, 2.60f, 0.020f, 1.31f, 0.100f, 0.42f, 0.006f, 3600.0f, SINE, LOW, 0},
        {215.0f, 1.40f, 0.012f, 0.50f, 0.055f, 0.56f, 0.070f, 3000.0f, SINE, BAND, 0},
        {1500.0f, 1.20f, 0.004f, 0.27f, 0.010f, 1.33f, 0.018f, 2100.0f, SINE, BAND, 1},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.18f, 0.045f, 6200.0f, SINE, HIGH, 0},
        {150.0f, 1.60f, 0.050f, 0.62f, 0.150f, 0.082f, 0.015f, 1800.0f, SINE, LOW, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.58f, 0.065f, 3900.0f, SINE, BAND, 0},
        {830.0f, 1.10f, 0.004f, 0.32f, 0.035f, 0.063f, 0.004f, 2500.0f, SINE, BAND, 0},
        {330.0f, 1.20f, 0.014f, 0.53f, 0.100f, 0.13f, 0.005f, 2400.0f, SINE, BAND, 0},
        {44.0f, 2.40f, 0.050f, 1.51f, 0.320f, 0.063f, 0.010f, 1500.0f, SINE, LOW, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.24f, 0.012f, 7200.0f, SINE, HIGH, 0},
        {165.0f, 1.30f, 0.020f, 0.40f, 0.120f, 0.80f, 0.160f, 1500.0f, SINE, BAND, 0},
    },
    {   /* electro: long and deep below, short and hissing above */
        {43.0f, 4.5f, 0.018f, 1.25f, 0.420f, 0.08f, 0.004f, 2500.0f, SINE, LOW, 0},
        {205.0f, 1.8f, 0.010f, 0.42f, 0.090f, 0.42f, 0.120f, 4200.0f, SINE, HIGH, 0},
        {0.0f, 1.0f, 0.010f, 0.00f, 0.010f, 1.52f, 0.130f, 1050.0f, SINE, BAND, 3},
        {0.0f, 1.0f, 0.010f, 0.00f, 0.010f, 0.24f, 0.013f, 7000.0f, SINE, HIGH, 0},
        {0.0f, 1.0f, 0.010f, 0.00f, 0.010f, 0.22f, 0.260f, 7000.0f, SINE, HIGH, 0},
        {92.0f, 2.4f, 0.090f, 0.80f, 0.260f, 0.0f, 0.010f, 1500.0f, SINE, LOW, 0},
        {540.0f, 1.0f, 0.010f, 0.29f, 0.190f, 0.00f, 0.010f, 2600.0f, BELLS, BAND, 0},
        {1750.0f, 1.0f, 0.010f, 0.34f, 0.022f, 0.14f, 0.010f, 5000.0f, SINE, BAND, 0},
        {1650.0f, 1.0f, 0.010f, 0.30f, 0.012f, 0.40f, 0.008f, 3200.0f, SINE, BAND, 0},
        {2500.0f, 1.0f, 0.010f, 0.34f, 0.026f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {310.0f, 1.15f, 0.020f, 0.60f, 0.110f, 0.00f, 0.010f, 1800.0f, SINE, BAND, 0},
        {62.0f, 2.2f, 0.110f, 0.90f, 0.380f, 0.00f, 0.010f, 1000.0f, SINE, LOW, 0},
        {6400.0f, 1.0f, 0.010f, 0.03f, 0.050f, 0.25f, 0.055f, 7200.0f, SINE, HIGH, 1},
        {2090.0f, 1.0f, 0.010f, 0.06f, 0.300f, 0.10f, 0.180f, 7000.0f, BELLS, HIGH, 0},
        {1470.0f, 1.0f, 0.010f, 0.03f, 0.400f, 0.34f, 0.800f, 5600.0f, BELLS, HIGH, 0},
        {120.0f, 26.0f, 0.060f, 0.34f, 0.180f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {52.0f, 6.00f, 0.014f, 0.93f, 0.160f, 0.078f, 0.004f, 3000.0f, SINE, LOW, 0},
        {180.0f, 1.60f, 0.010f, 0.58f, 0.060f, 0.46f, 0.200f, 2600.0f, SINE, BAND, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 1.21f, 0.035f, 2200.0f, SINE, BAND, 1},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.17f, 0.040f, 7200.0f, SINE, HIGH, 0},
        {138.0f, 2.40f, 0.070f, 0.52f, 0.180f, 0.00f, 0.010f, 1500.0f, SINE, LOW, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.50f, 0.025f, 6400.0f, SINE, BAND, 0},
        {1050.0f, 1.00f, 0.010f, 0.31f, 0.030f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {440.0f, 1.15f, 0.015f, 0.49f, 0.080f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {38.0f, 3.50f, 0.040f, 1.33f, 0.700f, 0.00f, 0.010f, 1500.0f, SINE, LOW, 0},
        {7000.0f, 1.00f, 0.010f, 0.058f, 0.020f, 0.073f, 0.020f, 7000.0f, BELLS, HIGH, 0},
        {240.0f, 1.50f, 0.010f, 0.15f, 0.050f, 0.35f, 0.080f, 5000.0f, SINE, HIGH, 0},
    },
    {   /* jungle: skins, wood and seeds */
        {68.0f, 2.0f, 0.035f, 1.19f, 0.150f, 0.10f, 0.010f, 900.0f, SINE, LOW, 0},
        {330.0f, 1.35f, 0.012f, 0.62f, 0.085f, 0.24f, 0.012f, 2600.0f, SINE, BAND, 0},
        {860.0f, 1.15f, 0.006f, 0.52f, 0.032f, 0.20f, 0.006f, 2500.0f, SINE, BAND, 0},
        {0.0f, 1.0f, 0.010f, 0.0f, 0.010f, 0.50f, 0.018f, 5200.0f, SINE, BAND, 0},
        {0.0f, 1.0f, 0.010f, 0.0f, 0.010f, 0.55f, 0.120f, 3600.0f, SINE, BAND, 0},
        {165.0f, 1.45f, 0.040f, 0.78f, 0.170f, 0.10f, 0.010f, 1500.0f, SINE, LOW, 0},
        {1240.0f, 1.0f, 0.010f, 0.20f, 0.200f, 0.00f, 0.010f, 2600.0f, BELLS, BAND, 0},
        {520.0f, 0.62f, 0.050f, 0.55f, 0.075f, 0.05f, 0.010f, 2000.0f, SINE, BAND, 0},
        {690.0f, 1.2f, 0.004f, 0.50f, 0.022f, 0.20f, 0.006f, 2200.0f, SINE, BAND, 0},
        {1980.0f, 1.0f, 0.010f, 0.36f, 0.036f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {205.0f, 1.3f, 0.022f, 0.66f, 0.170f, 0.14f, 0.008f, 1500.0f, SINE, BAND, 0},
        {98.0f, 1.35f, 0.050f, 0.85f, 0.240f, 0.12f, 0.014f, 900.0f, SINE, LOW, 0},
        {4300.0f, 1.0f, 0.010f, 0.07f, 0.070f, 0.38f, 0.100f, 5600.0f, SINE, BAND, 2},
        {3100.0f, 1.0f, 0.010f, 0.32f, 0.480f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {105.0f, 1.0f, 0.010f, 0.34f, 0.700f, 1.00f, 0.500f, 700.0f, SINE, BAND, 0},
        {900.0f, 0.45f, 0.090f, 0.34f, 0.150f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {82.0f, 1.80f, 0.025f, 1.27f, 0.110f, 0.23f, 0.012f, 1200.0f, SINE, LOW, 0},
        {420.0f, 1.30f, 0.010f, 0.52f, 0.060f, 0.22f, 0.010f, 3200.0f, SINE, BAND, 0},
        {1300.0f, 1.10f, 0.005f, 0.52f, 0.022f, 0.31f, 0.008f, 3000.0f, SINE, BAND, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.34f, 0.035f, 4300.0f, SINE, BAND, 0},
        {230.0f, 1.40f, 0.030f, 0.54f, 0.130f, 0.069f, 0.008f, 1800.0f, SINE, LOW, 0},
        {660.0f, 0.60f, 0.040f, 0.39f, 0.060f, 0.047f, 0.010f, 2200.0f, SINE, BAND, 0},
        {1050.0f, 1.15f, 0.005f, 0.29f, 0.040f, 0.058f, 0.004f, 2600.0f, SINE, BAND, 0},
        {290.0f, 1.35f, 0.018f, 0.53f, 0.130f, 0.13f, 0.007f, 1900.0f, SINE, BAND, 0},
        {55.0f, 1.70f, 0.050f, 1.49f, 0.260f, 0.12f, 0.012f, 800.0f, SINE, LOW, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.38f, 0.012f, 6400.0f, SINE, BAND, 0},
        {270.0f, 1.30f, 0.015f, 0.48f, 0.100f, 0.66f, 0.060f, 1800.0f, SINE, BAND, 2},
    },
    {   /* boom: long and deep, with crisp hats */
        {41.0f, 4.00f, 0.020f, 1.25f, 0.600f, 0.100f, 0.003f, 3500.0f, SINE, LOW, 0},
        {195.0f, 1.60f, 0.010f, 0.39f, 0.070f, 0.54f, 0.160f, 3400.0f, SINE, BAND, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 1.27f, 0.110f, 1500.0f, SINE, BAND, 3},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.23f, 0.012f, 7200.0f, SINE, HIGH, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.21f, 0.220f, 7200.0f, SINE, HIGH, 0},
        {80.0f, 2.20f, 0.080f, 0.75f, 0.340f, 0.00f, 0.010f, 1500.0f, SINE, LOW, 0},
        {800.0f, 1.00f, 0.010f, 0.23f, 0.260f, 0.00f, 0.010f, 3000.0f, BELLS, BAND, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.52f, 0.030f, 6200.0f, SINE, BAND, 0},
        {1750.0f, 1.10f, 0.004f, 0.38f, 0.014f, 0.25f, 0.006f, 3500.0f, SINE, BAND, 0},
        {2500.0f, 1.00f, 0.010f, 0.34f, 0.028f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {175.0f, 1.30f, 0.030f, 0.69f, 0.220f, 0.00f, 0.010f, 1500.0f, SINE, BAND, 0},
        {55.0f, 2.40f, 0.120f, 0.75f, 0.500f, 0.00f, 0.010f, 900.0f, SINE, LOW, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.24f, 0.060f, 7200.0f, SINE, HIGH, 2},
        {2600.0f, 1.00f, 0.010f, 0.074f, 0.500f, 0.093f, 0.250f, 7200.0f, BELLS, HIGH, 0},
        {1700.0f, 1.00f, 0.010f, 0.024f, 0.500f, 0.32f, 1.000f, 6000.0f, BELLS, HIGH, 0},
        {60.0f, 14.00f, 0.120f, 0.37f, 0.350f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {50.0f, 5.00f, 0.015f, 1.02f, 0.300f, 0.16f, 0.004f, 4000.0f, SINE, LOW, 0},
        {260.0f, 1.40f, 0.008f, 0.24f, 0.045f, 0.37f, 0.090f, 5000.0f, SINE, HIGH, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 1.16f, 0.020f, 2600.0f, SINE, BAND, 1},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.18f, 0.030f, 7200.0f, SINE, HIGH, 0},
        {120.0f, 2.20f, 0.060f, 0.59f, 0.240f, 0.00f, 0.010f, 1500.0f, SINE, LOW, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.49f, 0.055f, 5200.0f, SINE, BAND, 0},
        {900.0f, 1.10f, 0.004f, 0.32f, 0.030f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {260.0f, 1.25f, 0.025f, 0.56f, 0.160f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {33.0f, 3.00f, 0.050f, 1.43f, 0.950f, 0.00f, 0.010f, 900.0f, SINE, LOW, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.18f, 0.006f, 7200.0f, SINE, HIGH, 0},
        {150.0f, 1.50f, 0.020f, 0.35f, 0.100f, 0.71f, 0.280f, 1900.0f, SINE, BAND, 0},
    },
    {   /* lo-fi: soft and dusty */
        {56.0f, 2.40f, 0.030f, 1.32f, 0.140f, 0.34f, 0.012f, 900.0f, SINE, LOW, 0},
        {170.0f, 1.40f, 0.020f, 0.49f, 0.080f, 0.76f, 0.100f, 1500.0f, SINE, BAND, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 1.76f, 0.080f, 1000.0f, SINE, BAND, 2},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.45f, 0.022f, 3600.0f, SINE, BAND, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.52f, 0.130f, 3200.0f, SINE, BAND, 0},
        {98.0f, 1.60f, 0.050f, 0.85f, 0.170f, 0.16f, 0.030f, 800.0f, SINE, LOW, 0},
        {490.0f, 1.00f, 0.010f, 0.24f, 0.120f, 0.00f, 0.010f, 1600.0f, BELLS, BAND, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.72f, 0.045f, 3000.0f, SINE, BAND, 0},
        {380.0f, 1.30f, 0.005f, 0.42f, 0.020f, 0.42f, 0.012f, 1400.0f, SINE, BAND, 0},
        {1500.0f, 1.00f, 0.010f, 0.34f, 0.030f, 0.043f, 0.020f, 2000.0f, SINE, BAND, 0},
        {215.0f, 1.30f, 0.020f, 0.65f, 0.110f, 0.15f, 0.010f, 1300.0f, SINE, BAND, 0},
        {68.0f, 1.60f, 0.060f, 0.93f, 0.240f, 0.16f, 0.030f, 700.0f, SINE, LOW, 0},
        {3000.0f, 1.00f, 0.010f, 0.12f, 0.050f, 0.49f, 0.070f, 3800.0f, SINE, BAND, 1},
        {1100.0f, 1.00f, 0.010f, 0.11f, 0.350f, 0.22f, 0.200f, 3400.0f, BELLS, BAND, 0},
        {800.0f, 1.00f, 0.010f, 0.076f, 0.300f, 0.76f, 0.500f, 2600.0f, BELLS, BAND, 0},
        {250.0f, 6.00f, 0.050f, 0.37f, 0.120f, 0.091f, 0.050f, 2000.0f, SINE, BAND, 0},
        {66.0f, 2.20f, 0.020f, 1.33f, 0.090f, 0.58f, 0.010f, 1400.0f, SINE, LOW, 0},
        {210.0f, 1.30f, 0.015f, 0.43f, 0.060f, 0.86f, 0.070f, 2100.0f, SINE, BAND, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 1.66f, 0.020f, 1600.0f, SINE, BAND, 1},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.40f, 0.040f, 3000.0f, SINE, BAND, 0},
        {140.0f, 1.50f, 0.040f, 0.69f, 0.130f, 0.13f, 0.020f, 1000.0f, SINE, LOW, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.72f, 0.070f, 2400.0f, SINE, BAND, 0},
        {700.0f, 1.10f, 0.004f, 0.32f, 0.035f, 0.097f, 0.006f, 1800.0f, SINE, BAND, 0},
        {300.0f, 1.25f, 0.016f, 0.56f, 0.090f, 0.13f, 0.010f, 1600.0f, SINE, BAND, 0},
        {48.0f, 2.00f, 0.040f, 1.48f, 0.240f, 0.25f, 0.020f, 600.0f, SINE, LOW, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.51f, 0.010f, 4200.0f, SINE, BAND, 0},
        {150.0f, 1.20f, 0.020f, 0.28f, 0.100f, 1.24f, 0.170f, 1100.0f, SINE, BAND, 0},
    },
    {   /* chiptune: squares and bursts, as an old game has */
        {55.0f, 7.00f, 0.030f, 0.43f, 0.090f, 0.00f, 0.010f, 5000.0f, SQUARE, LOW, 0},
        {220.0f, 1.60f, 0.020f, 0.26f, 0.040f, 0.52f, 0.090f, 4500.0f, SQUARE, LOW, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.97f, 0.060f, 3000.0f, SINE, BAND, 2},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.15f, 0.014f, 7200.0f, SINE, HIGH, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.15f, 0.120f, 7200.0f, SINE, HIGH, 0},
        {130.0f, 2.60f, 0.070f, 0.33f, 0.140f, 0.00f, 0.010f, 5000.0f, SQUARE, LOW, 0},
        {1320.0f, 1.00f, 0.010f, 0.18f, 0.140f, 0.00f, 0.010f, 6000.0f, SQUARE, LOW, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.52f, 0.030f, 5000.0f, SINE, BAND, 0},
        {1000.0f, 2.00f, 0.004f, 0.29f, 0.012f, 0.00f, 0.010f, 6000.0f, SQUARE, LOW, 0},
        {2100.0f, 1.00f, 0.010f, 0.26f, 0.022f, 0.00f, 0.010f, 7000.0f, SQUARE, LOW, 0},
        {260.0f, 2.00f, 0.030f, 0.34f, 0.080f, 0.00f, 0.010f, 5000.0f, SQUARE, LOW, 0},
        {90.0f, 2.40f, 0.100f, 0.30f, 0.200f, 0.00f, 0.010f, 4000.0f, SQUARE, LOW, 0},
        {3520.0f, 1.00f, 0.010f, 0.19f, 0.040f, 0.19f, 0.050f, 7000.0f, SQUARE, LOW, 1},
        {1760.0f, 1.00f, 0.010f, 0.083f, 0.300f, 0.00f, 0.010f, 7000.0f, BELLS, LOW, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.75f, 0.450f, 3500.0f, SINE, LOW, 0},
        {160.0f, 16.00f, 0.090f, 0.24f, 0.160f, 0.00f, 0.010f, 6000.0f, SQUARE, LOW, 0},
        {65.0f, 10.00f, 0.018f, 0.41f, 0.070f, 0.10f, 0.010f, 5000.0f, SQUARE, LOW, 0},
        {330.0f, 1.80f, 0.015f, 0.23f, 0.030f, 0.46f, 0.055f, 6000.0f, SQUARE, LOW, 0},
        {990.0f, 1.00f, 0.010f, 0.34f, 0.010f, 0.89f, 0.020f, 4000.0f, SQUARE, LOW, 1},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.14f, 0.030f, 6500.0f, SINE, HIGH, 0},
        {195.0f, 2.40f, 0.060f, 0.29f, 0.110f, 0.00f, 0.010f, 5000.0f, SQUARE, LOW, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.59f, 0.050f, 3800.0f, SINE, BAND, 0},
        {700.0f, 1.00f, 0.010f, 0.24f, 0.030f, 0.00f, 0.010f, 5000.0f, SQUARE, LOW, 0},
        {390.0f, 2.00f, 0.025f, 0.30f, 0.060f, 0.00f, 0.010f, 5000.0f, SQUARE, LOW, 0},
        {42.0f, 5.00f, 0.060f, 0.45f, 0.200f, 0.00f, 0.010f, 3500.0f, SQUARE, LOW, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.21f, 0.007f, 7200.0f, SINE, HIGH, 0},
        {150.0f, 3.00f, 0.030f, 0.29f, 0.070f, 0.43f, 0.160f, 3000.0f, SQUARE, LOW, 0},
    },
    {   /* latin: timbales, congas, claves and a cowbell */
        {62.0f, 1.90f, 0.030f, 1.46f, 0.170f, 0.15f, 0.010f, 1000.0f, SINE, LOW, 0},
        {400.0f, 1.15f, 0.010f, 0.50f, 0.110f, 0.35f, 0.030f, 3200.0f, SINE, BAND, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 1.37f, 0.050f, 1700.0f, SINE, BAND, 3},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.19f, 0.030f, 6500.0f, SINE, HIGH, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.38f, 0.140f, 5200.0f, SINE, BAND, 1},
        {245.0f, 1.25f, 0.020f, 0.55f, 0.170f, 0.13f, 0.010f, 2200.0f, SINE, BAND, 0},
        {587.0f, 1.00f, 0.010f, 0.27f, 0.090f, 0.089f, 0.010f, 2400.0f, BELLS, BAND, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.53f, 0.045f, 5600.0f, SINE, BAND, 0},
        {1900.0f, 1.05f, 0.004f, 0.29f, 0.030f, 0.23f, 0.008f, 3500.0f, SINE, BAND, 0},
        {2450.0f, 1.00f, 0.010f, 0.33f, 0.035f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {195.0f, 1.20f, 0.018f, 0.70f, 0.160f, 0.15f, 0.006f, 1500.0f, SINE, BAND, 0},
        {110.0f, 1.35f, 0.030f, 0.72f, 0.230f, 0.10f, 0.010f, 900.0f, SINE, LOW, 0},
        {5800.0f, 1.00f, 0.010f, 0.053f, 0.090f, 0.23f, 0.080f, 6800.0f, SINE, HIGH, 2},
        {1500.0f, 1.00f, 0.010f, 0.097f, 0.300f, 0.12f, 0.150f, 5500.0f, BELLS, HIGH, 0},
        {1050.0f, 1.00f, 0.010f, 0.045f, 0.400f, 0.36f, 0.700f, 4200.0f, BELLS, HIGH, 0},
        {740.0f, 0.70f, 0.100f, 0.43f, 0.160f, 0.043f, 0.020f, 2500.0f, SINE, BAND, 0},
        {78.0f, 1.70f, 0.025f, 1.35f, 0.120f, 0.25f, 0.010f, 1400.0f, SINE, LOW, 0},
        {560.0f, 1.12f, 0.008f, 0.43f, 0.090f, 0.30f, 0.025f, 4000.0f, SINE, BAND, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 1.31f, 0.022f, 2300.0f, SINE, BAND, 1},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.37f, 0.020f, 5000.0f, SINE, BAND, 2},
        {330.0f, 1.20f, 0.018f, 0.47f, 0.140f, 0.11f, 0.008f, 2600.0f, SINE, BAND, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.50f, 0.090f, 4400.0f, SINE, BAND, 1},
        {1150.0f, 1.06f, 0.005f, 0.28f, 0.045f, 0.045f, 0.004f, 2800.0f, SINE, BAND, 0},
        {310.0f, 1.18f, 0.014f, 0.56f, 0.100f, 0.20f, 0.006f, 2300.0f, SINE, BAND, 0},
        {52.0f, 1.60f, 0.040f, 1.43f, 0.300f, 0.12f, 0.012f, 800.0f, SINE, LOW, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.25f, 0.012f, 6500.0f, SINE, HIGH, 0},
        {330.0f, 1.10f, 0.010f, 0.46f, 0.140f, 0.57f, 0.070f, 2600.0f, SINE, BAND, 3},
    },
    {   /* kitchen: pots, glasses, spoons and a cork */
        {92.0f, 1.50f, 0.020f, 1.25f, 0.160f, 0.31f, 0.012f, 1100.0f, SINE, LOW, 0},
        {610.0f, 1.05f, 0.010f, 0.32f, 0.160f, 0.55f, 0.030f, 2600.0f, BELLS, BAND, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 1.04f, 0.050f, 2600.0f, SINE, BAND, 2},
        {5200.0f, 1.00f, 0.010f, 0.10f, 0.030f, 0.042f, 0.008f, 7000.0f, BELLS, BAND, 0},
        {3900.0f, 1.00f, 0.010f, 0.14f, 0.220f, 0.046f, 0.030f, 7000.0f, BELLS, BAND, 0},
        {180.0f, 1.20f, 0.020f, 0.24f, 0.220f, 0.067f, 0.012f, 1500.0f, BELLS, LOW, 0},
        {2093.0f, 1.00f, 0.010f, 0.23f, 0.450f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.53f, 0.060f, 4600.0f, SINE, BAND, 1},
        {1450.0f, 1.05f, 0.004f, 0.32f, 0.020f, 0.36f, 0.007f, 3800.0f, SINE, BAND, 0},
        {2900.0f, 1.00f, 0.010f, 0.33f, 0.030f, 0.19f, 0.005f, 5000.0f, SINE, BAND, 0},
        {350.0f, 1.10f, 0.010f, 0.52f, 0.180f, 0.16f, 0.010f, 1800.0f, SINE, BAND, 0},
        {125.0f, 1.25f, 0.030f, 0.68f, 0.250f, 0.26f, 0.020f, 900.0f, SINE, LOW, 0},
        {4400.0f, 1.00f, 0.010f, 0.14f, 0.080f, 0.20f, 0.050f, 6500.0f, BELLS, BAND, 3},
        {3136.0f, 1.00f, 0.010f, 0.16f, 0.700f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {870.0f, 1.00f, 0.010f, 0.14f, 0.500f, 0.60f, 0.350f, 3800.0f, BELLS, BAND, 2},
        {420.0f, 0.35f, 0.025f, 0.49f, 0.030f, 0.28f, 0.012f, 2400.0f, SINE, BAND, 0},
        {115.0f, 1.40f, 0.016f, 1.13f, 0.100f, 0.45f, 0.014f, 1700.0f, SINE, LOW, 0},
        {840.0f, 1.04f, 0.010f, 0.34f, 0.110f, 0.54f, 0.020f, 3400.0f, BELLS, BAND, 0},
        {900.0f, 1.80f, 0.006f, 0.57f, 0.014f, 0.68f, 0.010f, 2500.0f, SINE, BAND, 0},
        {6100.0f, 1.00f, 0.010f, 0.082f, 0.050f, 0.033f, 0.006f, 7200.0f, BELLS, BAND, 0},
        {260.0f, 1.15f, 0.020f, 0.21f, 0.170f, 0.060f, 0.010f, 2000.0f, BELLS, LOW, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.53f, 0.110f, 3600.0f, SINE, BAND, 0},
        {980.0f, 1.10f, 0.004f, 0.32f, 0.028f, 0.096f, 0.005f, 2500.0f, SINE, BAND, 0},
        {520.0f, 1.08f, 0.010f, 0.44f, 0.140f, 0.13f, 0.008f, 2400.0f, SINE, BAND, 0},
        {70.0f, 1.40f, 0.030f, 1.51f, 0.240f, 0.27f, 0.020f, 900.0f, SINE, LOW, 0},
        {4700.0f, 1.00f, 0.010f, 0.13f, 0.014f, 0.079f, 0.005f, 7000.0f, BELLS, BAND, 0},
        {430.0f, 1.05f, 0.010f, 0.32f, 0.200f, 0.64f, 0.050f, 2000.0f, BELLS, BAND, 0},
    },
    {   /* pond: drops, bubbles, reeds and croaks */
        {75.0f, 0.55f, 0.030f, 1.47f, 0.150f, 0.13f, 0.010f, 900.0f, SINE, LOW, 0},
        {145.0f, 1.00f, 0.010f, 1.07f, 0.050f, 0.32f, 0.050f, 1100.0f, CROAK, BAND, 4},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 1.83f, 0.090f, 900.0f, SINE, BAND, 2},
        {2600.0f, 0.60f, 0.010f, 0.26f, 0.015f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {1800.0f, 0.45f, 0.050f, 0.26f, 0.120f, 0.045f, 0.050f, 4000.0f, SINE, BAND, 0},
        {210.0f, 0.60f, 0.050f, 0.81f, 0.130f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {1568.0f, 1.00f, 0.010f, 0.23f, 0.300f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.60f, 0.090f, 3400.0f, SINE, BAND, 0},
        {760.0f, 0.50f, 0.012f, 0.37f, 0.030f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {2000.0f, 0.75f, 0.008f, 0.34f, 0.030f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {420.0f, 0.50f, 0.030f, 0.64f, 0.070f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {120.0f, 0.60f, 0.070f, 1.00f, 0.200f, 0.12f, 0.030f, 700.0f, SINE, LOW, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.46f, 0.070f, 5200.0f, SINE, BAND, 4},
        {2349.0f, 1.00f, 0.010f, 0.16f, 0.600f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 1.14f, 0.550f, 1300.0f, SINE, BAND, 0},
        {95.0f, 1.00f, 0.010f, 1.09f, 0.090f, 0.22f, 0.050f, 800.0f, CROAK, BAND, 7},
        {95.0f, 0.50f, 0.020f, 1.51f, 0.100f, 0.14f, 0.008f, 1200.0f, SINE, LOW, 0},
        {230.0f, 1.00f, 0.010f, 1.01f, 0.040f, 0.20f, 0.030f, 1600.0f, CROAK, BAND, 3},
        {1100.0f, 0.40f, 0.012f, 0.59f, 0.020f, 0.39f, 0.010f, 2500.0f, SINE, BAND, 0},
        {3300.0f, 0.70f, 0.008f, 0.23f, 0.022f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {300.0f, 0.55f, 0.040f, 0.65f, 0.100f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {0.0f, 1.00f, 0.010f, 0.00f, 0.010f, 0.67f, 0.140f, 2600.0f, SINE, BAND, 0},
        {1000.0f, 0.60f, 0.010f, 0.30f, 0.040f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {620.0f, 0.50f, 0.025f, 0.54f, 0.055f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {58.0f, 0.60f, 0.050f, 1.35f, 0.280f, 0.094f, 0.020f, 700.0f, SINE, LOW, 0},
        {4000.0f, 0.70f, 0.006f, 0.30f, 0.010f, 0.00f, 0.010f, 3000.0f, SINE, BAND, 0},
        {180.0f, 1.00f, 0.010f, 0.81f, 0.120f, 0.20f, 0.060f, 1300.0f, CROAK, BAND, 5},
    },
};
static const drum_t CLICK = {1250.0f, 1.0f, 0.010f, 0.42f, 0.022f, 0.10f, 0.004f, 4000.0f, SINE, BAND, 0};
static const float PAN[NDRUMS + 1] = {0.5f, 0.5f, 0.58f, 0.34f, 0.36f, 0.62f, 0.70f, 0.28f,
                                      0.42f, 0.66f, 0.40f, 0.70f, 0.30f, 0.68f, 0.32f, 0.55f,
                                      0.5f, 0.46f, 0.60f, 0.38f, 0.42f, 0.74f, 0.56f, 0.34f, 0.5f, 0.30f, 0.54f, 0.5f};
static const uint8_t HOLD[NKITS] = {1, 1, 1, 1, 4, 3, 1, 1, 1};                /* a sample lasts this many: rough, for lo-fi and chiptune */
static const float GRAIN[NKITS] = {0.0f, 0.0f, 0.0f, 0.0f, 40.0f, 20.0f, 0.0f, 0.0f, 0.0f};    /* and its level is one of so many */

typedef struct {
    float inc, up, fall;                               /* turns a sample; the rest of the fall, and what is left of it a sample */
    float ph, ph2;
    float tone, tone_k, noise, noise_k, rest_k, last_k, burst, croak;         /* levels, and what is left of them a sample; the claps' full levels, and the last one's decay */
    float low, band, f;                                /* the filter */
    float gone, out;                                   /* the last sample, and what a new hit cut off: it fades, without a click */
    float gl, gr;
    uint32_t next;                                     /* samples to the next clap */
    float grain, held;                                 /* the rough kits: levels in 1, and the sample that lasts */
    uint8_t wave, filter, claps, on, hold, wait;
} hit_t;

static hit_t hit[NDRUMS + 1];                          /* one of each at a time, and the click */
static uint32_t seen_w, noise_seed = 0x1D872B41u;
static uint32_t skip[NDRUMS];

void frog_defaults(song_t *s)
{
    uint32_t i;
    for (i = 0; i < FROG_STEPS; i++)
        frog_put(s, i, 0);
    for (i = 0; i < NDRUMS; i++) {
        *frog_tune_of(s, i) = 0;
        *frog_loud_of(s, i) = 7;
    }
    s->frog_bars = 0;
    s->frog_click = CLICK_AUTO;
    s->frog_kit = 0;
    s->frog_swing = 0;
}

int frog_ok(const song_t *s)
{
    uint32_t i;
    for (i = 0; i < NDRUMS; i++) {
        int32_t tune = *frog_tune_of((song_t *)s, i);
        if (tune < -FROG_TUNE || tune > FROG_TUNE || *frog_loud_of((song_t *)s, i) > LOUD_MAX)
            return 0;
    }
    return s->frog_bars <= 2u && s->frog_click < NCLICKS && s->frog_kit < NKITS && s->frog_swing <= FROG_SWING;
}

/* ------------------------------------------------------------------- loop --- */
uint32_t frog_at(const song_t *s, uint32_t step)
{
    return (s->frog_hit[step] | (uint32_t)s->frog_hit2[step] << 8 | (uint32_t)s->frog_hit3[step] << 16 | (uint32_t)s->frog_hit4[step] << 24) & ALL_DRUMS;
}

void frog_put(song_t *s, uint32_t step, uint32_t bits)
{
    s->frog_hit[step] = (uint8_t)bits;
    s->frog_hit2[step] = (uint8_t)(bits >> 8);
    s->frog_hit3[step] = (uint8_t)(bits >> 16);
    s->frog_hit4[step] = (uint8_t)(bits >> 24);
}

int8_t *frog_tune_of(song_t *s, uint32_t d) { return d < 8u ? &s->frog_tune[d] : d < 16u ? &s->frog_tune2[d - 8u] : &s->frog_tune3[d - 16u]; }

uint8_t *frog_loud_of(song_t *s, uint32_t d) { return d < 8u ? &s->frog_loud[d] : d < 16u ? &s->frog_loud2[d - 8u] : &s->frog_loud3[d - 16u]; }

uint32_t frog_len(const song_t *s) { return 16u << s->frog_bars; }

int frog_empty(const song_t *s)
{
    uint32_t i;
    for (i = 0; i < frog_len(s); i++)
        if (frog_at(s, i))
            return 0;
    return 1;
}

uint32_t frog_tick(const song_t *s, uint32_t step) { return step * STEP_TICKS + (step & 1u ? s->frog_swing : 0u); }

uint32_t frog_nearest(const song_t *s, float pos)
{
    uint32_t a = (uint32_t)pos / STEP_TICKS;
    float mid;
    if (a && (float)frog_tick(s, a) > pos)             /* (before a late one) */
        a--;
    mid = 0.5f * (float)(frog_tick(s, a) + frog_tick(s, a + 1u));
    return pos < mid ? a : a + 1u;
}

/* ------------------------------------------------------------------ sound --- */
static float left_of(float seconds) { return fm_expf(-1.0f / (seconds * SR)); }

static void strike(uint32_t v, const drum_t *d, float tune, float vel, uint32_t kit)
{
    hit_t *h = &hit[v];
    float k = fm_exp2f(tune / 12.0f), cut = fm_minf(d->cut * fm_sqrtf(k), 7200.0f);
    h->gone += h->out;
    h->inc = d->hz * k / SR;
    h->up = h->inc * (d->fall - 1.0f);
    h->fall = left_of(d->fall_s);
    h->ph = h->ph2 = 0.0f;
    h->tone = d->tone * vel;
    h->tone_k = left_of(d->wave == CROAK && d->claps ? 0.006f : d->tone_s);
    h->last_k = left_of(d->tone_s);
    h->noise = h->burst = d->noise * vel;
    h->noise_k = left_of(d->claps ? 0.004f : d->noise_s);
    h->rest_k = left_of(d->noise_s);
    h->claps = d->claps;
    h->croak = d->wave == CROAK && d->claps ? h->tone : 0.0f;
    h->next = d->wave == CROAK ? 800u : 440u;          /* 18 or 10 ms */
    h->low = h->band = 0.0f;
    h->f = 2.0f * fm_sin_turns(0.5f * cut / SR);
    h->wave = d->wave;
    h->filter = d->filter;
    h->hold = HOLD[kit];
    h->wait = 0;
    h->grain = GRAIN[kit] / fm_maxf(vel, 0.01f);
    h->gl = fm_cosf(PAN[v] * (FM_PI * 0.5f));
    h->gr = fm_sinf(PAN[v] * (FM_PI * 0.5f));
    h->on = 1;
}

static void drum(uint32_t d, float vel)
{
    float loud = (float)*frog_loud_of(&song, d) * (1.0f / 7.0f);
    uint32_t kit = song.frog_kit % NKITS;
    frogs.hits[d]++;
    play.notes++;
    if (d == DR_HAT || d == DR_HAT2 || d == DR_HAT3) { /* a closed hat shuts the open one */
        hit[DR_OPEN].tone_k = hit[DR_OPEN].noise_k = left_of(0.006f);
    }
    strike(d, &KIT[kit][d], (float)*frog_tune_of(&song, d), vel * loud * loud, kit);
}

void frog_silence(void)
{
    uint32_t i;
    for (i = 0; i <= NDRUMS; i++) {
        hit[i].on = 0;
        hit[i].tone = hit[i].noise = hit[i].out = hit[i].gone = 0.0f;
    }
}

void frog_render(uint32_t n, float *l, float *r, float *verb)
{
    uint32_t v, i;
    for (v = 0; v <= NDRUMS; v++) {
        hit_t *h = &hit[v];
        uint32_t seed = noise_seed;
        float o = 0.0f;
        if (!h->on)
            continue;
        for (i = 0; i < n; i++) {
            float in = 0.0f, high;
            if (h->wave == BELLS) {
                h->ph2 += h->inc * 1.483f;
                h->ph2 -= h->ph2 >= 1.0f ? 1.0f : 0.0f;
                in = ((h->ph < 0.5f ? 1.0f : -1.0f) + (h->ph2 < 0.5f ? 1.0f : -1.0f)) * h->tone;
            } else if (h->wave != SINE) {
                in = h->ph < 0.5f ? h->tone : -h->tone;
            }
            if (h->noise > 1e-5f) {
                seed ^= seed << 13;
                seed ^= seed >> 17;
                seed ^= seed << 5;
                in += (float)(int32_t)seed * (1.0f / 2147483648.0f) * h->noise;
            }
            h->low += h->f * h->band;
            high = in - h->low - 0.8f * h->band;
            h->band += h->f * high;
            o = h->filter == LOW ? h->low : h->filter == BAND ? h->band : high;
            if (h->wave == SINE)
                o += fm_sin_turns(h->ph) * h->tone;
            h->ph += h->inc + h->up;
            h->ph -= h->ph >= 1.0f ? 1.0f : 0.0f;
            h->up *= h->fall;
            h->tone *= h->tone_k;
            h->noise *= h->noise_k;
            if (h->claps && !--h->next) {
                h->next = h->wave == CROAK ? 800u : 440u;
                h->noise = h->burst;
                h->tone = h->wave == CROAK ? h->croak : h->tone;
                if (!--h->claps) {
                    h->noise_k = h->rest_k;
                    h->tone_k = h->last_k;
                }
            }
            if (h->hold > 1u) {
                if (!h->wait) {
                    h->wait = h->hold;
                    h->held = (float)(int32_t)(o * h->grain + (o < 0.0f ? -0.5f : 0.5f)) / h->grain;
                }
                h->wait--;
                o = h->held;
            }
            o += h->gone;
            h->gone *= 0.96f;
            l[i] += o * h->gl;
            r[i] += o * h->gr;
            verb[i] += o * 0.10f;
        }
        noise_seed = seed;
        h->out = o;
        h->up = fm_flush(h->up);
        h->low = fm_flush(h->low);
        h->band = fm_flush(h->band);
        if (!h->claps && h->tone < 1e-4f && h->noise < 1e-4f && fm_fabsf(h->gone) < 1e-4f && fm_fabsf(o) < 1e-4f) {
            h->on = 0;
            h->tone = h->noise = h->out = h->gone = 0.0f;
        }
    }
}

/* ------------------------------------------------------------------ clock --- */
void frog_home(void)
{
    uint32_t i;
    for (i = 0; i < NDRUMS; i++)
        skip[i] = NO_STEP;
}

void frog_keys(int here)
{
    if (!here) {
        seen_w = fctl.w;
        return;
    }
    if (fctl.w - seen_w > FROG_RING)
        seen_w = fctl.w - FROG_RING;
    while (seen_w != fctl.w) {
        uint32_t i = seen_w++ % FROG_RING, d = fctl.drum[i] % NDRUMS;
        if (fctl.step[i] != NO_STEP)
            skip[d] = fctl.step[i];
        drum(d, 1.0f);
    }
}

void frog_step(uint32_t tick)
{
    uint32_t s = tick / STEP_TICKS, d, bits;
    if (tick != frog_tick(&song, s))
        return;
    if (s % 4u == 0u && (song.frog_click == CLICK_ON || (song.frog_click == CLICK_AUTO && frog_empty(&song)))) {
        strike(NDRUMS, &CLICK, s % 16u ? 0.0f : 7.0f, s % 16u ? 0.75f : 1.0f, 0);         /* the bar's first is higher */
        frogs.clicks++;
    }
    bits = frog_at(&song, s % frog_len(&song));
    for (d = 0; d < NDRUMS; d++)
        if (bits >> d & 1u && skip[d] != s)
            drum(d, s % 4u ? 0.85f : 1.0f);
}
