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

    void Biquad::setLowPass (double fs, double f, double q)
    {
        f = std::min (std::max (f, 20.0), 0.45 * fs);
        const double w = 2.0 * kPi * f / fs, cw = std::cos (w), sw = std::sin (w);
        const double alpha = sw / (2.0 * q);
        const double a0 = 1 + alpha;
        b0 = (1 - cw) / 2 / a0;
        b1 = (1 - cw) / a0;
        b2 = (1 - cw) / 2 / a0;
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
            c.bodyInHp.reset(); c.bodyInLp.reset(); c.bodyScHp.reset(); c.bodyScLp.reset();
            c.bodyInLp2.reset(); c.bodyScLp2.reset(); c.scHp2.reset(); c.hfScMs = 0;
            c.bodyInMs = 0; c.bodyScMs = 0; c.hfDisp = -100.0f;
            std::fill (c.wetLine.begin(), c.wetLine.end(), 0.0f);
            std::fill (c.dryLine.begin(), c.dryLine.end(), 0.0f);
        }
        writePos = 0; counter = 0; first = true;
        meterAirDb = 0; meterGrDb = 0; meterOutDb = -100; meterTrigDb = -100; meterThrDb = 0;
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
        // the limiter listens where harshness lives (sibilance, hats, pick attack): never below 4.5 kHz
        const float limHz   = clampf (std::max (liftHz * 0.8f, 4500.0f), 2000.0f, std::min (14000.0f, nyq));

        const bool brightness = in.trigger == 0;
        // limiter threshold, set by SMOOTH:
        //  Brightness: fast HF level over the body's level, 0% = +6 dB .. 100% = -18 dB (typical balanced material sits near -18)
        //  Level:      HF peak in dBFS,               0% = -8 dBFS              .. 100% = -32 dBFS
        const float thrDb = brightness ? 6.0f - 24.0f * smooth : -8.0f - 24.0f * smooth;
        // the body band: mids and lows, below the treble being judged
        const float bodyHz = clampf (std::min (liftHz, limHz) * 0.4f, 400.0f, 2500.0f);
        const double hfAtt = std::exp (-1.0 / (0.0005 * sr)), hfRel = std::exp (-1.0 / (0.020 * sr));
        const double bodyAtt = std::exp (-1.0 / (0.005 * sr)), bodyRel = std::exp (-1.0 / (0.080 * sr));
        const float dispFall = (float) (60.0 / sr);   // trigger meter falls at 60 dB/s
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
            auto& C = ch[(size_t) c];
            C.scHp.setHighPass (sr, limHz, 0.541);  C.scHp2.setHighPass (sr, limHz, 1.307);
            C.bodyInLp2.setLowPass (sr, bodyHz, 1.307);  C.bodyScLp2.setLowPass (sr, bodyHz, 1.307);
            C.bodyInHp.setHighPass (sr, 100.0, 0.707);  C.bodyScHp.setHighPass (sr, 100.0, 0.707);
            C.bodyInLp.setLowPass (sr, bodyHz, 0.541);  C.bodyScLp.setLowPass (sr, bodyHz, 0.541);
        }
        float blockTrig = -100.0f;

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
                const float b = C.bodyInLp2.process (C.bodyInLp.process (C.bodyInHp.process (data[c][i])));
                const double eb = (double) b * b;
                C.bodyInMs = eb + (eb > C.bodyInMs ? airAtt : airRel) * (C.bodyInMs - eb);
            }

            // ---- 2. every 8 samples: new lift and limiter shelf settings ----
            if (counter == 0)
            {
                double linkedMs = 0, linkedBody = 0; float linkedGr = 0;
                for (int c = 0; c < nc; ++c)
                {
                    linkedMs = std::max (linkedMs, ch[(size_t) c].airMs);
                    linkedBody = std::max (linkedBody, ch[(size_t) c].bodyInMs);
                    linkedGr = std::max (linkedGr, ch[(size_t) c].grDb);
                }

                for (int c = 0; c < nc; ++c)
                {
                    auto& C = ch[(size_t) c];
                    const double ms = linked ? linkedMs : C.airMs;
                    const float levelDb = (float) (10.0 * std::log10 (ms + 1e-14));
                    float quietness;
                    if (brightness)
                    {
                        // full lift when the top end is 24 dB or more under the body (dull), none at 4 dB under (already bright)
                        const double bms = linked ? linkedBody : C.bodyInMs;
                        const float bodyDb = std::max (-60.0f, (float) (10.0 * std::log10 (bms + 1e-14)));
                        quietness = clampf ((-4.0f - (levelDb - bodyDb)) / 20.0f, 0.0f, 1.0f);
                    }
                    else
                    {
                        // Dolby A-style curve: full lift on quiet HF (below -42 dBFS), none above -12 dBFS
                        quietness = clampf ((-12.0f - levelDb) / 30.0f, 0.0f, 1.0f);
                    }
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
            double body[2] = { 0, 0 }, hfRms[2] = { 0, 0 };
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
                const float scIn = C.wetLine[(size_t) rs];
                const float h = C.scHp2.process (C.scHp.process (scIn));
                pk[c] = std::abs (h);
                const double eh = (double) h * h;
                C.hfScMs = eh + (eh > C.hfScMs ? hfAtt : hfRel) * (C.hfScMs - eh);
                hfRms[c] = C.hfScMs;
                const float b = C.bodyScLp2.process (C.bodyScLp.process (C.bodyScHp.process (scIn)));
                const double eb = (double) b * b;
                C.bodyScMs = eb + (eb > C.bodyScMs ? bodyAtt : bodyRel) * (C.bodyScMs - eb);
                body[c] = C.bodyScMs;
            }

            if (linked) { pk[0] = pk[1] = std::max (pk[0], pk[1]); body[0] = body[1] = std::max (body[0], body[1]); hfRms[0] = hfRms[1] = std::max (hfRms[0], hfRms[1]); }

            // ---- 4. limiter gain reduction, applied as a dynamic high-shelf cut ----
            smMix = mixT + smoothCoef * (smMix - mixT);
            smOut = outT + smoothCoef * (smOut - outT);
            for (int c = 0; c < nc && c < 2; ++c)
            {
                auto& C = ch[(size_t) c];
                const float pkDb = emsr::gainToDb (pk[c], -100.0f);
                // brightness: HF peak relative to the body (body floored at -60 dBFS so silence can't read as "bright")
                const float bodyDb = std::max (-60.0f, (float) (10.0 * std::log10 (body[c] + 1e-14)));
                const float hfDb = (float) (10.0 * std::log10 (hfRms[c] + 1e-14));
                const float trig = pkDb < -70.0f ? -100.0f : (brightness ? hfDb - bodyDb : pkDb);
                C.hfDisp = std::max (trig, std::max (-100.0f, C.hfDisp - dispFall));
                blockTrig = std::max (blockTrig, C.hfDisp);
                const float x = trig - thrDb;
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
                || ! emsr::isFinite (C.satLp) || ! emsr::isFinite (C.satPrev)
                || ! emsr::isFinite (C.bodyInMs) || ! emsr::isFinite (C.bodyScMs) || ! emsr::isFinite (C.hfScMs) || ! (C.bodyInLp2.stateIsFinite() && C.bodyScLp2.stateIsFinite() && C.scHp2.stateIsFinite()) || ! emsr::isFinite (C.hfDisp)
                || ! (C.bodyInHp.stateIsFinite() && C.bodyInLp.stateIsFinite() && C.bodyScHp.stateIsFinite() && C.bodyScLp.stateIsFinite()))
            {
                C.airDetHp.reset(); C.airShelf.reset(); C.scHp.reset(); C.limShelf.reset();
                C.airMs = 0; C.liftDb = 0; C.grDb = 0; C.satLp = 0; C.satPrev = 0;
                C.bodyInHp.reset(); C.bodyInLp.reset(); C.bodyScHp.reset(); C.bodyScLp.reset();
                C.bodyInLp2.reset(); C.bodyScLp2.reset(); C.scHp2.reset(); C.hfScMs = 0;
                C.bodyInMs = 0; C.bodyScMs = 0; C.hfDisp = -100.0f;
                std::fill (C.wetLine.begin(), C.wetLine.end(), 0.0f);
            }
        }

        meterAirDb = blockLift * smMix;
        meterGrDb = blockGr;
        meterOutDb = emsr::gainToDb (blockPeak, -100.0f);
        meterTrigDb = blockTrig;
        meterThrDb = thrDb;
    }
}
