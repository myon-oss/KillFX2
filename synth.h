// Sintesis suara kill (WAV 16-bit mono) - tanpa file audio eksternal
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <vector>

static const int SOUNDS = 21;
static const float TAU = 6.2831853f;

// nada dengan peluruhan; aktif mulai detik 'at'
static float Ping(float t, float at, float f, float decay) {
    float d = t - at;
    return d < 0 ? 0 : sinf(TAU * f * d) * expf(-d * decay);
}
// dentuman sub-bass
static float Boom(float t, float at) {
    float d = t - at;
    if (d < 0) return 0;
    return sinf(TAU * (38 * d + 6.5f * (1 - expf(-d * 16)))) * expf(-d * 3.5f);
}

static std::vector<uint8_t> MakeKillWav(int id, int level, int volume) {
    const int rate = 44100;
    float dur = 1.5f;
    if (id == 3) dur = 3.8f;
    if (id == 8) dur = 4.4f;
    if (id == 9) dur = 4.2f;
    if (id == 13) dur = 2.8f;
    if (id == 15 || id == 17) dur = 2.4f;
    if (id == 16 || id == 18 || id == 20) dur = 2.8f;
    const int n = (int)(rate * dur);
    std::vector<float> a(n);
    uint32_t seed = 12345 + id * 77;
    float lp = 0, ph = 0, hold = 0;
    const float m = powf(2.0f, level * 2 / 12.0f);      // kill beruntun = nada naik

    for (int i = 0; i < n; i++) {
        float t = (float)i / rate, v = 0;
        seed = seed * 1103515245u + 12345u;
        float nz = ((seed >> 16) & 0x7FFF) / 16384.0f - 1.0f;
        lp += (nz - lp) * 0.04f;
        float hp = nz - lp, crack = hp * expf(-t * 45.0f);
        switch (id) {
        case 0:  // kristal
            v = Boom(t, 0) * 0.7f + crack * 0.5f;
            for (int k = 0; k < 6; k++) v += Ping(t, k * 0.055f, 880 * m * powf(1.26f, (float)k), 6) * 0.17f;
            break;
        case 1:  // petir
            v = Boom(t, 0) + nz * expf(-t * 7) * (sinf(TAU * 43 * t) > 0 ? 0.8f : 0.15f) + lp * expf(-t * 2.5f) * 2.5f;
            break;
        case 2:  // api
            v = Boom(t, 0) + lp * 4 * (t < 0.2f ? t * 5 : expf(-(t - 0.2f) * 2.2f)) + ((seed & 1023) < 4 ? nz : 0);
            break;
        case 3:  // lubang hitam: sedotan naik, hening, ledakan
            if (t < 2.4f) {
                float k = t / 2.4f;
                ph += (40 + 900 * k * k * m) / rate;
                v = (sinf(TAU * ph) * 0.45f + lp * 3) * k * (0.7f + 0.3f * sinf(TAU * (4 + 20 * k) * t));
            }
            v += Boom(t, 2.55f) * 1.4f + (t > 2.55f ? nz * expf(-(t - 2.55f) * 6) * 0.6f : 0);
            break;
        case 4:  // malaikat
            for (int k = 0; k < 4; k++) {
                static const float c[4] = { 1, 1.25f, 1.5f, 2 };
                float f = 392 * m * c[k];
                v += (sinf(TAU * f * t) + sinf(TAU * f * 1.006f * t)) * 0.1f * (t < 0.15f ? t / 0.15f : expf(-(t - 0.15f) * 2));
            }
            v += Ping(t, 0, 1568 * m, 4) * 0.3f;
            break;
        case 5:  // kembang api
            v = Boom(t, 0) * 0.6f;
            for (int k = 0; k < 3; k++) {
                float d = t - k * 0.3f;
                if (d > 0) v += nz * expf(-d * 14) * 0.7f + ((seed & 255) < 6 && d < 0.6f ? nz * 0.8f : 0);
            }
            break;
        case 6:  // pedang: desing lalu dentang
            v = t < 0.18f ? hp * t * 4 : Boom(t, 0.18f) + Ping(t, 0.18f, 523 * m, 3) * 0.3f
                + Ping(t, 0.18f, 1439 * m, 4) * 0.3f + Ping(t, 0.18f, 2891 * m, 6) * 0.2f;
            break;
        case 7:  // es
            v = Boom(t, 0) * 0.5f + crack * 0.6f;
            for (int k = 0; k < 12; k++) v += Ping(t, k * 0.035f, (2100 + (k * 617) % 2400) * m, 11) * 0.11f;
            break;
        case 8: {  // iblis lava: gemuruh, rantai, geraman, cengkeraman, cipratan
            v = lp * 2.2f * (t < 0.4f ? t * 2.5f : (t > 3.6f ? (4.4f - t) / 0.8f : 1)) + Boom(t, 0) * 0.8f;
            for (int k = 0; k < 7; k++) v += (Ping(t, 0.3f + k * 0.13f, 1850.0f + k * 137, 28) + Ping(t, 0.3f + k * 0.13f, 3170, 35)) * 0.16f;
            float d = t - 1.2f;
            if (d > 0 && d < 1.7f) {
                ph += (68 - 18 * d + 7 * sinf(TAU * 6 * d)) / rate;
                float saw = 2 * (ph - floorf(ph)) - 1;
                v += (saw + lp * 3) * sinf(3.14159f * d / 1.7f) * (0.65f + 0.35f * sinf(TAU * 27 * d)) * 0.7f;
            }
            v += Boom(t, 2.45f) * 1.2f + Boom(t, 3.5f) * 1.3f + (t > 3.5f ? nz * expf(-(t - 3.5f) * 7) * 0.5f : 0);
            break;
        }
        case 9: {  // UFO: theremin lalu melesat
            float env = t < 0.3f ? t / 0.3f : 1;
            float f = t < 3.3f ? (520 + 140 * sinf(TAU * 6 * t) + t * 80) * m : (800 + (t - 3.3f) * 4500) * m;
            ph += f / rate;
            v = sinf(TAU * ph) * 0.4f * env * (t > 3.6f ? expf(-(t - 3.6f) * 6) : 1)
                + sinf(TAU * 70 * t) * 0.25f * env * (t < 3.4f) + Boom(t, 3.55f) * 0.9f;
            break;
        }
        case 10: // koin cha-ching
            v = crack * 0.3f + Ping(t, 0, 988 * m, 14) * 0.5f + Ping(t, 0.08f, 1319 * m, 4) * 0.6f
                + Ping(t, 0.08f, 2637 * m, 6) * 0.25f;
            break;
        case 11: // headshot TING
            v = crack * 0.9f + Ping(t, 0, 2093 * m, 5) * 0.55f + Ping(t, 0, 3322 * m, 8) * 0.3f + Boom(t, 0) * 0.5f;
            break;
        case 12: // kaca pecah
            v = hp * expf(-t * 12) * 0.8f + Boom(t, 0) * 0.6f;
            for (int k = 0; k < 18; k++) v += Ping(t, (k * 37 % 29) * 0.012f, (1700 + (k * 911) % 4200) * m, 18) * 0.14f;
            break;
        case 13: // gong
            v = Ping(t, 0, 98 * m, 1.3f) * 0.6f + Ping(t, 0, 151 * m, 1.6f) * 0.4f + Ping(t, 0, 233 * m, 2) * 0.3f
                + Ping(t, 0, 317 * m, 2.6f) * 0.2f + lp * expf(-t * 8) * 2;
            break;
        case 15: // meteor: siulan turun lalu hantaman
            if (t < 0.6f) { ph += (1900 - 2500 * t) / rate; v = sinf(TAU * ph) * 0.3f + lp * 5 * t; }
            v += Boom(t, 0.6f) * 1.5f + (t > 0.6f ? (nz * 0.5f + lp * 4) * expf(-(t - 0.6f) * 4) : 0);
            break;
        case 16: // tornado: angin berputar
            v = (lp * 5 + hp * 0.08f) * (0.6f + 0.4f * sinf(TAU * (2 + t * 2) * t)) * (t < 0.4f ? t * 2.5f : expf(-(t - 0.4f) * 0.9f))
                + Boom(t, 0) * 0.6f;
            break;
        case 17: // palu raksasa: ayunan, hantam, logam
            v = t < 0.45f ? lp * 6 * t : Boom(t, 0.45f) * 1.6f + Ping(t, 0.45f, 180 * m, 5) * 0.5f
                + Ping(t, 0.45f, 467 * m, 7) * 0.35f + Ping(t, 0.45f, 1130 * m, 10) * 0.2f;
            break;
        case 18: // gurita: gelembung dan cipratan
            v = (nz * 0.3f + lp * 3) * expf(-t * 5) + Boom(t, 0) * 0.7f;
            for (int k = 0; k < 16; k++) {
                float d = t - 0.15f - k * 0.13f;
                if (d > 0 && d < 0.1f) v += sinf(TAU * ((180 + (k * 97) % 300) * m * d + 2500 * d * d)) * sinf(31.4159f * d) * 0.35f;
            }
            break;
        case 19: // matrix: bip digital acak
            if ((i % 1800) == 0) hold = (300.0f + (seed >> 8) % 2600) * m;
            ph += hold / rate;
            v = (sinf(TAU * ph) > 0 ? 0.25f : -0.25f) * (t < 1.0f ? 1 : expf(-(t - 1) * 6)) * ((i / 1800) % 4 == 3 ? 0 : 1)
                + Boom(t, 0) * 0.6f;
            break;
        case 20: // kuburan: lonceng kematian
            for (int k = 0; k < 2; k++)
                v += Ping(t, k * 1.0f, 220 * m, 2) * 0.45f + Ping(t, k * 1.0f, 523 * m, 2.5f) * 0.25f
                     + Ping(t, k * 1.0f, 659 * m, 4) * 0.15f;
            v += lp * 1.2f * expf(-t);
            break;
        default: { // arcade 8-bit
            static const float c[6] = { 1, 1.25f, 1.5f, 2, 2.5f, 3 };
            int k = (int)(t / 0.07f);
            if ((i & 7) == 0) { ph += 8 * 440 * m * c[k < 5 ? k : 5] / rate; hold = (ph - floorf(ph)) < 0.5f ? 0.4f : -0.4f; }
            v = hold * (t < 0.42f ? 1 : expf(-(t - 0.42f) * 6));
            break;
        }
        }
        a[i] = v;
    }
    // gema pendek supaya terasa lebih "lebar"
    for (int i = rate / 9; i < n; i++) a[i] += a[i - rate / 9] * 0.22f;

    std::vector<uint8_t> w(44 + n * 2);
    uint32_t u; uint16_t s;
    memcpy(&w[0], "RIFF", 4); u = 36 + n * 2; memcpy(&w[4], &u, 4);
    memcpy(&w[8], "WAVEfmt ", 8); u = 16; memcpy(&w[16], &u, 4);
    s = 1; memcpy(&w[20], &s, 2); memcpy(&w[22], &s, 2);
    u = rate; memcpy(&w[24], &u, 4); u = rate * 2; memcpy(&w[28], &u, 4);
    s = 2; memcpy(&w[32], &s, 2); s = 16; memcpy(&w[34], &s, 2);
    memcpy(&w[36], "data", 4); u = n * 2; memcpy(&w[40], &u, 4);
    for (int i = 0; i < n; i++) {
        float fade = (n - i) < rate / 10 ? (n - i) / (rate / 10.0f) : 1.0f;
        int16_t pcm = (int16_t)(tanhf(a[i] * 1.2f) * fade * 30000.0f * volume / 100.0f);
        memcpy(&w[44 + i * 2], &pcm, 2);
    }
    return w;
}
