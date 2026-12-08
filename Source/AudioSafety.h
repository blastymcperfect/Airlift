#pragma once
// Emersonar audio safety: no NaN or Inf ever reaches the host.
// Shared by every Emersonar plug-in; keep the copies identical (Emersonar build standard).
//
// The finite checks look at the float's bits, so they still work if the compiler is ever
// told to assume NaN can't happen (-ffast-math, /fp:fast), which deletes std::isfinite checks.

#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace emsr
{
    inline bool isFinite (float x) noexcept
    {
        std::uint32_t u; std::memcpy (&u, &x, sizeof u);
        return (u & 0x7f800000u) != 0x7f800000u;
    }

    inline bool isFinite (double x) noexcept
    {
        std::uint64_t u; std::memcpy (&u, &x, sizeof u);
        return (u & 0x7ff0000000000000ull) != 0x7ff0000000000000ull;
    }

    template <typename T> inline T finiteOr (T x, T fallback = T (0)) noexcept { return isFinite (x) ? x : fallback; }

    // Division that can't blow up: tiny or non-finite denominators give `fallback`.
    template <typename T>
    inline T safeDiv (T num, T den, T fallback = T (0), T eps = T (1e-12)) noexcept
    {
        if (! isFinite (den) || std::abs (den) < eps) return fallback;
        const T r = num / den;
        return isFinite (r) ? r : fallback;
    }

    inline float gainToDb (float g, float floorDb = -240.0f) noexcept
    {
        const float a = std::abs (g);
        if (! isFinite (a) || a < 1e-12f) return floorDb;
        return std::max (floorDb, 20.0f * std::log10 (a));
    }

    inline float safeSqrt (float x) noexcept { return isFinite (x) && x > 0.0f ? std::sqrt (x) : 0.0f; }
    inline double safeSqrt (double x) noexcept { return isFinite (x) && x > 0.0 ? std::sqrt (x) : 0.0; }

    // Replace every non-finite sample with 0 and clip to +/-limit. Returns how many samples were bad
    // (NaN/Inf, not clipped ones), so the caller can reset its DSP state when it's non-zero.
    inline int sanitize (float* const* chans, int numChans, int numSamples, float limit = 4.0f) noexcept
    {
        int bad = 0;
        for (int c = 0; c < numChans; ++c)
        {
            float* d = chans[c];
            if (d == nullptr) continue;
            for (int i = 0; i < numSamples; ++i)
            {
                const float v = d[i];
                if (! isFinite (v)) { d[i] = 0.0f; ++bad; }
                else if (v >  limit) d[i] =  limit;
                else if (v < -limit) d[i] = -limit;
            }
        }
        return bad;
    }

    inline int sanitize (juce::AudioBuffer<float>& b, float limit = 4.0f) noexcept
    {
        return sanitize (b.getArrayOfWritePointers(), b.getNumChannels(), b.getNumSamples(), limit);
    }

    // Input side: zero non-finite samples a host or upstream plug-in sends us (no clipping: loud input is legal).
    inline int sanitizeInput (juce::AudioBuffer<float>& b) noexcept
    {
        return sanitize (b.getArrayOfWritePointers(), b.getNumChannels(), b.getNumSamples(), 3.0e38f);
    }

    template <typename It>
    inline bool allFinite (It first, It last) noexcept
    {
        for (; first != last; ++first) if (! isFinite (*first)) return false;
        return true;
    }

    // Wraps processBlock: input cleaned first, output cleaned and clipped last, and if anything
    // non-finite came out, `onBad` runs so the plug-in can reset its filters/feedback (self-healing).
    template <typename OnBad>
    struct BlockGuard
    {
        BlockGuard (juce::AudioBuffer<float>& buffer, OnBad onBadOutput, float outLimit = 4.0f) noexcept
            : buf (buffer), limit (outLimit), onBad (std::move (onBadOutput))
        {
            sanitizeInput (buf);
        }

        ~BlockGuard()
        {
            if (sanitize (buf, limit) > 0) onBad();
        }

        juce::AudioBuffer<float>& buf;
        float limit;
        OnBad onBad;

        JUCE_DECLARE_NON_COPYABLE (BlockGuard)
    };
}
