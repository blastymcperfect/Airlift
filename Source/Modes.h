#pragma once
// Airlift modes: each one is a recipe for the hidden (Advanced) settings plus the four front knobs.
// Picking a mode loads all of these; Advanced edits change only the current session's copy.

namespace airlift
{
    struct Mode
    {
        const char* name;
        const char* source;   // "use it on"
        const char* blurb;
        // Advanced (hidden) settings
        float liftHz;         // where the lift starts (high-shelf corner)
        float maxLiftDb;      // lift at AIR 100% on quiet material
        float attackMs;       // limiter attack
        float releaseMs;      // limiter release
        float lookaheadMs;    // limiter lookahead (0..5)
        float saturation;     // 0..100 %
        int   linked;         // detection: 0 = each side, 1 = linked
        int   shape;          // shelf shape: 0 gentle, 1 medium, 2 steep
        // front knobs
        float air, smooth, mix, outDb;
        int   trigger = 0;   // limiter trigger: 0 Brightness, 1 Level
    };

    inline constexpr int kNumModes = 7;

    inline const Mode kModes[kNumModes] =
    {
        { "Vocal Air",        "Lead vocals, breathy singers",
          "Lifts breath and shimmer above 8 kHz; the limiter is tuned to catch s and t sounds.",
          8000.0f, 12.0f, 0.5f,  40.0f, 1.0f,  0.0f, 0, 0,   60, 55, 100,  0 },
        { "Vocal Forward",    "Vocals buried in a dense mix",
          "Lift reaches down to 3 kHz for presence; firmer limiting keeps it from turning shouty.",
          3000.0f,  8.0f, 1.0f,  60.0f, 1.0f, 20.0f, 0, 1,   50, 65, 100,  0 },
        { "Spoken Word",      "Podcast, voiceover, dialogue",
          "Moderate lift for clarity with the strongest de-essing and no saturation.",
          5000.0f,  6.0f, 0.3f,  35.0f, 2.0f,  0.0f, 0, 1,   45, 70, 100,  0 },
        { "Acoustic Shimmer", "Acoustic guitar, piano, strings",
          "Wide, gentle lift. Slower limiter tames pick and hammer spikes without dulling the ring.",
          4000.0f, 10.0f, 3.0f, 120.0f, 0.0f,  0.0f, 1, 0,   55, 40, 100,  0 },
        { "Drum Sparkle",     "Overheads, drum bus, percussion",
          "Big lift on cymbal decay; very fast lookahead limiter for hat and crash hits.",
          7000.0f, 14.0f, 0.1f,  25.0f, 3.0f, 45.0f, 1, 1,   65, 60,  80, -1 },
        { "Mix Air",          "Mix bus, mastering",
          "Subtle lift with slow, smooth limiting. Built to be left on the whole song.",
          9000.0f,  5.0f, 5.0f, 200.0f, 1.0f, 20.0f, 1, 0,   35, 30, 100,  0 },
        { "Dull Rescue",      "Dark, old or muffled recordings",
          "Maximum lift. The lift fades out near the noise floor so top end returns without hiss jumping out.",
          6000.0f, 16.0f, 1.0f,  80.0f, 1.0f, 20.0f, 0, 1,   75, 50, 100,  0 },
    };

    inline const char* kShapeNames[] = { "Gentle", "Medium", "Steep" };
    inline const char* kLinkNames[]  = { "Each side", "Linked" };
    inline const char* kTriggerNames[] = { "Brightness", "Level" };
}
