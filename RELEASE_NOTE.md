# GRM Guitar 0.7.0: volume and tone knobs, truer pickups, fretted notes that breathe

This release works on what the electric guitar sends to the amplifier, and on the pitch of every fretted note.

## Volume and tone knobs

- **Guitar volume** and **Guitar tone** (0 to 10, at the bottom of the Sensor tab, with a magnetic pickup) are the
  knobs of a real guitar. The whole passive circuit is modelled: the pickups, 250 k pots for single coils and 500 k
  for humbuckers, a 22 nF tone capacitor, the cable and the amplifier's input.
- Roll the volume back a little and the pickup loses its presence before its level: a crunching amplifier cleans
  up, as it does with a real guitar. Roll the tone off and the sound darkens down to a low, vocal resonance.
- Both knobs are live: turn them or automate them while playing, with no clicks.
- With three pickups (HSS), the in-between selector positions now join the pickups in parallel, as a real selector
  does, instead of mixing them.

## Pickups

- **Humbucker, hot** is now modelled on a Seymour Duncan JB: it sounds darker and thicker than before, closer to a
  real high-output humbucker, and fizzes much less into a distorted amplifier.
- New **Humbucker, vintage (PAF)**: lower output and more open highs, between the hot humbucker and the single coil.

## Fretted notes

- A fretted note is now a little sharp, as on a real guitar: the finger stretches the string down behind its fret.
  The guitar is set up like a real one (its 12th fret in tune), so the first frets stay slightly sharp and chords
  come out slightly impure.
- With Human feel on, the hand squeezes each note a little differently.
- New **Fretting pressure** slider (Player tab): a light touch stays closer to pitch, a heavy hand bends notes sharp.
- Fixed: on the acoustic guitar some notes rang up to 60 cents out of tune; they now ring at their fret's pitch.

## Good to know

- Sessions that use the hot humbucker will sound darker than before: try the new vintage humbucker if you liked the
  old, brighter sound.
- macOS builds are not notarised: the first time, right-click the plugin or the app and choose Open, or allow it in
  System Settings > Privacy & Security.
