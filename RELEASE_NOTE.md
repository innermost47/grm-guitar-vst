# GRM Guitar 0.4.3: a real speaker, and Punch

This release rebuilds the end of the amplifier: the speaker, its cabinet and the microphone in front of it are now
solved from physics, and the power tubes feel the speaker they push into. A new Punch control gives each guitar the
fullness it has on stage, without an extra plugin. And presets now remember everything, your tuning first.

## The cabinet

- **The speaker's cone breaks up.** A guitar speaker's paper cone does not move as one piece: above a few hundred
  hertz it bends into many modes, which is what gives guitar speakers their peaks and dips and their bite around
  2.5 to 3 kHz. The cabinet is now computed from that cone, its voice coil, its dust cap and the box around it,
  instead of a few filters.
- **The microphone's place matters.** The close microphone hears every point of the cone. Move it from the dust cap
  towards the edge (Amp tab, "Mic: centre to edge") and the peaks and dips move with it, as they do in a studio: the
  upper mids soften towards the edge.
- **The microphone is right against the grille**, with the full low end a close microphone gets (the proximity
  effect).
- **The box resonates**: its standing waves, from its inner size, add their small bumps in the low mids.
- Checked against published measurements of Celestion speakers and against a real close-miked 4x12: flat to about
  5 kHz, then the steep fall that takes the fizz off a distorted amplifier.

## The power amplifier and the speaker

- **The tubes push into the speaker's real impedance**, not into a resistor: its resonance and its voice coil come
  through the amplifier, a little with negative feedback, a lot without it. High-gain sounds get fuller lows and a
  bit more presence.

## Punch

- **New: Punch** (Room & output tab, off by default). A guitar sounds full on stage because it is loud there, and
  the ear hears the lows better the louder a sound plays. Punch lends your guitar the balance the ear gives it on
  stage, plus a gentle compressor that breathes with the song's tempo: the peaks stay where they were, the body
  between them comes up. No need for a compressor and an equaliser on each output anymore.

## Presets

- **Presets now keep everything.** Your Custom tuning (each open string's note), your string set, your scale length
  and three of the player's settings (the bar's accents, Imperfection, palm against the accents) were not saved in a
  preset. They are now. The same fix applies when you duplicate a guitar, and when deleting a guitar moves the next
  ones up.
- **New factory preset: "Djent, G# baritone"**: tuned to G#, on a 770 mm scale with 11-49 strings, two pickups, the
  pedal as a boost in front of the high-gain amplifier.

## For existing projects

Projects open as they were saved. Electric sounds through the amplifier change on purpose: the new cabinet and the
speaker's load are the sound of this release. Punch is off, so nothing else moves. A preset you saved before this
version did not hold your tuning: tune the guitar again and save the preset once more.

## For developers

- New tests: `test_punch`, and checks of the cone, the microphone, the cabinet's standing waves and the speaker's
  load in `test_amp`. A test now compares the settings a preset carries with the parameters the plugin really
  builds. `ctest` runs 18 suites.
- `tools/djent_probe.cpp`, `tools/ltas_compare.py` and `tools/precab_compare.py` compare a render with a reference
  recording, with or without the cabinets.
