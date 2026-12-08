#include "AirliftDSP.h"
#include "AudioSafety.h"
#include <cmath>
#include <algorithm>

namespace airlift
{
    namespace
    {
        constexpr int kUpdate = 8;   // filter coefficients are recalculated every 8 samples
        constexpr double kPi = 3.14159265358979323846;

        inline float clampf (float v, float lo, float hi) { return std::min (hi, std::max (lo, v)); }
        inline float finiteClamp (float v, float lo, float hi, float fallback) { return emsr::isFinite (v) ? clampf (v, lo, hi) : fallback; }

        // log(cosh(x)) without overflow: the antiderivative of tanh, for alias-reduced saturation
        inline double logCosh (double x)
        {
            const double a = std::abs (x);
            return a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453;
        }

        // first-order antiderivative anti-aliasing (ADAA) tanh
        inline float adaaTanh (float x, float& prev)
        {
            const double d = (double) x - (double) prev;
            double y;
            if (std::abs (d) > 1e-5) y = (logCosh (x) - logCosh (prev)) / d;
            else                     y = std::tanh (0.5 * ((double) x + (double) prev));
            prev = x;
            return emsr::isFinite ((float) y) ? (float) y : 0.0f;
        }

        inline double shapeQ (int shape) { return shape <= 0 ? 0.5 : (shape == 1 ? 0.707 : 1.1); }
    }

    // ---------------------------------------------------------------- Biquad (RBJ cookbook)
    void Biquad::setHighShelf (double fs, double f, double gainDb, double q)
    {
        f = std::min (std::max (f, 20.0), 0.45 * fs);
        gainDb = std::min (std::max (gainDb, -30.0), 30.0);
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * kPi * f / fs, cw = std::cos (w), sw = std::sin (w);
        const double alpha = sw / (2.0 * std::max (q, 0.1));
        const double sA = 2.0 * std::sqrt (A) * alpha;
        const double a0 = (A + 1) - (A - 1) * cw + sA;
        b0 =      A * ((A + 1) + (A - 1) * cw + sA) / a0;
        b1 = -2 * A * ((A - 1) + (A + 1) * cw)      / a0;
        b2 =      A * ((A + 1) + (A - 1) * cw - sA) / a0;
        a1 =  2 *     ((A - 1) - (A + 1) * cw)      / a0;
        a2 =          ((A + 1) - (A - 1) * cw - sA) / a0;
    }

    void Biquad::setHighPass (double fs, double f, double q)
    {
        f = std::min (std::max (f, 20.0), 0.45 * fs);
        const double w = 2.0 * kPi * f / fs, cw = std::cos (w), sw = std::sin (w);
        const double alpha = sw / (2.0 * q);
        const double a0 = 1 + alpha;
        b0 = (1 + cw) / 2 / a0;
        b1 = -(1 + cw) / a0;
        b2 = (1 + cw) / 2 / a0;
        a1 = -2 * cw / a0;
        a2 = (1 - alpha) / a0;
    }

    bool Biquad::stateIsFinite() const { return emsr::isFinite (z1) && emsr::isFinite (z2); }

    // ---------------------------------------------------------------- Engine
    void Engine::prepare (double sampleRate, int, int numChannels)
    {
        sr = sampleRate > 0 ? sampleRate : 48000.0;
        latency = (int) std::lround (kMaxLookaheadMs * 0.001 * sr);
        lineLen = latency + 1;
        ch.assign ((size_t) std::max (1, numChannels), Chan{});
        for (auto& c : ch)
        {
            c.wetLine.assign ((size_t) lineLen, 0.0f);
            c.dryLine.assign ((size_t) lineLen, 0.0f);
        }
        reset();
    }

    void Engine::reset()
    {
        for (auto& c : ch)
        {
            c.airDetHp.reset(); c.airShelf.reset(); c.scHp.reset(); c.limShelf.reset();
            c.airMs = 0; c.liftDb = 0; c.grDb = 0; c.satLp = 0; c.satPrev = 0;
            std::fill (c.wetLine.begin(), c.wetLine.end(), 0.0f);
            std::fill (c.dryLine.begin(), c.dryLine.end(), 0.0f);
        }
        writePos = 0; counter = 0; first = true;
        meterAirDb = 0; meterGrDb = 0; meterOutDb = -100;
    }

    void Engine::process (juce::AudioBuffer<float>& buffer, const Settings& in)
    {
        const int nc = std::min (buffer.getNumChannels(), (int) ch.size());
        const int n = buffer.getNumSamples();
        if (nc <= 0 || n <= 0) return;

        // ---- clamp every setting inside the DSP (audio safety) ----
        const float nyq = (float) (0.45 * sr);
        const float liftHz  = finiteClamp (in.liftHz, 1000.0f, std::min (16000.0f, nyq), 8000.0f);
        const float maxLift = finiteClamp (in.maxLiftDb, 0.0f, 18.0f, 12.0f);
        const float attMs   = finiteClamp (in.attackMs, 0.05f, 20.0f, 1.0f);
        const float relMs   = finiteClamp (in.releaseMs, 5.0f, 1000.0f, 60.0f);
        const float laMs    = finiteClamp (in.lookaheadMs, 0.0f, (float) kMaxLookaheadMs, 1.0f);
        const float sat     = finiteClamp (in.saturation, 0.0f, 1.0f, 0.0f);
        const float air     = finiteClamp (in.air, 0.0f, 1.0f, 0.5f);
        const float smooth  = finiteClamp (in.smooth, 0.0f, 1.0f, 0.5f);
        const float mixT    = finiteClamp (in.mix, 0.0f, 1.0f, 1.0f);
        const float outT    = juce::Decibels::decibelsToGain (finiteClamp (in.outDb, -24.0f, 24.0f, 0.0f));
        const double q      = shapeQ (in.shape);
        const bool linked   = in.linked && nc > 1;
        const float limHz   = clampf (liftHz * 0.8f, 2000.0f, std::min (14000.0f, nyq));

        // limiter threshold on the HF peak: SMOOTH 0% = -8 dBFS (barely touches), 100% = -32 dBFS
        const float thrDb = -8.0f - 24.0f * smooth;
        constexpr float knee = 6.0f;   // soft knee, so gentle settings ease in
        const float liftCeil = air * maxLift;

        // time constants
        const double airAtt = std::exp (-1.0 / (0.010 * sr)), airRel = std::exp (-1.0 / (0.120 * sr));
        const float  liftStep = (float) (1.0 - std::exp (-(double) kUpdate / (0.030 * sr)));
        const float  grAtt = (float) std::exp (-1.0 / (attMs * 0.001 * sr));
        const float  grRel = (float) std::exp (-1.0 / (relMs * 0.001 * sr));
        const float  smoothCoef = (float) std::exp (-1.0 / (0.02 * sr));
        const float  satLpCoef = (float) std::exp (-2.0 * kPi * liftHz / sr);
        const float  drive = 1.0f + 6.0f * sat;

        const int scDelay = juce::jlimit (0, latency, latency - (int) std::lround (laMs * 0.001 * sr));

        if (first)
        {
            smMix = mixT; smOut = outT;
            for (auto& c : ch)
            {
                c.airDetHp.setHighPass (sr, liftHz, 0.707);
                c.scHp.setHighPass (sr, limHz, 0.707);
            }
            first = false;
        }
        for (int c = 0; c < nc; ++c)
        {
            ch[(size_t) c].airDetHp.setHighPass (sr, liftHz, 0.707);
            ch[(size_t) c].scHp.setHighPass (sr, limHz, 0.707);
        }

        float blockLift = 0, blockGr = 0, blockPeak = 0;
        float pk[2] = { 0, 0 };
        float* const* data = buffer.getArrayOfWritePointers();

        for (int i = 0; i < n; ++i)
        {
            // ---- 1. lift detector (HF level, before any processing) ----
            for (int c = 0; c < nc; ++c)
            {
                auto& C = ch[(size_t) c];
                const float d = C.airDetHp.process (data[c][i]);
                const double e = (double) d * d;
                const double k = e > C.airMs ? airAtt : airRel;
                C.airMs = e + k * (C.airMs - e);
            }

            // ---- 2. every 8 samples: new lift and limiter shelf settings ----
            if (counter == 0)
            {
                double linkedMs = 0; float linkedGr = 0;
                for (int c = 0; c < nc; ++c) { linkedMs = std::max (linkedMs, ch[(size_t) c].airMs); linkedGr = std::max (linkedGr, ch[(size_t) c].grDb); }

                for (int c = 0; c < nc; ++c)
                {
                    auto& C = ch[(size_t) c];
                    const double ms = linked ? linkedMs : C.airMs;
                    const float levelDb = (float) (10.0 * std::log10 (ms + 1e-14));
                    // Dolby A-style curve: full lift on quiet HF (below -42 dBFS), none above -12 dBFS
                    const float quietness = clampf ((-12.0f - levelDb) / 30.0f, 0.0f, 1.0f);
                    // fade the lift out near the noise floor so hiss isn't pumped up (-75 .. -90 dBFS)
                    const float aboveNoise = clampf ((levelDb + 90.0f) / 15.0f, 0.0f, 1.0f);
                    const float target = liftCeil * quietness * aboveNoise;
                    C.liftDb += (target - C.liftDb) * liftStep;
                    C.liftDb = finiteClamp (C.liftDb, 0.0f, 18.0f, 0.0f);
                    C.airShelf.setHighShelf (sr, liftHz, C.liftDb, q);
                    C.limShelf.setHighShelf (sr, limHz, -(linked ? linkedGr : C.grDb), q);
                    blockLift = std::max (blockLift, C.liftDb);
                }
            }

            // ---- 3. lift, HF saturation, delay line; read the delayed audio and the lookahead sidechain ----
            float audio[2] = { 0, 0 };
            for (int c = 0; c < nc && c < 2; ++c)
            {
                auto& C = ch[(size_t) c];
                const float x = data[c][i];
                float y = C.airShelf.process (x);

                if (sat > 0.0f)
                {
                    C.satLp = y + satLpCoef * (C.satLp - y);
                    const float hi = y - C.satLp;
                    const float shaped = adaaTanh (hi * drive, C.satPrev) / drive;
                    y = C.satLp + hi + sat * (shaped - hi);
                }

                C.wetLine[(size_t) writePos] = y;
                C.dryLine[(size_t) writePos] = x;
                int ra = writePos - latency;  if (ra < 0) ra += lineLen;
                int rs = writePos - scDelay;  if (rs < 0) rs += lineLen;
                audio[c] = C.wetLine[(size_t) ra];
                pk[c] = std::abs (C.scHp.process (C.wetLine[(size_t) rs]));
            }

            if (linked) pk[0] = pk[1] = std::max (pk[0], pk[1]);

            // ---- 4. limiter gain reduction, applied as a dynamic high-shelf cut ----
            smMix = mixT + smoothCoef * (smMix - mixT);
            smOut = outT + smoothCoef * (smOut - outT);
            for (int c = 0; c < nc && c < 2; ++c)
            {
                auto& C = ch[(size_t) c];
                const float x = emsr::gainToDb (pk[c]) - thrDb;
                const float over = clampf (x <= -knee * 0.5f ? 0.0f : (x >= knee * 0.5f ? x : (x + knee * 0.5f) * (x + knee * 0.5f) / (2.0f * knee)), 0.0f, 18.0f);
                const float k = over > C.grDb ? grAtt : grRel;
                C.grDb = over + k * (C.grDb - over);
                blockGr = std::max (blockGr, C.grDb);

                const float limited = C.limShelf.process (audio[c]);
                int rd = writePos - latency; if (rd < 0) rd += lineLen;
                const float dry = C.dryLine[(size_t) rd];

                const float out = in.listen ? (audio[c] - limited)
                                            : (dry * (1.0f - smMix) + limited * smMix) * smOut;
                data[c][i] = out;
                blockPeak = std::max (blockPeak, std::abs (out));
            }

            if (++writePos >= lineLen) writePos = 0;
            if (++counter >= kUpdate) counter = 0;
        }

        // ---- self-healing: any non-finite filter state is reset ----
        for (auto& C : ch)
        {
            if (! (C.airDetHp.stateIsFinite() && C.airShelf.stateIsFinite() && C.scHp.stateIsFinite() && C.limShelf.stateIsFinite())
                || ! emsr::isFinite (C.airMs) || ! emsr::isFinite (C.liftDb) || ! emsr::isFinite (C.grDb)
                || ! emsr::isFinite (C.satLp) || ! emsr::isFinite (C.satPrev))
            {
                C.airDetHp.reset(); C.airShelf.reset(); C.scHp.reset(); C.limShelf.reset();
                C.airMs = 0; C.liftDb = 0; C.grDb = 0; C.satLp = 0; C.satPrev = 0;
                std::fill (C.wetLine.begin(), C.wetLine.end(), 0.0f);
            }
        }

        meterAirDb = blockLift * smMix;
        meterGrDb = blockGr;
        meterOutDb = emsr::gainToDb (blockPeak, -100.0f);
    }
}
