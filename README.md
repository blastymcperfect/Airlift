# Airlift — by Emersonar

A modeled Dolby A-style "air" lift driven into a high-frequency limiter: a big treble lift on quiet top end, with harsh HF peaks caught, for a thicker, brighter, not-harsh sound.

## Controls (v0.4.0)
- **Presets** (8, Neutral first and default): Neutral, Vocal Air, Vocal Forward, Spoken Word, Acoustic Shimmer, Drum Sparkle, Mix Air, Dull Rescue. Dropdown with arrows, shows "edited".
- **AIR** macro over Lift / Tape / Tube / Exciter, plus Air starts, Max lift, Air width, Shelf
- **MIX**
- **SMOOTH** macro over Limit / Tape / Calm, plus Smooth starts, Listen, Attack, Release, Lookahead, Trigger (Brightness/Level), Detect
- **OUTPUT** handle on the OUT meter; Settings: theme (Atomic teal / Oxblood), About

## Engine
Whole engine oversampled (`juce::dsp::Oversampling`, half-band FIR equiripple, max quality): 4x below 60 kHz, 2x below 120 kHz. All shapers first-order ADAA; harmonic layer low-passed at min(0.4 x base rate, 18 kHz).
1. **AIR**: dynamic high shelf at Lift starts. Brightness trigger: lift from HF-over-body level; Level trigger: Dolby curve (full below −42 dBFS, none above −12), fade below −75 dBFS. Tape/Tube/Exciter harmonics generated above Lift starts (4th-order HP) and added on top; Air width = M/S gain on the added layer only (mid 1, side 0–2).
2. **SMOOTH** (fixed order): Tape (ADAA tanh on the band above Smooth starts) → Limit (5 ms delay, lookahead peak detector, 6 dB soft knee, max 18 dB, dynamic high-shelf cut) → Calm (up to 6 bands half an octave apart from Smooth starts to 16 kHz, each compared with its neighbours' average, up to 8 dB dip).
3. **Mix / Output / Listen** (Listen = before SMOOTH minus after).

Latency = 5 ms + oversampler latency (301 samples at 48 kHz), constant, reported to the DAW; bypass delayed to match. No auto-gain.

## Formats
VST3 (Mac + Windows), AU (Mac). macOS 11+, universal.

## Building
GitHub: **Actions → Build Airlift → Run workflow** (both / mac / windows). Downloads `Airlift-macOS` and `Airlift-Windows` appear at the bottom of the finished run. Install with the one command in READ FIRST.

Follows the Emersonar build standard. Releasing a new version: bump `project(... VERSION)` in CMakeLists.txt, update `Docs/changelog.md` and the version in both READ FIRST files, run `python3 tools/make_docs.py`.

Local: `cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build`
Tests: add `-DAL_BUILD_TESTS=ON` and run `AirliftTest <out-folder>` (per-preset lift/SMOOTH checks, aliasing test with report image, preset/edited/state recall checks, window snapshots); CI runs it on every Mac build.
