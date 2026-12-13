#pragma once
// Airlift engine: dynamic high-shelf lift (Dolby A-style upward "air") -> HF soft saturation
// -> high-frequency limiter (lookahead peak detector driving a dynamic high-shelf cut).

#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <vector>

namespace airlift
{
    struct Settings
    {
        float liftHz = 8000, maxLiftDb = 12, attackMs = 0.5f, releaseMs = 40, lookaheadMs = 1;
        float saturation = 0;   // 0..1
        bool  linked = false;
        int   shape = 0;        // 0 gentle, 1 medium, 2 steep
        float air = 0.6f, smooth = 0.55f, mix = 1.0f, outDb = 0;   // air/smooth/mix 0..1
        bool  listen = false;   // output only what the limiter removes
        int   trigger = 0;      // 0 = Brightness (treble vs body, works at any level), 1 = Level (absolute HF level)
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
        void setHighPass (double fs, double f, double q);
        void setLowPass (double fs, double f, double q);
        bool stateIsFinite() const;
    };

    class Engine
    {
    public:
        static constexpr double kMaxLookaheadMs = 5.0;   // fixed latency, so the DAW's delay compensation never changes

        void prepare (double sampleRate, int maxBlock, int numChannels);
        void reset();
        void process (juce::AudioBuffer<float>& buffer, const Settings& s);
        int  getLatencySamples() const noexcept { return latency; }

        // meters (dB), written by the audio thread
        std::atomic<float> meterAirDb { 0 }, meterGrDb { 0 }, meterOutDb { -100 };
        // trigger meter: brightness (dB of treble over body) or HF level (dBFS), and the threshold on the same scale
        std::atomic<float> meterTrigDb { -100 }, meterThrDb { 0 };

    private:
        struct Chan
        {
            Biquad airDetHp, airShelf, scHp, limShelf;
            Biquad bodyInHp, bodyInLp, bodyInLp2, bodyScHp, bodyScLp, bodyScLp2, scHp2;   // 4th-order splits so treble and body don't overlap   // "body" band (mids and lows) for brightness detection
            double bodyInMs = 0, bodyScMs = 0, hfScMs = 0;
            float hfDisp = -100.0f;          // peak-hold of the HF sidechain, for the trigger meter
            double airMs = 0;          // HF mean-square for the lift detector
            float liftDb = 0;          // smoothed lift
            float grDb = 0;            // limiter gain reduction
            float satLp = 0, satPrev = 0;
            std::vector<float> wetLine, dryLine;   // circular, length latency + 1
        };

        double sr = 48000;
        int latency = 0, lineLen = 1, writePos = 0, counter = 0;
        std::vector<Chan> ch;
        float smMix = 1, smOut = 1;
        bool first = true;
    };
}
