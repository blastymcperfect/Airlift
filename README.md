# Airlift — by Emersonar

A modeled Dolby A-style "air" lift driven into a high-frequency limiter: a big treble lift on quiet top end, with harsh HF peaks caught, for a thicker, brighter, not-harsh sound.

## Controls (v0.2.0)
- **MODE** (7, named by source): Vocal Air, Vocal Forward, Spoken Word, Acoustic Shimmer, Drum Sparkle, Mix Air, Dull Rescue
- **AIR**, **SMOOTH**, **MIX**, **OUTPUT**, **LISTEN: LIMITER ONLY**, Reset to mode defaults
- **ADVANCED** drawer (sealed by default): lift start, max lift, limit attack / release / lookahead, saturation, detection, shelf shape; "Custom" + Revert to mode

## Engine
0. **Limiter Trigger** (Advanced): Brightness (default) = HF level relative to the body band (100 Hz to 0.4 x the lower split, 4th-order splits), so behaviour doesn't depend on input level; Level = absolute HF level (0.1.0 behaviour).
1. **Lift**: HF level detector (high-pass at the lift frequency, 10 ms / 120 ms RMS) drives a dynamic high shelf. Full lift (AIR × max lift) below −42 dBFS HF level, none above −12 dBFS; fades out between −75 and −90 dBFS so noise isn't pumped.
2. **Saturation** (optional): ADAA tanh on the band above the lift frequency only (complementary split, so 0% is exact bypass).
3. **Limiter**: 5 ms fixed delay; the detector reads the high-passed signal up to 5 ms early (lookahead), peak → soft-knee (6 dB) gain reduction, capped at 18 dB, applied as a dynamic high-shelf cut. Limiter band starts at max(0.8 x lift, 4.5 kHz). Threshold from SMOOTH: Brightness +6 dB (0%) to −18 dB (100%) treble-over-body; Level −8 dBFS (0%) to −32 dBFS (100%).
4. **Mix / Output / Listen** (Listen = before-limiter minus after-limiter).

Coefficients update every 8 samples. Latency 5 ms (constant, so DAW compensation never changes); bypass is delayed to match.

## Formats
VST3 (Mac + Windows), AU (Mac). macOS 11+, universal.

## Building
GitHub: **Actions → Build Airlift → Run workflow** (both / mac / windows). Downloads `Airlift-macOS` and `Airlift-Windows` appear at the bottom of the finished run. Install with the one command in READ FIRST.

Follows the Emersonar build standard. Releasing a new version: bump `project(... VERSION)` in CMakeLists.txt, update `Docs/changelog.md` and the version in both READ FIRST files, run `python3 tools/make_docs.py`.

Local: `cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build`
Tests: add `-DAL_BUILD_TESTS=ON` and run `AirliftTest <out-folder>` (per-mode lift/limiter checks, mode/Advanced/state recall checks, window snapshots).
