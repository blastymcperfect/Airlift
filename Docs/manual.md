# AIRLIFT by Emersonar

*Manual for version 0.4.0 (test build)*

Airlift adds "air". **AIR** lifts the quiet top end of a sound (breath, room, shimmer, cymbal decay) and can add harmonics up there. **SMOOTH** then rounds off and catches the loud, harsh treble (s and t sounds, hat hits, pick attack). You get a big, thick, bright top end that isn't harsh.

It's based on an old studio trick: running vocals through the encode side of a Dolby A noise-reduction unit, which boosts quiet high frequencies far more than loud ones. Airlift models that lift and adds the smoothing the original never had.

## Quick start

1. Put Airlift on a track or bus. It opens on **Neutral**: like a well-calibrated tape machine, no lift, gentle smoothing.
2. Pick a preset for your source with the arrows or the dropdown at the top.
3. Turn **AIR** up until the top end opens up.
4. If anything gets spitty or harsh, turn **SMOOTH** up.
5. Use **MIX** to blend with the original and the **OUTPUT** handle (beside the OUT meter) to match levels. Airlift never turns itself down; that's on purpose, so it never ducks an 808 on your mix bus.

## Presets

| Preset | Use it on | What it does |
|---|---|---|
| Neutral (default) | Anything | AIR flat, MIX 100%, moderate SMOOTH: tape-style rounding of harsh peaks, nothing else |
| Vocal Air | Lead vocals, breathy singers | Lifts breath and shimmer above 8 kHz with a little tube; SMOOTH tuned for s and t sounds |
| Vocal Forward | Vocals buried in a dense mix | Lift reaches down to 3 kHz for presence; firmer smoothing |
| Spoken Word | Podcast, voiceover, dialogue | Moderate clean lift for clarity; strongest de-essing |
| Acoustic Shimmer | Acoustic guitar, piano, strings | Wide, gentle lift with tape and exciter; slower smoothing keeps the ring |
| Drum Sparkle | Overheads, drum bus, percussion | Big lift on cymbal decay with tape; very fast smoothing for hat and crash hits |
| Mix Air | Mix bus, mastering | Subtle, wide lift; slow, smooth control; leave it on all song |
| Dull Rescue | Dark, old or muffled recordings | Maximum lift with exciter; eases off near the noise floor so hiss isn't pumped up |

When you change anything, the dropdown says **edited**. Pick the preset again to go back. Your settings are saved with the session.

## How the big knobs work

**AIR** and **SMOOTH** are macros. Each one scales the ingredients in the box its dotted line leads to. An ingredient's own knob sets how much of it you'd get with the macro at 100%. The arc on each small knob is solid up to where it's actually playing and dashed on to its own setting, and the readout shows the playing amount with "of X%" (its setting) under it. Example: AIR at 60% and Tube at 25% means Tube plays at 15%.

Colors: **coral** = AIR, **blue** = SMOOTH, **cream** = settings the macros don't scale.

## AIR

| Control | What it does |
|---|---|
| AIR | How much of the AIR box you get. 0% = no lift, no harmonics. |
| Lift | The Dolby A-style lift: quiet (or dull) top end is lifted, loud (or already-bright) top end much less. |
| Tape | Warm, even harmonics added on top. |
| Tube | Richer, slightly asymmetric harmonics added on top. |
| Exciter | Bright, sparkly harmonics, good for dark sources. |
| Air starts | Where AIR begins: the lift and the added harmonics. Lower = more presence, higher = more "air". The coral triangle on the spectrum shows it. |
| Max lift | The most the lift can reach (AIR and Lift at 100%, on quiet material). |
| Air width | Stereo width of only what AIR adds (the lift and harmonics), never the original sound. 100% = as wide as the source, 0% = the added air in mono, 200% = twice as wide. Higher spreads the air out to the sides without pulling the center down. On a mono source there's nothing to widen. |
| Shelf | Gentle, Medium or Steep: how the lift rises from its start frequency. |

Tape, Tube and Exciter stack: use any mix of them.

## MIX

Blend of the original and the processed sound.

## SMOOTH

SMOOTH works in a fixed order: Tape, then Limit, then Calm.

| Control | What it does |
|---|---|
| SMOOTH | How much of the SMOOTH box you get. |
| Listen (headphones) | Plays only what SMOOTH is taking away. You should mostly hear "s" sounds and spikes. If you hear words or the body of the sound, back SMOOTH off. |
| Limit | A fast high-frequency limiter that catches harsh peaks. |
| Tape | Tape-style rounding of the top end's peaks: gentler than Limit, adds density. |
| Calm | Broad, gentle resonance control, from Smooth starts up. Only steps in when one treble area pokes out far above its neighbours (a whistling "s", a ringing cymbal), so normally it's invisible. |
| Smooth starts | Where SMOOTH begins: Limit, Tape and Calm all work from here up. Set it separately from Air starts, e.g. AIR from 2.5 kHz for presence while SMOOTH only works above 8 kHz on cymbals and "s" sounds. The blue triangle at the top of the spectrum shows it. |
| Attack | How fast Limit grabs a harsh peak. |
| Release | How fast it lets go. Too fast can sound lispy; too slow can dull the next word. |
| Lookahead | How far ahead Limit listens, so it can catch peaks before they happen. |
| Trigger | **Brightness** (default): SMOOTH reacts to treble that's too loud compared with the body of the sound, so it works the same at any input level, even on quiet, very bright material. **Level**: SMOOTH reacts to how loud the treble is in absolute terms, so it needs a hotter input. The lift follows the same choice. |
| Detect | **Each side**: left and right are smoothed separately. **Linked**: both sides move together (keeps the stereo image steady). |

## Display and meters

- **Spectrum** (top): the live top end, 2 to 20 kHz (or 1 to 20 kHz, see Settings). The white line is the output. **Coral** is what AIR added; **blue**, above the white line, is what SMOOTH took away, with a thin blue edge where the top end would have been. It's tuned for treble: short, fast snapshots so every "s" and hat hit shows at its real height.
- **Coral triangle** (bottom of the spectrum): Air starts. **Blue triangle** (top): Smooth starts. Drag either left or right; double-click to go back to the preset's value.
- **Strip under it**: a running history of SMOOTH. Taller blue lines = more taken away at that moment.
- **BRIGHT**: how bright the top end is right now. The blue marker is SMOOTH's threshold, where it starts acting ("threshold" value on the right). Drag it to set it (it moves the Limit amount); double-click to go back to the preset's value. In Level mode it reads the treble level in dBFS.
- **AIR / SMOOTH / OUT** (right): what AIR is adding, what SMOOTH is taking away (dB), and output level. The brass handle beside OUT is **OUTPUT** (−12 to +12 dB).

## Settings (gear)

- **Appearance**: Atomic teal or Oxblood.
- **Spectrum Range**: Focused (2 to 20 kHz, default) or Wide (1 to 20 kHz, for an Air starts below 2 kHz).
- **Spectrum Speed**: Fast, Normal (default) or Slow: how quickly the display falls back after a peak.
- **About**: version, latency and oversampling.

## Good to know

- Airlift runs at 2 to 4 times your sample rate inside (oversampling), so the saturation and limiting don't add aliasing. Every build is tested for it.
- Latency is about 6 ms (lookahead plus oversampling; exact figure in Settings). Your DAW compensates for it automatically.
- On an already-bright source, the lift does little: it's for the dull parts. SMOOTH does the taming.
- Works in mono and stereo.

## Sending feedback

Tell Charles which preset, which source, what you expected and what you heard. A screenshot of the window helps a lot.
