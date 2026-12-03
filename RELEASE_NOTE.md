# GRM Guitar 0.5.0: the left hand plays

Until now only the right hand played: every note was a stroke of the pick. This release gives the fretting hand its
voice: hammer-ons, pull-offs, taps, slides, bends, vibratos and harmonics, pinched ones included. Write them in the
roll from a new palette, or play them live from your keyboard, with its wheels and keyswitches.

## Articulations

- **Hammer-ons, pull-offs and taps.** A hammered note is born from a finger slamming onto the string while the note
  before still rings; a pull-off plucks the string as the finger leaves it; a tap hammers a silent string. None of
  them is a stroke of the pick, and they sound like it: softer, rounder, joined to the note before.
- **Slides** go fret by fret: each fret wire stops the string in turn, as on a real neck, with the squeak of the
  finger on wound strings. A slide with no note before it comes from a few frets below.
- **Bends** raise the whole string, every overtone with it, as its tension rises. How far a finger can push depends
  on where it is: near the nut its strength is the limit, higher up the room left on the fingerboard. A bend you
  write past that is held where the finger stops.
- **Vibrato**: on steel strings the finger rocks the note above its pitch (it can only push the string aside); on
  nylon it rolls along the string and the note goes around its pitch, as classical players do.

## Harmonics

- **Touched harmonics**: a finger lightly on the string as it is struck, over the 12th fret for the octave, the 7th,
  the 5th... Natural on an open string, artificial on a fretted note.
- **Pinched harmonics**: the thumb touches the string just after the pick, and the note screams. The harmonic is the
  one whose node is nearest where the pick falls, as with a real pick, or one you choose.

## The roll's palette

- **A new column of tools on the roll's left**: Pick, Legato, Slide, Bend, Vibrato, Harmonic, Pinched harmonic. A
  tool changes the selected notes, or the notes you write next when nothing is selected. Click a lit tool again to
  choose how much (bend up, bend and release, pre-bend and release, from half a tone to two tones; light, wide or very
  wide vibrato; which harmonic) or to switch it off.
- **The notes show it as a tablature does**: h, p or t over a slur, a slash for a slide, an arrow and its amount for
  a bend, a wave for a vibrato, <5> and 5 PH for the harmonics.

## Playing live

- **Hammer-ons by velocity.** Play a key softly over a held note and it is hammered on its string, not struck;
  release it and the finger lifts back to the held note: trills come by themselves. A soft chord stays a chord.
  Set the velocity in the Attack & palm tab ("Hammer-on at or under velocity", 0 turns it off).
- **The pitch wheel bends** the notes you hold, upwards only as a finger does, as far as a finger could ("Pitch
  wheel range", up to two tones). **The modulation wheel** gives them a vibrato.
- **Keyswitches**, below any guitar, choose the style of the notes that follow: C-1 Sustain, C#-1 Palm mute, D-1
  Dead notes, D#-1 Legato, E-1 Slide (the finger slides to each new key), F-1 Pinched harmonic, F#-1 Harmonic (the
  key's pitch, played as the octave harmonic of the note an octave below).

## For existing projects

Projects and songs open as they were saved, and sound the same: every note in them is still struck. A song saved by
this version keeps its articulations; an older version opens it with plain notes.

## For developers

- The left hand's gestures are shared by the roll and live playing (`core/fretting_hand.hpp`); the strings retune
  continuously for bends and vibratos and take a finger's touch for harmonics (`core/voice.hpp`); the reach of a
  bend is a GRM network (`bend_network`).
- New tests: `test_articulations`, `test_live_expression`, `test_harmonics`, `test_roll_tools`. `ctest` runs 22
  suites.
