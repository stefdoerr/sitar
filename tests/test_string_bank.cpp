/*
 * Regression test: StringBank runs four strings at once and must sound like
 * CombFilter + VowelSweep run one string at a time.
 *
 * Three strings (so one lane idles) at uneven pitches, loaded and stored in
 * blocks of uneven length, against the scalar classes fed the same input.
 *
 * Build: see `make test`.
 */
#include "StringBank.hpp"

#include <cmath>
#include <cstdio>

int main()
{
    const float freqs[3] = { 146.83f, 441.7f, 4186.01f };
    const float pan[3]   = { 1.0f, 1.0f, 1.0f };
    const float depth    = 0.78f;

    sitar::VowelSweep::Rates rates;
    rates.set(48000.0f);
    CombFilter        combs[2][3];
    sitar::VowelSweep sweeps[2][3];
    CombFilter*        c[3];
    sitar::VowelSweep* w[3];
    for (int i = 0; i < 3; ++i)
    {
        for (int k = 0; k < 2; ++k)
        {
            combs[k][i].setSampleRate(48000.0, 1746);
            combs[k][i].setFrequency(freqs[i]);
            combs[k][i].setFeedback(0.99f);
            combs[k][i].setDamping(0.99f);
        }
        c[i] = &combs[1][i];
        w[i] = &sweeps[1][i];
    }

    uint32_t seed = 1, t = 0;
    double signal = 0.0, error = 0.0;
    for (int b = 0; b < 600; ++b)
    {
        const int n = 1 + (b * 37) % 131;
        sitar::StringQuad quad;
        quad.load(c, w, pan, pan, 3);
        for (int f = 0; f < n; ++f, ++t)
        {
            seed = seed * 1664525u + 1013904223u;
            const float x = (t % 9600 < 400) ? static_cast<int32_t>(seed) / 2147483648.0f : 0.0f;
            const sitar::vfloat v = quad.comb(sitar::vset(x));
            const sitar::vfloat heard = quad.sweep(v, depth, 1.0f / (1.0f + 0.46f * depth), rates, t % 16 == 0);
            for (int i = 0; i < 3; ++i)
            {
                const float want = sweeps[0][i].process(combs[0][i].process(x), depth, rates);
                signal += want * want;
                error  += (want - heard[i]) * (want - heard[i]);
            }
            if (v[3] != 0.0f || heard[3] != 0.0f) { std::printf("FAIL: the idle lane makes sound\n"); return 1; }
        }
        quad.store(c, w);
    }

    const double db = 10.0 * std::log10(signal / (error + 1e-30));
    if (!(signal > 1.0) || !(db > 60.0)) { std::printf("FAIL: only %.1f dB below the strings\n", db); return 1; }
    std::printf("ok: four at once sounds like one at a time (difference %.0f dB down)\n", db);
    return 0;
}
