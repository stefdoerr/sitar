/*
 * Sitar — the ringing strings, four at a time.
 *
 * Same sums as CombFilter::process() followed by VowelSweep::process(), but
 * on GCC vector types, one lane per string (NEON / SSE; the compiler splits
 * them where there is no SIMD). Strings only meet through the bridge, one
 * sample late, so within a sample they are independent.
 *
 * State lives in the CombFilter / VowelSweep objects; load() copies it in at
 * the start of a block and store() writes it back.
 */
#ifndef SITAR_STRING_BANK_HPP_INCLUDED
#define SITAR_STRING_BANK_HPP_INCLUDED

#include "CombFilter.hpp"
#include "VowelSweep.hpp"

namespace sitar {

typedef float   vfloat __attribute__((vector_size(16)));

static inline vfloat vset(const float x) { const vfloat v = { x, x, x, x }; return v; }

class StringQuad
{
public:
    // n strings (1..4); the other lanes stay silent.
    void load(CombFilter* const* combs, VowelSweep* const* sweeps, const float* panL, const float* panR, const int n)
    {
        fN = n;
        for (int i = 0; i < 4; ++i)
        {
            fPanL[i] = fPanR[i] = fLast[i] = fDamp[i] = fFb[i] = fFrac[i] = 0.0f;
            fEnv[i] = fPeak[i] = fIc1[i] = fIc2[i] = fA2[i] = fA3[i] = 0.0f;
            fA1[i] = 1.0f;
            fUsed[i] = 0.0f;
            fBuf[i] = fIdle; fSize[i] = 2; fW[i] = 0; fR[i] = 1;
            if (i >= n) continue;

            const CombFilter& c = *combs[i];
            const VowelSweep& w = *sweeps[i];
            fUsed[i] = 1.0f;
            fPanL[i] = panL[i]; fPanR[i] = panR[i];
            fLast[i] = c.fLastOut; fDamp[i] = c.fDamping; fFb[i] = c.fFeedback;
            // The delay is whole + part samples: read between w - whole and the one before it.
            const uint32_t whole = static_cast<uint32_t>(c.fDelaySamples);
            fFrac[i] = c.fDelaySamples - static_cast<float>(whole);
            fBuf[i] = c.fBuffer; fSize[i] = c.fBufferSize; fW[i] = c.fWritePos;
            fR[i] = (c.fWritePos + c.fBufferSize - whole) % c.fBufferSize;
            fEnv[i] = w.fEnv; fPeak[i] = w.fPeak; fIc1[i] = w.fIc1; fIc2[i] = w.fIc2;
            fA1[i] = w.fA1; fA2[i] = w.fA2; fA3[i] = w.fA3;
        }
        for (int i = 0; i < 4; ++i)
            fOld[i] = fBuf[i][fR[i] == 0 ? fSize[i] - 1 : fR[i] - 1];
    }

    void store(CombFilter* const* combs, VowelSweep* const* sweeps) const
    {
        for (int i = 0; i < fN; ++i)
        {
            CombFilter& c = *combs[i];
            VowelSweep& w = *sweeps[i];
            c.fLastOut = fLast[i]; c.fWritePos = fW[i];
            w.fEnv = fEnv[i]; w.fPeak = fPeak[i]; w.fIc1 = fIc1[i]; w.fIc2 = fIc2[i];
            w.fA1 = fA1[i]; w.fA2 = fA2[i]; w.fA3 = fA3[i];
            w.fCount = 0;
        }
    }

    // CombFilter::process
    inline vfloat comb(const vfloat input)
    {
        const vfloat now = { fBuf[0][fR[0]], fBuf[1][fR[1]], fBuf[2][fR[2]], fBuf[3][fR[3]] };
        const vfloat delayed = now + fFrac * (fOld - now);
        fOld = now;
        fLast = fLast + fDamp * (delayed - fLast);
        const vfloat out = input * fUsed + tanh54(fLast * fFb);
        for (int i = 0; i < 4; ++i)
        {
            fBuf[i][fW[i]] = out[i];
            if (++fW[i] == fSize[i]) fW[i] = 0;
            if (++fR[i] == fSize[i]) fR[i] = 0;
        }
        return delayed;
    }

    // VowelSweep: retune the band-pass
    void retune(const VowelSweep::Rates& r)
    {
        for (int i = 0; i < fN; ++i)
        {
            const float g = r.coefficient(fPeak[i] > 1e-6f ? fEnv[i] / fPeak[i] : 0.0f);
            const float a1 = 1.0f / (1.0f + g * (g + VowelSweep::kK));
            fA1[i] = a1; fA2[i] = g * a1; fA3[i] = g * g * a1;
        }
    }

    // VowelSweep::process; trim = 1 / (1 + kTrim * depth), tune every 16 samples
    inline vfloat sweep(const vfloat x, const float depth, const float trim, const VowelSweep::Rates& r, const bool tune)
    {
        const vfloat ax = x < vset(0.0f) ? -x : x;
        const vfloat er = fEnv * vset(r.envRel);
        fEnv = ax > fEnv ? ax : er;
        const vfloat pr = fPeak * vset(r.peakRel);
        fPeak = fEnv > fPeak ? fEnv : pr;
        if (tune) retune(r);

        const vfloat t0 = vset(3.0f) * x, three = vset(3.0f);
        const vfloat t1 = t0 > three ? three : t0;
        const vfloat t = t1 < -three ? -three : t1;     // the curve is exactly +-1 there
        const vfloat t2 = t * t;
        const vfloat sat = t * (vset(9.0f) + t2 * vset(1.0f / 3.0f)) / (vset(27.0f) + vset(9.0f) * t2);
        const vfloat v3 = sat - fIc2;
        const vfloat v1 = fA1 * fIc1 + fA2 * v3;
        const vfloat v2 = fIc2 + fA2 * fIc1 + fA3 * v3;
        fIc1 = v1 + v1 - fIc1;
        fIc2 = v2 + v2 - fIc2;
        return (x + vset(depth) * (vset(2.0f * VowelSweep::kK) * v1 + vset(0.5f) * (sat - x))) * vset(trim);
    }

    vfloat fPanL, fPanR;

    static inline float sum(const vfloat v) { return (v[0] + v[1]) + (v[2] + v[3]); }

    // CombFilter::fastTanh
    static inline vfloat tanh54(const vfloat in)
    {
        const vfloat three = vset(3.0f);
        const vfloat a = in > three ? three : in;
        const vfloat x = a < -three ? -three : a;
        const vfloat x2 = x * x;
        return x * (vset(945.0f) + x2 * (vset(105.0f) + x2))
                 / (vset(945.0f) + x2 * (vset(420.0f) + vset(15.0f) * x2));
    }

private:
    vfloat fLast, fDamp, fFb, fFrac, fOld, fUsed;
    vfloat fEnv, fPeak, fIc1, fIc2, fA1, fA2, fA3;
    float*   fBuf[4];
    uint32_t fSize[4], fW[4], fR[4];
    float    fIdle[2] = { 0.0f, 0.0f };
    int      fN = 0;
};

} // namespace sitar

#endif // SITAR_STRING_BANK_HPP_INCLUDED
