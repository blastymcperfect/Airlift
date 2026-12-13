# AIRLIFT by Emersonar

*Manual for version 0.2.0 (test build)*

Airlift adds "air". It lifts the quiet top end of a sound (breath, room, shimmer, cymbal decay), then a fast high-frequency limiter catches the loud, harsh peaks (s and t sounds, hat hits, pick attack). You get a big treble lift that sounds thick and bright, not harsh.

It's based on an old studio trick: running vocals through the encode side of a Dolby A noise-reduction unit, which boosts quiet high frequencies far more than loud ones. Airlift models that lift and adds the limiter the original never had.

## Quick start

1. Put Airlift on a track or bus.
2. Pick the **MODE** that matches your source (left-hand list).
3. Turn **AIR** up until the top end opens up.
4. If anything gets spitty or harsh, turn **SMOOTH** up.
5. Use **MIX** to blend with the original and **OUTPUT** to match levels.

## Modes

Each mode is a recipe tuned for a kind of source. Picking a mode loads its settings and resets the four knobs to its starting points.

| Mode | Use it on | What it does |
|---|---|---|
| Vocal Air | Lead vocals, breathy singers | Lifts breath and shimmer above 8 kHz; limiter tuned for s and t sounds |
| Vocal Forward | Vocals buried in a dense mix | Lift reaches down to 3 kHz for presence; firmer limiting |
| Spoken Word | Podcast, voiceover, dialogue | Moderate lift for clarity, strongest de-essing, no saturation |
| Acoustic Shimmer | Acoustic guitar, piano, strings | Wide, gentle lift; slower limiter keeps the ring |
| Drum Sparkle | Overheads, drum bus, percussion | Big lift on cymbal decay; very fast limiter for hat and crash hits |
| Mix Air | Mix bus, mastering | Subtle lift, slow smooth limiting; leave it on all song |
| Dull Rescue | Dark, old or muffled recordings | Maximum lift; eases off near the noise floor so hiss isn't pumped up |

## Front panel

| Control | What it does |
|---|---|
| AIR | How much quiet top end gets lifted. The readout shows the most lift you'll get on quiet material. Loud top end is lifted less. |
| SMOOTH | How hard harsh treble gets caught. Higher = more taming. It sets the threshold marker on the BRIGHT meter. |
| MIX | Blend of the original and the processed sound. |
| OUTPUT | Level trim after processing (-12 to +12 dB). |
| LISTEN: LIMITER ONLY | Plays only what the limiter is removing. If you hear words or the body of the sound, back SMOOTH off. You should mostly hear "s" sounds and spikes. |
| Reset to mode defaults | Puts the four knobs back to the mode's starting points. |

## Advanced

Click **ADVANCED** to open the mode's hidden settings. Closed, Airlift works the same; nothing is lost.

| Setting | What it does |
|---|---|
| Lift starts | Where the lift begins. Lower = more presence, higher = more "air". |
| Max lift | The most the quiet top end can be lifted with AIR at 100%. |
| Limit attack | How fast the limiter grabs a harsh peak. |
| Limit release | How fast it lets go. Too fast can sound lispy; too slow can dull the next word. |
| Lookahead | How far ahead the limiter listens, so it can catch peaks before they happen. |
| Saturation | Soft, density-adding saturation on the top end only. |
| Detection | Each side: left and right are limited separately. Linked: both sides move together (keeps the stereo image steady). |
| Shelf shape | Gentle, Medium or Steep: how the lift and the limiter's cut rise from their starting frequency. Steep adds a small bump right at the corner. |
| Limiter trigger | **Brightness** (default): the limiter reacts to treble that's too loud compared with the body of the sound, so it works the same at any input level, even on quiet, very bright material. **Level**: the limiter reacts to how loud the treble is in absolute terms, so it needs a hotter input. The lift follows the same choice. |

When you change any of these, the panel says **Custom** and shows **Revert to mode**, which puts the mode's recipe back. Your edits are saved with the session.

## Meters

- **AIR ADDED**: how much lift is being applied right now (dB).
- **BRIGHT**: how loud the treble is compared with the body of the sound (dB). The blue marker is the limiter's threshold, set by SMOOTH; segments past it light blue, and that's where the limiter acts. In Level mode this meter shows **HF LEVEL** (dBFS) instead.
- **LIMIT GR**: how much the limiter is cutting the top end (dB).
- **OUT**: output peak level (dBFS).

## Good to know

- Airlift has 5 ms of latency (for the lookahead). Your DAW compensates for it automatically.
- On an already-bright source, AIR does little: the lift is for the dull parts. The limiter does the taming.
- Works in mono and stereo.

## Sending feedback

Tell Charles which mode, which source, what you expected and what you heard. A screenshot of the window (with ADVANCED open if you changed anything) helps a lot.
