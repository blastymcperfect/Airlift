#pragma once
// Airlift presets. Each one sets every control: the two macros, their blends, their settings, MIX and OUTPUT.
// Neutral is stored last (so sessions saved with earlier versions keep their preset number) but listed first,
// and it's the default.

namespace airlift
{
    struct Preset
    {
        const char* name;
        const char* source;   // what it's for, shown in the preset menu
        // AIR
        float air, lift, tape, tube, exciter;       // %
        float liftHz, maxLiftDb, widthPct; int shape;
        // SMOOTH
        float smooth, limit, smTape, calm;          // %
        float attackMs, releaseMs, lookaheadMs; int linked, trigger;
        // global
        float mix, outDb;
        // where SMOOTH starts (its limiter, tape and Calm all work from here up). Stored last so the table above stays readable.
        float smoothHz;
    };

    inline constexpr int kNumPresets = 8;
    inline constexpr int kDefaultPreset = 7;
    inline constexpr int kDisplayOrder[kNumPresets] = { 7, 0, 1, 2, 3, 4, 5, 6 };

    inline const Preset kPresets[kNumPresets] =
    {
        //  name                source                              AIR  Lift Tape Tube Exc   Hz      Max  Width Sh   SMOOTH Lim  Tape Calm  Att   Rel    LA  Lnk Trg  Mix  Out  SmHz
        { "Vocal Air",        "Lead vocals, breathy singers",        60, 100,   0,  25, 10,  8000.f, 12.f, 100, 0,    55, 100,  30,  20,  0.5f,  40.f, 1.0f, 0, 0, 100,  0, 5500.f },
        { "Vocal Forward",    "Vocals buried in a dense mix",        50, 100,   0,  30,  0,  3000.f,  8.f, 100, 1,    65, 100,  20,  30,  1.0f,  60.f, 1.0f, 0, 0, 100,  0, 5000.f },
        { "Spoken Word",      "Podcast, voiceover, dialogue",        45, 100,   0,   0,  0,  5000.f,  6.f, 100, 1,    70, 100,  10,  40,  0.3f,  35.f, 2.0f, 0, 0, 100,  0, 4500.f },
        { "Acoustic Shimmer", "Acoustic guitar, piano, strings",     55, 100,  20,   0, 10,  4000.f, 10.f, 120, 0,    40,  80,  40,  20,  3.0f, 120.f, 0.0f, 1, 0, 100,  0, 6000.f },
        { "Drum Sparkle",     "Overheads, drum bus, percussion",     65, 100,  40,   0,  0,  6000.f, 14.f, 120, 1,    60, 100,  50,  10,  0.1f,  25.f, 3.0f, 1, 0,  80, -1, 8000.f },
        { "Mix Air",          "Mix bus, mastering",                  35, 100,  10,  20,  0,  9000.f,  5.f, 140, 0,    30,  80,  40,  20,  5.0f, 200.f, 1.0f, 1, 0, 100,  0, 6000.f },
        { "Dull Rescue",      "Dark, old or muffled recordings",     75, 100,   0,   0, 35,  4500.f, 16.f, 100, 1,    50, 100,  20,  30,  1.0f,  80.f, 1.0f, 0, 0, 100,  0, 7000.f },
        { "Neutral",          "Start here: any source",               0, 100,   0,   0,  0,  8000.f, 10.f, 100, 0,    40,  60,  60,  20,  1.0f,  80.f, 1.0f, 1, 0, 100,  0, 6000.f },
    };

    inline const char* kShapeNames[]   = { "Gentle", "Medium", "Steep" };
    inline const char* kLinkNames[]    = { "Each side", "Linked" };
    inline const char* kTriggerNames[] = { "Brightness", "Level" };
}
