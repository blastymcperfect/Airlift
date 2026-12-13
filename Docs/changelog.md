# AIRLIFT Change Log

*by Emersonar*

## 0.2.0

- New **Limiter Trigger** setting in ADVANCED: **Brightness** (new, the default in every mode) or **Level** (how 0.1.0 worked).
- Brightness compares the treble with the body of the sound (mids and lows), so very bright material is tamed even at a low level. Clip gain or a quiet recording no longer changes how Airlift behaves.
- The lift follows the same idea: dull material gets more air, material that's already bright gets less.
- New **BRIGHT** meter (HF LEVEL in Level mode) with a blue threshold marker set by SMOOTH. Segments past the marker light blue: that's where the limiter acts.
- The limiter now listens from 4.5 kHz up in every mode (where sibilance, hats and pick attack live), so Vocal Forward no longer clamps down on vocal presence.

What to test: the very bright, not-loud material that didn't trigger in 0.1.0. Try SMOOTH and watch the BRIGHT meter cross the marker.

## 0.1.0 (first test build)

- First version of Airlift: a modeled Dolby A-style "air" lift driven into a high-frequency limiter.
- Seven modes named by source: Vocal Air, Vocal Forward, Spoken Word, Acoustic Shimmer, Drum Sparkle, Mix Air, Dull Rescue.
- Front panel: AIR, SMOOTH, MIX, OUTPUT, LISTEN: LIMITER ONLY, Reset to mode defaults.
- ADVANCED drawer: lift start, max lift, limiter attack, release and lookahead, saturation, detection (each side / linked), shelf shape. Shows "Custom" when edited, with Revert to mode.
- Meters: air added, limiter gain reduction, output.
- 5 ms latency, reported to the DAW.

What to test: does each mode sound right on the source it's named for? Which ones need more or less lift, or a faster or slower limiter?
