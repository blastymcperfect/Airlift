# AIRLIFT Change Log

*by Emersonar*

## 0.4.0

- **New: Smooth starts.** SMOOTH now has its own start frequency, separate from AIR's. Example: AIR from 2.5 kHz for presence, SMOOTH only above 8 kHz. Before, SMOOTH always started at 0.8 x Lift starts (never below 4.5 kHz).
- **Lift starts is now Air starts** (it sets where the harmonics start too, not only the lift).
- **Blue Smooth starts triangle** at the top of the spectrum; drag it like the coral Air starts one.
- **Calm follows Smooth starts:** its bands run from there up to 16 kHz (it used to sit at 2.5 to 14 kHz whatever SMOOTH was set to).
- **Presets reworked** for the two separate starts. Vocal Air: AIR 8 kHz / SMOOTH 5.5 kHz. Vocal Forward: 3 / 5. Spoken Word: 5 / 4.5. Acoustic Shimmer: 4 / 6. Drum Sparkle: 6 / 8. Mix Air: 9 / 6. Dull Rescue: 4.5 / 7. Neutral: 8 / 6.
- **Detect** is now a switch (Each side / Linked) under Trigger.
- The BRIGHT readout now says **threshold**.
- Sessions saved with 0.3 open with Smooth starts where it used to be, so the limiter sounds the same; Calm can sound slightly different because of its new range.

## 0.3.1

- **Spectrum now shows what SMOOTH takes away** in blue, above the white output line, as well as what AIR adds in coral. (Before, AIR's additions and SMOOTH's cuts in the same place cancelled out on screen.)
- **Spectrum tuned for treble:** short (about 21 ms) snapshots, every moment analysed, peaks held between frames. Harsh "s" sounds and hat hits now show at their real height.
- **Focused range:** 2 to 20 kHz by default, where Airlift works. Settings has Wide (1 to 20 kHz).
- **Drag the markers:** the coral Lift starts triangle on the spectrum, and the blue limit marker on the BRIGHT bar (sets Limit). Double-click either to go back to the preset's value.
- **Settings:** new Spectrum Range and Speed (Fast / Normal / Slow).
- No change to the sound.

## 0.3.0

A full redesign. Please read this before testing.

- **New window.** Live spectrum across the top, a running SMOOTH history and the BRIGHT bar under it, AIR / SMOOTH / OUT meters on the right. Resizable (60% to 150%).
- **Presets** in a dropdown at the top with ◀ ▶ arrows; it shows **edited** when you change anything. The ADVANCED drawer is gone: every control is on the front panel.
- **New default preset: Neutral.** Like a well-calibrated tape machine: AIR flat, MIX 100%, moderate SMOOTH.
- **AIR is now a macro** over Lift, Tape, Tube and Exciter. They stack, each with its own amount. New **Air width** control.
- **SMOOTH is now a macro** over Limit, Tape (peak rounding) and Calm (broad, gentle resonance control that only acts on egregious peaks).
- Small knobs show where they're actually playing: solid arc to the playing amount, dashed to their own setting, readout "15% of 25%".
- **OUTPUT** is now a handle on the OUT meter.
- **Listen** (headphones by SMOOTH) plays what SMOOTH takes away.
- **Settings** (gear): Atomic teal or Oxblood theme; version, latency and oversampling.
- **Oversampling**: 4x at 44.1/48 kHz, 2x at 88.2/96 kHz, so saturation and limiting don't alias. Every build now runs an aliasing test.
- Latency is now about 6 ms (was 5 ms); the DAW compensates automatically.
- Sessions saved with 0.2.0 open, but won't sound exactly the same: the old Saturation setting is gone (now Tape in AIR and SMOOTH).

What to test: start on Neutral, then each preset on its source. Is the AIR/SMOOTH macro idea clear from the window alone? Does Calm stay out of the way until something really pokes out?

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
