#include "AirliftDSP.h"
#include "AudioSafety.h"
#include <cmath>
#include <algorithm>

namespace airlift
{
    namespace
    {
        constexpr int kUpdate = 16;   // filter coefficients are recalculated every 16 (oversampled) samples
        constexpr double kPi = 3.14159265358979323846;

        inline float clampf (float v, float lo, float hi) { return std::min (hi, std::max (lo, v)); }
        inline float fin (float v, float lo, float hi, float fallback) { return emsr::isFinite (v) ? clampf (v, lo, hi) : fallback; }
        inline float dbOfMs (double ms) { return (float) (10.0 * std::log10 (ms + 1e-14)); }

        // ---- waveshapers with their antiderivatives, for first-order antiderivative anti-aliasing (ADAA).
        // ADAA works on top of the oversampling: together they keep the new harmonics from folding back down.
        inline double logCosh (double x) { const double a = std::abs (x); return a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453; }

        // Tape: symmetric soft saturation (odd harmonics)
        inline double sTape (double u) { return std::tanh (u); }
        inline double fTape (double u) { return logCosh (u); }
        // Tube: biased, asymmetric (even and odd harmonics)
        constexpr double kTubeBias = 0.35;
        inline double sTube (double u) { return std::tanh (u + kTubeBias) - std::tanh (kTubeBias); }
        inline double fTube (double u) { return logCosh (u + kTubeBias) - u * std::tanh (kTubeBias); }
        // Exciter: soft full-wave rectifier (octave-up even harmonics, the classic "exciter" content)
        constexpr double kExcC = 0.05;
        inline double sExc (double u) { return std::sqrt (u * u + kExcC) - std::sqrt (kExcC); }
        inline double fExc (double u) { const double r = std::sqrt (u * u + kExcC); return 0.5 * (u * r + kExcC * std::asinh (u / std::sqrt (kExcC))) - std::sqrt (kExcC) * u; }

        template <typename S, typename F>
        inline float adaa (float x, float& prev, S s, F f)
        {
            const double d = (double) x - (double) prev;
            const double y = std::abs (d) > 1.0e-5 ? (f (x) - f (prev)) / d : s (0.5 * ((double) x + (double) prev));
            prev = x;
            return emsr::isFinite ((float) y) ? (float) y : 0.0f;
        }

        inline double shapeQ (int shape) { return shape <= 0 ? 0.5 : (shape == 1 ? 0.707 : 1.1); }
    }

    // ---------------------------------------------------------------- Biquad (RBJ cookbook)
    static inline double clampF (double fs, double f) { return std::min (std::max (f, 20.0), 0.45 * fs); }

    void Biquad::setHighShelf (double fs, double f, double gainDb, double q)
    {
        f = clampF (fs, f); gainDb = std::min (std::max (gainDb, -30.0), 30.0);
        const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * kPi * f / fs, cw = std::cos (w), sw = std::sin (w);
        const double alpha = sw / (2.0 * std::max (q, 0.1)), sA = 2.0 * std::sqrt (A) * alpha;
        const double a0 = (A + 1) - (A - 1) * cw + sA;
        b0 =      A * ((A + 1) + (A - 1) * cw + sA) / a0;
        b1 = -2 * A * ((A - 1) + (A + 1) * cw)      / a0;
        b2 =      A * ((A + 1) + (A - 1) * cw - sA) / a0;
        a1 =  2 *     ((A - 1) - (A + 1) * cw)      / a0;
        a2 =          ((A + 1) - (A - 1) * cw - sA) / a0;
    }

    void Biquad::setPeak (double fs, double f, double gainDb, double q)
    {
        f = clampF (fs, f); gainDb = std::min (std::max (gainDb, -30.0), 30.0);
        const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * kPi * f / fs, cw = std::cos (w), sw = std::sin (w);
        const double alpha = sw / (2.0 * std::max (q, 0.1)), a0 = 1 + alpha / A;
        b0 = (1 + alpha * A) / a0; b1 = -2 * cw / a0; b2 = (1 - alpha * A) / a0;
        a1 = -2 * cw / a0; a2 = (1 - alpha / A) / a0;
    }

    void Biquad::setHighPass (double fs, double f, double q)
    {
        f = clampF (fs, f);
        const double w = 2.0 * kPi * f / fs, cw = std::cos (w), alpha = std::sin (w) / (2.0 * q), a0 = 1 + alpha;
        b0 = (1 + cw) / 2 / a0; b1 = -(1 + cw) / a0; b2 = (1 + cw) / 2 / a0; a1 = -2 * cw / a0; a2 = (1 - alpha) / a0;
    }

    void Biquad::setLowPass (double fs, double f, double q)
    {
        f = clampF (fs, f);
        const double w = 2.0 * kPi * f / fs, cw = std::cos (w), alpha = std::sin (w) / (2.0 * q), a0 = 1 + alpha;
        b0 = (1 - cw) / 2 / a0; b1 = (1 - cw) / a0; b2 = (1 - cw) / 2 / a0; a1 = -2 * cw / a0; a2 = (1 - alpha) / a0;
    }

    void Biquad::setBandPass (double fs, double f, double q)
    {
        f = clampF (fs, f);
        const double w = 2.0 * kPi * f / fs, cw = std::cos (w), alpha = std::sin (w) / (2.0 * q), a0 = 1 + alpha;
        b0 = alpha / a0; b1 = 0; b2 = -alpha / a0; a1 = -2 * cw / a0; a2 = (1 - alpha) / a0;
    }

    bool Biquad::stateIsFinite() const { return emsr::isFinite (z1) && emsr::isFinite (z2); }

    // ---------------------------------------------------------------- Engine
    void Engine::prepare (double sampleRate, int maxBlock, int numChannels)
    {
        sr = sampleRate > 0 ? sampleRate : 192000.0;
        for (auto* v : { &tapDry, &tapMid, &tapOut }) v->assign ((size_t) std::max (1, maxBlock) + 1, 0.0f);
        tapCount = 0; tapPhase = 0;
        latency = (int) std::lround (kLookaheadMs * 0.001 * sr);
        lineLen = latency + 1;
        ch.assign ((size_t) std::max (1, numChannels), Chan{});
        for (auto& c : ch) { c.wetLine.assign ((size_t) lineLen, 0.0f); c.dryLine.assign ((size_t) lineLen, 0.0f); }
        reset();
    }

    void Engine::reset()
    {
        for (auto& c : ch)
        {
            auto wl = std::move (c.wetLine), dl = std::move (c.dryLine);
            c = Chan{};
            c.wetLine = std::move (wl); c.dryLine = std::move (dl);
            std::fill (c.wetLine.begin(), c.wetLine.end(), 0.0f);
            std::fill (c.dryLine.begin(), c.dryLine.end(), 0.0f);
        }
        writePos = 0; counter = 0; first = true;
        gTape = gTube = gExc = 0;
        meterAirDb = 0; meterSmoothDb = 0; meterOutDb = -100; meterTrigDb = -100; meterThrDb = 0;
    }

    void Engine::process (juce::AudioBuffer<float>& buffer, const Settings& in)
    {
        const int nc = std::min (std::min (buffer.getNumChannels(), (int) ch.size()), 2);
        const int n = buffer.getNumSamples();
        if (nc <= 0 || n <= 0) return;
        tapCount = 0;
        const int tapFactor = std::max (1, (int) std::lround (sr / std::max (8000.0, in.baseRate)));
        const int tapCap = (int) tapDry.size();

        // ---- every setting clamped inside the DSP (audio safety) ----
        const float audibleTop = (float) std::min (0.45 * in.baseRate, 0.45 * sr);
        const float liftHz   = fin (in.liftHz, 1000.0f, std::min (16000.0f, audibleTop), 8000.0f);
        const float maxLift  = fin (in.maxLiftDb, 0.0f, 18.0f, 10.0f);
        const float air      = fin (in.air, 0.0f, 1.0f, 0.0f);
        const float effLift  = air * fin (in.lift, 0.0f, 1.0f, 1.0f);
        const float tTape    = air * fin (in.tape, 0.0f, 1.0f, 0.0f);
        const float tTube    = air * fin (in.tube, 0.0f, 1.0f, 0.0f);
        const float tExc     = air * fin (in.exciter, 0.0f, 1.0f, 0.0f);
        const float width    = fin (in.width, 0.0f, 2.0f, 1.0f);
        const float smooth   = fin (in.smooth, 0.0f, 1.0f, 0.4f);
        const float effLimit = smooth * fin (in.limit, 0.0f, 1.0f, 0.6f);
        const float effTapeS = smooth * fin (in.smTape, 0.0f, 1.0f, 0.6f);
        const float effCalm  = smooth * fin (in.calm, 0.0f, 1.0f, 0.2f);
        const float attMs    = fin (in.attackMs, 0.05f, 20.0f, 1.0f);
        const float relMs    = fin (in.releaseMs, 5.0f, 1000.0f, 80.0f);
        const float laMs     = fin (in.lookaheadMs, 0.0f, (float) kLookaheadMs, 1.0f);
        const float mixT     = fin (in.mix, 0.0f, 1.0f, 1.0f);
        const float outT     = juce::Decibels::decibelsToGain (fin (in.outDb, -24.0f, 24.0f, 0.0f));
        const double q       = shapeQ (in.shape);
        const bool linked    = in.linked && nc > 1;
        const bool bright    = in.trigger == 0;
        // SMOOTH works from its own start frequency up (its own control, separate from AIR's)
        const float limHz    = clampf (fin (in.smoothHz, 2000.0f, 16000.0f, 6400.0f), 2000.0f, std::min (16000.0f, audibleTop));
        const float bodyHz   = clampf (std::min (liftHz, limHz) * 0.4f, 400.0f, 2500.0f);
        const float exLo     = clampf (liftHz * 0.35f, 1500.0f, 6000.0f);

        const float thrDb = bright ? 6.0f - 24.0f * effLimit : -8.0f - 24.0f * effLimit;
        constexpr float knee = 6.0f;

        // time constants (oversampled rate)
        auto co = [this] (double sec) { return std::exp (-1.0 / (sec * sr)); };
        const double airAtt = co (0.010), airRel = co (0.120), bAtt = co (0.005), bRel = co (0.080);
        const double hfAtt = co (0.0005), hfRel = co (0.020), envSm = co (0.025);
        const double calmAtt = co (0.005), calmRel = co (0.120);
        const float liftStep = (float) (1.0 - std::exp (-(double) kUpdate / (0.030 * sr)));
        const float grAtt = (float) std::exp (-1.0 / (attMs * 0.001 * sr)), grRel = (float) std::exp (-1.0 / (relMs * 0.001 * sr));
        const float sm = (float) co (0.02);
        const float dispFall = (float) (60.0 / sr);
        const int scDelay = juce::jlimit (0, latency, latency - (int) std::lround (laMs * 0.001 * sr));
        // calibrated so each flavour at 100% adds about the same amount of top end
        const float tapeDrive = 2.0f, tubeDrive = 2.5f, excDrive = 2.0f;
        const float kTape = 1.6f, kTube = 1.3f, kExc = 2.2f;
        // SMOOTH tape: drive and blend from its amount
        const float stDrive = 0.5f + 3.5f * effTapeS, stBlend = std::min (1.0f, effTapeS * 1.5f);
        // Calm: how far a band must stick out above the others before it's dipped, and the deepest dip
        const float calmMargin = 9.0f - 4.0f * effCalm, calmMax = 8.0f * effCalm;
        // Calm's bands: half an octave apart, from where SMOOTH starts up to 16 kHz (fewer bands when that span is short)
        float kCalmHz[kCalmBands] = {};
        const float calmTop = std::min (16000.0f, audibleTop);
        const int calmActive = juce::jlimit (1, kCalmBands, 1 + (int) std::lround (2.0 * std::log2 (std::max (1.0f, calmTop / limHz))));
        for (int b = 0; b < kCalmBands; ++b)
            kCalmHz[b] = calmActive > 1 ? clampf (limHz * std::pow (calmTop / limHz, (float) std::min (b, calmActive - 1) / (float) (calmActive - 1)), 2000.0f, calmTop)
                                        : limHz;
        // air width: the added layer's sides, from none (0%) to double (200%); its centre is never reduced
        const float gMid = 1.0f, gSide = width;

        // set the fixed filters (cheap, and keeps them right if the rate or settings change)
        for (int c = 0; c < nc; ++c)
        {
            auto& C = ch[(size_t) c];
            C.airDetHp.setHighPass (sr, liftHz, 0.707);
            C.bodyInHp.setHighPass (sr, 100.0, 0.707); C.bodyInLp.setLowPass (sr, bodyHz, 0.541); C.bodyInLp2.setLowPass (sr, bodyHz, 1.307);
            C.hfA.setHighPass (sr, liftHz, 0.707);
            C.exHp.setHighPass (sr, exLo, 0.707); C.exLp.setLowPass (sr, liftHz, 0.707);
            C.postHp.setHighPass (sr, liftHz, 0.541); C.postHp2.setHighPass (sr, liftHz, 1.307);
            { const double qs[4] = { 0.5098, 0.6013, 0.9000, 2.5629 }; const double fc = std::min (0.40 * in.baseRate, 18000.0); for (int k = 0; k < 4; ++k) C.aaLp[(size_t) k].setLowPass (sr, fc, qs[k]); }
            C.scHp.setHighPass (sr, limHz, 0.541); C.scHp2.setHighPass (sr, limHz, 1.307);
            C.bodyScHp.setHighPass (sr, 100.0, 0.707); C.bodyScLp.setLowPass (sr, bodyHz, 0.541); C.bodyScLp2.setLowPass (sr, bodyHz, 1.307);
            C.tapeLp.setLowPass (sr, limHz, 0.707);
            for (int b = 0; b < kCalmBands; ++b) C.calmDet[(size_t) b].setBandPass (sr, kCalmHz[b], 1.4);
            C.mDry.setHighPass (sr, liftHz, 0.707); C.mWet.setHighPass (sr, liftHz, 0.707);
            C.mWetS.setHighPass (sr, limHz, 0.707); C.mOut.setHighPass (sr, limHz, 0.707);
        }
        if (first) { smMix = mixT; smOut = outT; gTape = tTape; gTube = tTube; gExc = tExc; first = false; }

        double eDry = 0, eWet = 0, eWetS = 0, eOut = 0;
        float blockPeak = 0, blockTrig = -100;
        float* const* data = buffer.getArrayOfWritePointers();

        for (int i = 0; i < n; ++i)
        {
            // ---- 1. detectors on the input ----
            for (int c = 0; c < nc; ++c)
            {
                auto& C = ch[(size_t) c];
                const float x = data[c][i];
                const double e = (double) C.airDetHp.process (x); const double e2 = e * e;
                C.airMs = e2 + (e2 > C.airMs ? airAtt : airRel) * (C.airMs - e2);
                const double b = (double) C.bodyInLp2.process (C.bodyInLp.process (C.bodyInHp.process (x))); const double b2 = b * b;
                C.bodyInMs = b2 + (b2 > C.bodyInMs ? airAtt : airRel) * (C.bodyInMs - b2);
            }

            // ---- 2. every 16 samples: lift, limiter shelf and Calm settings ----
            if (counter == 0)
            {
                double lAir = 0, lBody = 0; float lGr = 0;
                for (int c = 0; c < nc; ++c) { lAir = std::max (lAir, ch[(size_t) c].airMs); lBody = std::max (lBody, ch[(size_t) c].bodyInMs); lGr = std::max (lGr, ch[(size_t) c].grDb); }
                for (int c = 0; c < nc; ++c)
                {
                    auto& C = ch[(size_t) c];
                    const float levelDb = dbOfMs (linked ? lAir : C.airMs);
                    float quiet;
                    if (bright)
                    {
                        const float bodyDb = std::max (-60.0f, dbOfMs (linked ? lBody : C.bodyInMs));
                        // full lift until the treble comes within 14 dB of the body, none once it's above it: generous,
                        // because SMOOTH is there to catch the harsh moments
                        quiet = clampf ((2.0f - (levelDb - bodyDb)) / 16.0f, 0.0f, 1.0f);
                    }
                    else quiet = clampf ((-12.0f - levelDb) / 30.0f, 0.0f, 1.0f);           // quiet -> more lift (Dolby A curve)
                    const float aboveNoise = clampf ((levelDb + 90.0f) / 15.0f, 0.0f, 1.0f);
                    const float target = effLift * maxLift * quiet * aboveNoise;
                    C.liftDb = fin (C.liftDb + (target - C.liftDb) * liftStep, 0.0f, 18.0f, 0.0f);
                    C.airShelf.setHighShelf (sr, liftHz, C.liftDb, q);
                    C.limShelf.setHighShelf (sr, limHz, -(linked ? lGr : C.grDb), q);

                    // Calm: each band compared with its neighbours, so a broad tilt (like the lift itself) never
                    // counts as a resonance; only a band that sticks out above both sides gets a gentle dip
                    if (effCalm > 0.001f && calmActive > 1)
                    {
                        float dbs[kCalmBands];
                        for (int b = 0; b < calmActive; ++b) dbs[b] = dbOfMs (C.calmMs[(size_t) b]);
                        for (int b = 0; b < calmActive; ++b)
                        {
                            float ref;
                            if (b == 0) ref = dbs[1];
                            else if (b == calmActive - 1) ref = dbs[b - 1];
                            else ref = 0.5f * (dbs[b - 1] + dbs[b + 1]);
                            const float tgt = dbs[b] < -80.0f ? 0.0f : clampf ((dbs[b] - ref - calmMargin) * 0.6f, 0.0f, calmMax);
                            auto& d = C.calmDip[(size_t) b];
                            d += (tgt - d) * (tgt > d ? 0.25f : 0.03f);
                            C.calmEq[(size_t) b].setPeak (sr, kCalmHz[b], -d, 2.0);
                        }
                    }
                    else for (int b = 0; b < kCalmBands; ++b) { C.calmDip[(size_t) b] = 0; C.calmEq[(size_t) b].setPeak (sr, kCalmHz[b], 0.0, 2.0); }
                }
            }

            // ---- 3. AIR: the lift and the harmonic flavours, added on top ----
            gTape = tTape + sm * (gTape - tTape); gTube = tTube + sm * (gTube - tTube); gExc = tExc + sm * (gExc - tExc);
            float added[2] = { 0, 0 }, xin[2] = { 0, 0 };
            for (int c = 0; c < nc; ++c)
            {
                auto& C = ch[(size_t) c];
                const float x = data[c][i]; xin[c] = x;
                const float lifted = C.airShelf.process (x);
                const float hf = C.hfA.process (x);
                // the flavours' level reference: one smooth time constant (no attack/release switching), so it
                // carries no sharp corners into the shapers (corners would make extra harmonics that alias)
                const double he = (double) hf * hf; C.hfEnv = he + envSm * (C.hfEnv - he);
                const float ex = C.exLp.process (C.exHp.process (x));
                const double xe = (double) ex * ex; C.exEnv = xe + envSm * (C.exEnv - xe);
                float h = 0;
                // each flavour shapes its band at a consistent intensity, then is scaled back to the band's own level
                const float nH = (float) std::sqrt (C.hfEnv) * 2.0f + 1.0e-5f, nX = (float) std::sqrt (C.exEnv) * 2.0f + 1.0e-5f;
                if (gTape > 1.0e-4f) { const float u = tapeDrive * hf / nH; h += gTape * kTape * (adaa (u, C.aTape.prev, sTape, fTape) / tapeDrive * nH - hf); }
                else C.aTape.prev = tapeDrive * hf / nH;
                if (gTube > 1.0e-4f) { const float u = tubeDrive * hf / nH; h += gTube * kTube * (adaa (u, C.aTube.prev, sTube, fTube) / tubeDrive * nH - hf); }
                else C.aTube.prev = tubeDrive * hf / nH;
                if (gExc > 1.0e-4f) { const float u = excDrive * ex / nX; h += gExc * kExc * (adaa (u, C.aExc.prev, sExc, fExc) / excDrive * nX); }
                else C.aExc.prev = excDrive * ex / nX;
                float hh = C.postHp2.process (C.postHp.process (h));   // keep only what lands in the air band
                for (auto& f : C.aaLp) hh = f.process (hh);
                added[c] = (lifted - x) + hh;
            }
            if (nc == 2 && std::abs (width - 1.0f) > 1.0e-3f)
            {
                const float m = 0.5f * (added[0] + added[1]) * gMid, s = 0.5f * (added[0] - added[1]) * gSide;
                added[0] = m + s; added[1] = m - s;
            }

            // ---- 4. lookahead delay; the limiter's sidechain reads ahead ----
            float wetD[2] = { 0, 0 }, dryD[2] = { 0, 0 }, pk[2] = { 0, 0 };
            double body[2] = { 0, 0 }, hfR[2] = { 0, 0 };
            for (int c = 0; c < nc; ++c)
            {
                auto& C = ch[(size_t) c];
                C.wetLine[(size_t) writePos] = xin[c] + added[c];
                C.dryLine[(size_t) writePos] = xin[c];
                int ra = writePos - latency; if (ra < 0) ra += lineLen;
                int rs = writePos - scDelay; if (rs < 0) rs += lineLen;
                wetD[c] = C.wetLine[(size_t) ra]; dryD[c] = C.dryLine[(size_t) ra];
                const float scIn = C.wetLine[(size_t) rs];
                const float h = C.scHp2.process (C.scHp.process (scIn));
                pk[c] = std::abs (h);
                const double eh = (double) h * h; C.hfScMs = eh + (eh > C.hfScMs ? hfAtt : hfRel) * (C.hfScMs - eh); hfR[c] = C.hfScMs;
                const double b = (double) C.bodyScLp2.process (C.bodyScLp.process (C.bodyScHp.process (scIn))); const double b2 = b * b;
                C.bodyScMs = b2 + (b2 > C.bodyScMs ? bAtt : bRel) * (C.bodyScMs - b2); body[c] = C.bodyScMs;
            }
            if (linked) { pk[0] = pk[1] = std::max (pk[0], pk[1]); body[0] = body[1] = std::max (body[0], body[1]); hfR[0] = hfR[1] = std::max (hfR[0], hfR[1]); }

            // ---- 5. SMOOTH: Tape -> Limit -> Calm, then MIX / OUTPUT / LISTEN ----
            smMix = mixT + sm * (smMix - mixT); smOut = outT + sm * (smOut - outT);
            float tD = 0, tM = 0, tO = 0;
            for (int c = 0; c < nc; ++c)
            {
                auto& C = ch[(size_t) c];
                const float bodyRms = std::max (1.0e-3f, (float) std::sqrt (body[c]));
                // Tape: round off the fastest, brightest peaks by saturating the top band only
                float w1 = wetD[c];
                {
                    const float lp = C.tapeLp.process (wetD[c]); const float hi = wetD[c] - lp;
                    const float ref = bright ? bodyRms : 0.25f;
                    const float u = hi / ref * stDrive;
                    const float s = adaa (u, C.aSmTape.prev, sTape, fTape) * ref / stDrive;
                    w1 = lp + hi + stBlend * (s - hi);
                }
                // Limit
                const float pkDb = emsr::gainToDb (pk[c], -100.0f);
                const float trig = pkDb < -70.0f ? -100.0f : (bright ? dbOfMs (hfR[c]) - std::max (-60.0f, dbOfMs (body[c])) : pkDb);
                C.hfDisp = std::max (trig, std::max (-100.0f, C.hfDisp - dispFall));
                blockTrig = std::max (blockTrig, C.hfDisp);
                float over = 0;
                if (effLimit > 0.005f)
                {
                    const float xk = trig - thrDb;
                    over = clampf (xk <= -knee * 0.5f ? 0.0f : (xk >= knee * 0.5f ? xk : (xk + knee * 0.5f) * (xk + knee * 0.5f) / (2.0f * knee)), 0.0f, 18.0f);
                }
                C.grDb = over + (over > C.grDb ? grAtt : grRel) * (C.grDb - over);
                const float w2 = C.limShelf.process (w1);
                // Calm
                float w3 = w2;
                for (int b = 0; b < calmActive; ++b)
                {
                    const double d = (double) C.calmDet[(size_t) b].process (w2); const double d2 = d * d;
                    auto& msb = C.calmMs[(size_t) b];
                    msb = d2 + (d2 > msb ? calmAtt : calmRel) * (msb - d2);
                    w3 = C.calmEq[(size_t) b].process (w3);
                }

                const float out = in.listen ? (wetD[c] - w3) : (dryD[c] * (1.0f - smMix) + w3 * smMix) * smOut;
                data[c][i] = out;
                tD += dryD[c] * smOut; tM += (dryD[c] * (1.0f - smMix) + wetD[c] * smMix) * smOut; tO += out;
                blockPeak = std::max (blockPeak, std::abs (out));
                const double md = C.mDry.process (dryD[c]), mw = C.mWet.process (wetD[c]), ms = C.mWetS.process (wetD[c]), mo = C.mOut.process (w3);
                eDry += md * md; eWet += mw * mw; eWetS += ms * ms; eOut += mo * mo;
            }

            if (++tapPhase >= tapFactor)
            {
                tapPhase = 0;
                if (tapCount < tapCap)
                {
                    const float k = 1.0f / (float) nc;
                    tapDry[(size_t) tapCount] = emsr::isFinite (tD) ? tD * k : 0.0f;
                    tapMid[(size_t) tapCount] = emsr::isFinite (tM) ? tM * k : 0.0f;
                    tapOut[(size_t) tapCount] = emsr::isFinite (tO) ? tO * k : 0.0f;
                    ++tapCount;
                }
            }
            if (++writePos >= lineLen) writePos = 0;
            if (++counter >= kUpdate) counter = 0;
        }

        // ---- self-healing: any non-finite state is reset ----
        for (auto& C : ch)
        {
            bool ok = emsr::isFinite (C.airMs) && emsr::isFinite (C.bodyInMs) && emsr::isFinite (C.hfEnv) && emsr::isFinite (C.exEnv)
                   && emsr::isFinite (C.bodyScMs) && emsr::isFinite (C.hfScMs) && emsr::isFinite (C.liftDb) && emsr::isFinite (C.grDb);
            for (const Biquad* b : { &C.airDetHp, &C.bodyInHp, &C.bodyInLp, &C.bodyInLp2, &C.airShelf, &C.hfA, &C.exHp, &C.exLp, &C.postHp, &C.postHp2, &C.aaLp[0], &C.aaLp[1], &C.aaLp[2], &C.aaLp[3],
                                     &C.scHp, &C.scHp2, &C.bodyScHp, &C.bodyScLp, &C.bodyScLp2, &C.limShelf, &C.tapeLp })
                ok = ok && b->stateIsFinite();
            for (int b = 0; b < kCalmBands; ++b) ok = ok && C.calmDet[(size_t) b].stateIsFinite() && C.calmEq[(size_t) b].stateIsFinite() && emsr::isFinite (C.calmMs[(size_t) b]);
            if (! ok)
            {
                auto wl = std::move (C.wetLine), dl = std::move (C.dryLine);
                C = Chan{};
                C.wetLine = std::move (wl); C.dryLine = std::move (dl);
                std::fill (C.wetLine.begin(), C.wetLine.end(), 0.0f);
                std::fill (C.dryLine.begin(), C.dryLine.end(), 0.0f);
            }
        }

        // meters: the measured top-end change where each section works, so they show what was actually added and removed
        meterAirDb    = eDry > 1.0e-12 ? clampf ((float) (10.0 * std::log10 ((eWet + 1.0e-14) / eDry)), -24.0f, 24.0f) * smMix : 0.0f;
        meterSmoothDb = eWetS > 1.0e-12 ? clampf ((float) (10.0 * std::log10 ((eWetS + 1.0e-14) / (eOut + 1.0e-14))), 0.0f, 24.0f) : 0.0f;
        meterOutDb    = emsr::gainToDb (blockPeak, -100.0f);
        meterTrigDb   = blockTrig;
        meterThrDb    = thrDb;
    }
}
