#pragma once
// Airlift 0.3 engine. Runs at the oversampled rate (the processor wraps it in juce::dsp::Oversampling).
//
//   AIR    (macro)  scales its blend:  Lift (Dolby A-style dynamic high shelf), Tape, Tube, Exciter (harmonics),
//                   all added on top of the original, never replacing it. Air width sets the added layer's stereo spread.
//   SMOOTH (macro)  scales its blend, in a fixed order:  Tape (rounds peaks) -> Limit (lookahead HF limiter) -> Calm
//                   (gentle resonance dips). Brightness / Level trigger decides what "too much treble" means.
//   MIX, OUTPUT, LISTEN (what SMOOTH removes).

#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <array>
#include <vector>

namespace airlift
{
    struct Settings
    {
        // AIR
        float air = 0, lift = 1, tape = 0, tube = 0, exciter = 0;          // 0..1
        float liftHz = 8000, maxLiftDb = 10, width = 1;                    // width 0..2: the added air's sides, 1 = as in the source
        int   shape = 0;                                                   // 0 gentle, 1 medium, 2 steep
        // SMOOTH
        float smooth = 0.4f, limit = 0.6f, smTape = 0.6f, calm = 0.2f;     // 0..1
        float smoothHz = 6400;                                             // where SMOOTH starts
        float attackMs = 1, releaseMs = 80, lookaheadMs = 1;
        bool  linked = true;
        int   trigger = 0;                                                 // 0 Brightness, 1 Level
        // global
        float mix = 1, outDb = 0;
        bool  listen = false;
        double baseRate = 48000;                                           // host rate, to keep bands inside the audible range
    };

    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void reset() { z1 = z2 = 0; }
        inline float process (float x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return (float) y;
        }
        void setHighShelf (double fs, double f, double gainDb, double q);
        void setPeak (double fs, double f, double gainDb, double q);
        void setHighPass (double fs, double f, double q);
        void setLowPass (double fs, double f, double q);
        void setBandPass (double fs, double f, double q);
        bool stateIsFinite() const;
    };

    class Engine
    {
    public:
        static constexpr double kLookaheadMs = 5.0;    // fixed: the DAW's delay compensation never changes
        static constexpr int kCalmBands = 6;

        void prepare (double sampleRate, int maxBlock, int numChannels);
        void reset();
        void process (juce::AudioBuffer<float>& buffer, const Settings& s);
        int  getLatencySamples() const noexcept { return latency; }
        // display taps for the spectrum, one mono sample per host sample, all time-aligned:
        // the input, the sound after AIR (before SMOOTH), and the output. Filled by every process() call.
        const float* getTapDry() const noexcept { return tapDry.data(); }
        const float* getTapMid() const noexcept { return tapMid.data(); }
        const float* getTapOut() const noexcept { return tapOut.data(); }
        int getTapCount() const noexcept { return tapCount; }

        // meters, written by the audio thread
        std::atomic<float> meterAirDb { 0 }, meterSmoothDb { 0 }, meterOutDb { -100 };
        std::atomic<float> meterTrigDb { -100 }, meterThrDb { 0 };

    private:
        struct Adaa { float prev = 0; };
        struct Chan
        {
            // AIR
            Biquad airDetHp, bodyInHp, bodyInLp, bodyInLp2, airShelf;
            Biquad hfA, exHp, exLp, postHp, postHp2;
            std::array<Biquad, 4> aaLp;   // 8th-order low-pass on the new harmonics, just below the audible top: nothing reaches the downsampler's transition band
            double airMs = 0, bodyInMs = 0, hfEnv = 0, exEnv = 0;
            float liftDb = 0;
            Adaa aTape, aTube, aExc;
            // SMOOTH
            Biquad scHp, scHp2, bodyScHp, bodyScLp, bodyScLp2, limShelf, tapeLp;
            double bodyScMs = 0, hfScMs = 0;
            float grDb = 0, hfDisp = -100;
            Adaa aSmTape;
            std::array<Biquad, kCalmBands> calmDet, calmEq;
            std::array<double, kCalmBands> calmMs {};
            std::array<float, kCalmBands> calmDip {};
            // meters
            Biquad mDry, mWet, mWetS, mOut;   // meters: AIR measured above Lift starts, SMOOTH above its own band
            std::vector<float> wetLine, dryLine;
        };

        double sr = 192000;
        int latency = 0, lineLen = 1, writePos = 0, counter = 0;
        std::vector<Chan> ch;
        float smMix = 1, smOut = 1, gTape = 0, gTube = 0, gExc = 0;
        bool first = true;
        std::vector<float> tapDry, tapMid, tapOut;
        int tapCount = 0, tapPhase = 0;
    };
}
