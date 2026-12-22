# GRM Guitar

A guitar instrument (VST3 and standalone, built with JUCE) where every part of the sound and of the playing is a
GRM network: the strings, the attack, the palm, the fingers on the frets, the player's two hands, the body, the
pickups and the room. Several guitars in one plugin, a guitar roll that knows a guitar has six strings, and hands
that refuse what no guitarist can play. Free software under the AGPL-3.0 (JUCE 8 is itself available under the
AGPL-3.0).

Curious how it works, want to add a feature, or build your own instrument on the same engine? Read the
**[developer documentation](docs/README.md)**.

## Featured on

- [Bedroom Producers Blog](https://bedroomproducersblog.com/2026/11/24/innermost47-grm-guitar/)
- [SoundShockAudio](https://soundshockaudio.com/grm-guitar/)
- [project of napskint](https://projectofnapskint.com/grm-guitar/) (in Japanese)

Thank you to all three for taking the time to try it and write about it.

![GRM Guitar playing Patio de luz](docs/screenshot.png)

## Start a song

A fresh instance opens with one guitar and four empty bars in 4/4. The standalone tempo starts at
120 bpm. In a DAW the host supplies the tempo. Click a string in the grid to write a note and use the
mouse wheel over it to change the fret. Opening a saved project restores its music.

Click **Browse demo songs** in the empty mixer or open the **Song** menu with the music notes button
above the roll. Each command asks for confirmation. Cancel leaves the song untouched and one Undo
restores the previous patterns, sounds, mix and standalone tempo.

- **New Song** starts over with one default guitar, a fresh mix and an empty pattern.
- **Reset All Patterns** clears notes, strums, Feel edits and arrangements from every guitar. Each
  guitar gets one empty four-bar pattern in 4/4. Sounds and mixer settings stay in place. Standalone
  tempo returns to 120 BPM. In a DAW, the host still controls playback tempo.
- Choose a piece under **Demo songs** to load its instruments, patterns and standalone tempo.

**Patio de luz** is a flamenco duet for two nylon-string guitars.
Both guitars are picked close to the bridge. The rhythm guitar sits 32% left and the melody 32% right. Both use Church with Painted brick
and the listener at 0.3 m. Six twelve-beat cycles at 184 bpm each have their own Force, Timing
and Palm curves. Double-click a curve to explore the phrasing. Choose **Patio de luz** again from the Song menu to restore the original.

## User Guide

[https://lab.anthony-charretier.fr/en/instruments/grm-guitar/docs/](https://lab.anthony-charretier.fr/en/instruments/grm-guitar/docs/)

## Tracks composed with GRM Guitar

- [In Love](https://anthony-charretier.fr/post.php?slug=in-love) (mixing GRM Guitar with [GRM Hand Pan](https://github.com/innermost47/grm-hand-pan) and [GRM Monolith](https://github.com/innermost47/grm-monolith))
- [Sacred Places](https://anthony-charretier.fr/post.php?slug=sacred-places) (mixing GRM Guitar with [GRM Hand Pan](https://github.com/innermost47/grm-hand-pan) and [GRM Monolith](https://github.com/innermost47/grm-monolith))
- [First Snow](https://anthony-charretier.fr/post.php?slug=first-snow) (mixing GRM Guitar with [GRM Hand Pan](https://github.com/innermost47/grm-hand-pan) and [GRM Monolith](https://github.com/innermost47/grm-monolith))
- [Eternal Gazes](https://anthony-charretier.fr/post.php?slug=eternal-gazes) (mixing GRM Guitar with [GRM Hand Pan](https://github.com/innermost47/grm-hand-pan) and [GRM Monolith](https://github.com/innermost47/grm-monolith))
- [Leave That Place](https://anthony-charretier.fr/post.php?slug=leave-that-place)
- [Mind In The Machine](https://anthony-charretier.fr/post.php?slug=mind-in-the-machine)
- [Behind The Curtains](https://anthony-charretier.fr/post.php?slug=behind-the-curtains)
- [A New Path To Trace](https://anthony-charretier.fr/post.php?slug=a-new-path-to-trace)
- [Trembling Hands](https://anthony-charretier.fr/post.php?slug=trembling-hands)
- [His Own Story](https://anthony-charretier.fr/post.php?slug=his-own-story)

## Video demo

[![Two GRM Guitars (E Minor Acoustic Folk) - GRM Guitar VST](https://img.youtube.com/vi/7v2AkI0Y064/maxresdefault.jpg)](https://www.youtube.com/watch?v=7v2AkI0Y064)

## The GRM family

- **[grm-hand-pan](https://github.com/innermost47/grm-hand-pan)**: a handpan VST3 / standalone plugin solved
  from published acoustic and biomechanical measurements rather than samples, complete with its own two-hand
  sequencer (**Hand Pan Roll**), pattern banks and song arranger.
- **[grm-monolith](https://github.com/innermost47/grm-monolith)**: Four vibrating bodies, each struck, plucked, 
  bowed, blown or sung, ring together in a room. Every body is made of a real material and obeys its own laws; 
  a GRM network solves its fundamental, its impedance and how much energy it shares with the others. 
  No samples, no factory sounds: drums, snares, mallets, bells, strings, winds, voices and deep pads 
  are yours to build from the same physics.
- **[grm-core](https://github.com/innermost47/grm-core)**: the Global Relational Model, the research it comes
  from, its tests and the equation found between the data. The guitar was first written there as a Python proof of
  concept (`grm_guitar.py`); this plugin is the product.
- **[cppgrm](https://github.com/innermost47/cppgrm)**: the GRM engine of this plugin, one C++17 header with no
  dependency, fetched by CMake. Build your own instrument on it: see
  [Your own plugin with cppgrm](docs/your-own-plugin.md).
- **[pygrm](https://pypi.org/project/pygrm/)** (`pip install pygrm`): the GRM engine as a Python package, to solve
  your own networks. cppgrm is the same algorithm, step by step, and gives the same numbers.

A GRM network is a set of quantities (nodes) tied by relations, some of them measured, with their uncertainties.
The network finds every value that agrees with all the relations at once. Here the measured quantities come from
the literature on guitars (string losses, wood, pickups, hands): see [Sources](#sources), and
[The GRM in practice](docs/grm.md) for a network in code.

## The sound

- **Strings.** Real string sets (nickel 9-42, 10-46, 11-49; phosphor bronze 11-52, 12-53; 80/20 bronze 12-53;
  nylon normal and hard tension), each string with its maker's gauge and weight, on a **scale length** from 550 to
  770 mm. **Automatic** picks nickel under a magnetic pickup and bronze otherwise. Each string at each fret is a
  network: tuning, tension, inharmonicity (the stiffness of its core; nylon stiffens under tension). The tension of
  each string is shown, with a warning when a string is too slack. In the engine, each string is a bank of up to 80
  modes pushing on the bridge.
- **Tunings**: standard, half step down, drop D, DADGAD, open G, open D, or **Custom**, each open string its own note from
  C1 to E5.
- **How long each partial rings** comes from what the string is made of and the air around it: the air's losses
  computed from the gauge and mass (Valette), the material's internal losses measured on real strings (Woodhouse
  2012). The low partials ring longest, the high ones go first; nylon loses its highs sooner than steel. **String
  age** moves the strings from new to played (played wound strings get duller).
- **The neck** takes its share of the energy and has its own resonances: a few notes die sooner, the dead spots of
  a real neck (Paté et al. 2014).
- **Attack.** Pick or fingers, force, pluck point, pick thickness: the attack network gives the shape the string
  leaves the pick with.
- **Palm.** The exact modes of a string under a strip of skin, at the palm's place and pressure. The pressure acts
  progressively from a light touch to a full mute; when the palm lands, the strings ringing under it get the
  palm network's own damping.
- **Body.** The air cavity coupled to the top (Helmholtz), the top's modes, the bridge, the radiation. The top
  carries its braces and the bridge (a top weighs about 200 g with them) and every mode has the measured Q (about
  50). **Wood**: 8 species with their density and stiffness (Wood Handbook), and the piece's density against its
  species' average. **Body: solid to hollow**: from a flat-top acoustic to a solid body (no cavity, a 44.5 mm slab).
- **Sensor.** A **microphone** (body and room), a **magnetic pickup** (it listens to a short stretch of string over
  its poles, a humbucker through its two coils; the closer the string to the poles, the more it pulls the sound, from
  the measured flux of a real magnet; it hears only what is magnetic in a string: nylon is silent under it, a
  bronze-wound string much quieter than a nickel one; a 1970s single coil, a hot humbucker or a vintage one, measured
  values; **pickup height** from 1.5 to 8 mm), **three
  magnetic pickups (HSS)** — bridge, middle and neck, each with its own on/off switch, the bridge splittable from
  humbucker to single coil: every classic selector position, from the bridge alone to the neck alone and back through
  the in-between combinations, the pickups joined in parallel as a real selector does — or a **piezo** under the
  saddle (the force on the bridge). Then the guitar's own circuit: the **volume** and **tone** knobs (250 k pots
  for single coils, 500 k for humbuckers, a 22 nF tone capacitor), the cable and the amplifier's input, solved as
  the real circuit: the volume rolled back loses the pickup's presence before its level and cleans up a crunching
  amplifier, the tone rolled off darkens it down to a low, vocal resonance.
- **Room.** Reverberation by band, critical distance, image sources, a tail per ear. Guitars in the same room
  going to the same output share one room (it costs as much as the strings), each one standing where it wants in
  it: the **listener's distance** moves the direct sound (its way to the ears) and the level of the room against
  it (the direct sound falls as 1 / r, the reverberation stays), smoothly, while the guitar plays.
- **Sympathetic strings.** The strings nobody plays answer the others through the bridge.
- **Amplifier.** A whole rig behind the magnetic pickups, its circuits solved by GRM networks: an overdrive pedal
  (op-amp gain above its corner, soft diode clipping), clean and lead channels to blend, each a voicing (American
  Clean, British Crunch, British Lead, Modern High Gain) of cascaded 12AX7 stages that share their supply (operating
  points, curves on their load lines, grid conduction and blocking, cathode and coupling corners, thermal noise),
  the exact tone stack of its circuit, a push-pull power stage (sag, negative feedback with presence and resonance)
  pushing into the speaker's real impedance (its resonance and its coil's inductance come through, the more so as
  the feedback is weak, as measured by Zollner),
  a cabinet and a close microphone, and a noise gate keyed by the guitar. The cabinet is solved, not sampled: the
  box from its speaker's Thiele-Small parameters and its inner sizes (its standing waves), the voice coil's
  impedance, and the paper cone breaking up into its bending modes (its ring frequency from the paper, the lowest
  modes measured on a 12" Celestion); the microphone, an inch from the grille between the dust cap and the cone's
  edge, hears every point of the cone through the Rayleigh integral, so moving it moves the peaks and dips.
  Four times oversampled.
- **Punch** (Room & output tab, off by default): a guitar on stage sounds full because it is loud there, and the
  ear hears the lows better the louder a sound plays. Punch lends the guitar, heard at a mix's level, the balance
  the ear gives it on stage (the difference between two equal-loudness contours of ISO 226:2003), and a compressor
  whose release breathes with the song's tempo: the peaks stay where they were, the body between them rises. No
  extra plugin needed on each output.
- **Acoustic Feedback (Larsen).** Real-time closed-loop acoustic coupling between the virtual speaker and the strings. Sound travels through virtual air ($d/c$), exciting the string modes to create natural, self-sustaining singing feedback that responds dynamically to distance, palm mutes, and selectable harmonic targets.

## Presets

A preset stores the selected guitar's sound, including tuning, strings, player, effects and room.
Loading one leaves the patterns and mixer strip alone. The menu above the settings groups factory
sounds under **Acoustic** and **Electric** and personal presets under **Custom**. Factory presets
can be used as starting points. Their names are reserved and they cannot be overwritten, renamed or deleted.

A `*` beside the name means the guitar's sound differs from the saved preset. Restoring the original
values clears it, including through Undo. Mixer changes and pattern edits leave the mark alone.

- Click the disk and choose **Save** to create a custom preset from a factory sound. Factory names are protected.
- To update a custom preset, leave its name unchanged and choose **Save**.
- Click the disk, change the name and press **Enter** or click **Rename**. The old name disappears
  from the menu and the preset folder. The stored sound
  stays the same and any unsaved edits keep their `*`.
- Choose **Save copy** instead to save the edited sound under the new name and keep the original.
- Click the bin to delete a custom preset after confirmation. Guitars keep their sound.

Custom presets are shared across projects and hosts. Their files live in
the plugin's folder (`%APPDATA%\GRM Guitar\Presets`, `~/Library/Application Support/GRM Guitar/Presets`,
`~/.config/GRM Guitar/Presets`). Settings omitted from a preset return to their defaults.

## The player

- **Notes ring as long as the hands let them.** An open string rings until it is played again; a fretted note
  rings until its string is played again or until the left hand needs that finger elsewhere. The roll draws what
  rings as a fading trail. Each note can instead **stop at its end** (the finger lifts) or be **muted with the
  hand** (a flat hand stops it and the strings beside it). **Hand stops** (Alt+click, on the grid's steps or
  between them) stop every string at that moment.
- **The hands are constraints** (`core/playability.hpp`). The left hand has four fingers (the thumb can take the
  low E); a barre is one finger; the stretch is a GRM network (fingertips behind their frets against the hand's
  natural spread). A pick cannot jump a string; the fingers can, five at most. One hand cannot strum and pick
  single notes at the same moment. The roll refuses an edit no guitarist can play, says why, and **greys the
  places the hand cannot reach** with the fret being written.
- **The right hand.** A strum spreads across the strings as measured guitarists' do (about 8 to 11 ms from string
  to string at slow tempos, the later strings a little softer), and the beat lands on the B and G strings, so a
  downstroke starts just before it. Chords written as notes on the roll are strummed with the same gesture as the
  Strums lane. Single notes are picked down and up; with the fingers, a pinch (the thumb slightly first).
- **A groove.** The player stresses the bar as its meter asks, plays each place of the bar its own way bar after
  bar, lets its tempo and energy breathe slowly, and keeps the small error of every gesture: successive strokes
  lean early and late as measured musicians' do, not as random noise. One network weighs these aims against the
  arm's continuity (a pendulum does not jump).
- **The arm** swings, tires on long runs, comes back fresh after a rest. **Human feel** and **Looseness** set how
  far the player strays from the grid (timing, force, pluck point); **New take** plays the same roll again with
  other imprecisions.
- **Imperfection**: a neighbouring string brushed, a last string missed, a string choking under a slipping finger.
- **The hand on a ringing string.** A palm or a hand lands on a string over a few milliseconds instead of cutting
  it: a palm keeps the bass and takes the middle (its thud); when it leaves, the note opens up again. Palm-muted
  strokes in a row keep the palm down between them.
- **The fingers on the frets** lift, land and slide on wound strings (finger noises). A fretted note is a little
  sharp, as on a real guitar: the finger stretches the string down behind its fret (Varieschi & Gower's measurements),
  on a guitar set up with its 12th fret in tune; the human player squeezes each note a little differently, and
  **Fretting pressure** (Player tab) sets how hard the hand presses.
- **The left hand plays too.** A **hammer-on** slams a finger onto the string while the note before rings, a
  **pull-off** plucks it as the finger leaves, a **tap** hammers a silent string; none of them is a stroke of the
  pick. A **slide** goes fret by fret, each fret wire stopping the string in turn, with its squeak on wound strings.
  A **bend** raises every mode of the string with its tension, as far as a finger can push it there (a network: the
  finger's force near the nut, the room on the fingerboard higher up); a **vibrato** rocks the note above it on
  steel strings, around it on nylon (the finger pulls along the string).
- **Harmonics.** A finger lightly on a node lets only the harmonics that have a node there ring (the octave over the
  12th fret, natural on an open string, artificial on a fretted note). A **pinched harmonic**: the thumb touches the
  string just after the pick, on the node of the harmonic nearest where the pick falls, and the note screams.

## The guitar roll

One lane per string (string 1 on top, as in a tablature) and a lane of strums.

- **Notes**: click a lane to write one (the fret of the "brush", heard as it is written: "Hear the notes written"),
  drag to set its length; a new note stops before the next one on its string. Drag its edges to resize it from the
  right or from the left, **drag its top or bottom edge over other strings** to write the same note on them (a
  barre, a chord shape; then give each its own fret). Wheel, digits or +/- change the fret; X makes a **dead note**
  (the finger only rests on the string); P palm mute.
- **Articulations**: the palette on the roll's left: **Pick**, **Legato** (hammer-on or pull-off), **Slide**,
  **Bend**, **Vibrato**, **Harmonic**, **Tap** and **Pinched harmonic**. A tool changes the selected notes or, when none is,
  the notes written next; clicked again, it opens its amounts (a bend up, bent and released, or pre-bent, from half
  a tone to two tones; a light, wide or very wide vibrato; which harmonic) and Off. The notes show them as a
  tablature does: h, p or t over a slur, / or \ for a slide, an arrow and its amount for a bend, a wave for a
  vibrato, <5> and 5 PH for the harmonics.
  **Tap** starts a fretted note independently, even after a dead note or another tap. Taps can skip strings.
  Select a destination note to check **Legato**. It dims if the previous string contact is missing or the
  stretch exceeds the hand's reach. For a position shift, use **Slide**. The finger crosses individual frets
  and excites the string as it moves. See [Fretted gestures](docs/fretted-gestures.md) for examples and sources.
- **Strums**: a chord shape swept down or up. **Chords**: every root with its sharp and flat names, 16 kinds
  (major, minor, 7, m7, maj7, 6, m6, sus2, sus4, add9, 9, power, dim, aug, m7b5, dim7). The shapes are not written by
  hand: the left-hand network chooses the easiest playable one for the guitar's tuning (the usual open shapes stay
  in standard tuning). Click a strum or edit it to reuse its shape. **Next** under the neck shows the chord
  for the next strum or fill. Changing **Key** sets the pattern's harmony and suggests its tonic chord.
  The speaker button previews notes and strums when placed.
- **Fill strums / Fill arpeggio**: over the selection (any length) or over the bars from the current one. The
  chords already written there are kept: the pattern only gives the rhythm (select held notes and fill strums to
  strum them).
- **Right click**: fret, ending, dynamics, palm, dead note, chord (by root and kind), transpose, **harmonize** (a
  third, fourth, fifth, sixth or octave above, a third or sixth below, in the pattern's **key and scale**: the new
  note goes where the hand can play it), **copy to guitar** (one or all the others), copy, paste, delete.
- **Loop**: two flags in the ruler. Writing past the end does not change the length or the loop; pulling the end
  flag past the end makes the song longer.
- Multiple selection (Ctrl+click, Ctrl or Shift+drag a rectangle, Ctrl+A), copy, cut, paste, duplicate (also
  between two instances), undo, arrows, Ctrl+wheel zoom, Space to play or stop in the standalone editor outside text entry and dialogs. The roll follows the playhead or not
  ("Follow playhead").

## Undo and redo

One history for the whole plugin (**Ctrl+Z**, **Ctrl+Shift+Z** or **Ctrl+Y**, whichever panel has the focus): the
roll's notes, the Feel lanes, every knob, button and menu of the sidebar and the mixer (a drag is one step), the
presets, adding or deleting a pattern, adding, duplicating or removing a guitar, and opening a tablature. Undoing
goes back to where the edit was made (the guitar, the pattern). Automation from the host is never recorded; only
loading a session clears the history.

## The Feel lanes

The four lanes below the roll follow **Snap**, from quarters to thirty-seconds, including eighth
and sixteenth triplets. Switching the viewing grid preserves finer edits. Drawing replaces the
interval under the edited step.
- **Force**, **Timing** and **Palm** control accents, timing and palm contact. Draw in notches or
  hold Shift to draw freely. The player follows a smooth curve through the steps.
- **Pick** controls notes and strums. Drag above the centre for a downstroke or below for an upstroke.
  New patterns alternate gently every sixteenth.
  Moving farther from the centre increases the angle. Halfway to either edge uses the instrument's
  configured angle. The centre follows the arm automatically. Right-click the Pick lane for Arm, Alternate,
  All down or All up. Alternate writes gentle down and up strokes on the selected steps or the
  whole pattern, starting down and skipping finger passages.
- **Right-click any Feel lane** to choose **Pick**, **Fingers** or **Guitar setting**. Selected steps
  on that lane take priority, followed by the time span of selected notes and strums. With no selection,
  right-click a bar to change that bar or the lane name to change the pattern. The menu shows the scope.
  The menu reopens on the explicit choice even when it matches the guitar setting.
  Notes and strums use the technique at their start. Finger passages ignore stored angles and show a
  subdued line. Switching back to Pick restores the angles. The whole Pick lane dims for an all-finger part.
- Edited as the roll's notes: Ctrl+drag draws a lasso (Ctrl+Shift adds), Ctrl+click adds or removes a step, Ctrl+drag
  a selected step moves the selection (by steps and notches); copy, cut, paste (where the marker shows, past the
  pattern's end too), duplicate, undo and redo (Ctrl+Z, Ctrl+Shift+Z, Ctrl+Y).
- Notes copied, pasted or duplicated on the roll take the Feel steps under them along.
  Deleting notes or strums clears Force, Timing and Palm and restores gentle alternate picking on
  vacated steps. Shared steps keep their settings. Removing the last event resets all four lanes.
- **Feel presets** drawn from the pattern's signature: Natural, Backbeat, Offbeat, Gallop, Waltz, Flat. Odd
  signatures are grouped (7/4 as 2+2+3, 3+2+2...), set in the transport bar.
- **Clone** repeats a bar or selection. **Variation** reshapes the weaker strokes along a continuous curve.
- **Click a lane name** to open its curve editor. The curve icon beside Variation opens complete
  performance profiles. Pick a range, preview it during playback and use **Apply** for a single undoable
  edit. **Cancel** or Escape leaves the pattern untouched. In a plug-in, start the host transport.
- **Palm example.** Choose Tighten for a progressive mute, adjust Start, End and Curve, then try
  Follow Force with Link at −100% to open the accents and damp the quieter hits. A generated Palm curve
  controls the full pressure range, including muted strums. Untouched legacy steps retain light contact
  and their original mute flags.
- Select steps or a passage of notes or strums to limit the edit to that time range on the current grid.
  Double-click a generated region to reopen its settings and see the curve with its manual edits.
  **Reset manual edits** clears those overrides when applying a new curve.
- **Source** keeps lanes connected. Positive links follow the source and negative links invert it.
  Editing the source updates linked curves while preserving manual edits. Circular links are blocked.
  Pick uses angle magnitude for linking and keeps the direction chosen by the picking shape.
  **Bake** keeps the displayed values and removes the generator and its link in the chosen range.
- **Variation** adds smooth movement. **Next phrase** advances its phase by one bar. On repeated playback,
  the gesture continues to vary attack gain and pick angle slightly. Starting again reproduces the gesture.
  The separate Human Feel and New take controls remain available.
- **Save** stores a named generator recipe in the local Feel library, separate from the pattern.
  Recall it on a different range or grid. The written steps travel with the project.
- **Palm against the accents** (Player tab): the harder a stroke, the less palm, or the other way round.

## Patterns

Each guitar has up to 24 patterns (New, Duplicate, Delete, Copy, Paste). **MIDI keys** chooses what the keyboard
does:
- **Play notes**: a key plays a note on the guitar (on the string that plays it lowest on the neck, or channel =
  string). Played with expression:
  - a soft key over one held note is a **hammer-on** or a **pull-off** on its string ("Hammer-on at or under
    velocity", Attack & palm tab); releasing it lifts the finger back to the held note, a trill;
  - the **pitch wheel** bends the notes held, only upwards as a finger does, as far as it can reach ("Pitch wheel
    range"); the **modulation wheel** gives them a vibrato;
  - **keyswitches** below any guitar choose the style of what follows: C-1 Sustain, C#-1 Palm mute, D-1 Dead notes,
    D#-1 Legato, E-1 Slide (fret by fret to the next key), F-1 Pinched harmonic, F#-1 Harmonic (the key's pitch, as
    the octave harmonic of the note an octave below).
- **Play patterns**: C1 plays pattern 1, C#1 pattern 2... The pattern plays its loop from the key, looped while the
  key is held, on every guitar that has it (a scene), or only on the guitar of the MIDI channel ("MIDI to guitars:
  Channel = guitar"). Write the arrangement with the host's piano roll; the notes of the pattern before end as they
  were written.

## Tablatures

**Open a Guitar Pro tab** (`.gp3`, `.gp4`, `.gp5`; TuxGuitar saves `.gp5` too) with the button at the top of the
sidebar. A dialog tells what it gives and what it leaves out before anything changes.
- Each six-string guitar track becomes a guitar (up to 8) with its tuning: one of the list when it has one, Custom
  otherwise; a capo is played as it sounds. The guitars already there keep their sound; bass and drums are left out.
- The song is played through (its repeats unfolded, each pass taking its ending) and cut into patterns where a
  section, a signature, a tempo, a repeat or an ending starts; a section played or written again is one pattern.
  Bars of odd eighths are joined in pairs (two bars of 7/8 are one bar of 7 quarters).
- Hammer-ons and pull-offs, taps, slides, bends, vibratos, natural, artificial, tapped and pinched harmonics, palm muting,
  dead and ghost notes, accents, let ring, staccato, ties and strums' directions come with the notes.
- Each guitar keeps its **arrangement**, the order its patterns play in through the song: saved with the session, it
  follows the patterns when one is added or deleted. The arrangement view to come will show and edit it.

## Several guitars

Up to 8 guitars in one plugin, each with its own settings, patterns, player and mixer strip. Right-click a guitar's
mixer strip to **duplicate** it (the copy comes right after it) or delete it.
- **Mixer**: gain (dB), level with graduated faders, pan, mute, solo, a level meter, and the output: the main one
  or the guitar's own (enable "Guitar 1" to "Guitar 8" in the host to put each guitar on its own channel with its
  own effects). A **master** strip for the main output stays in place while the guitars' strips scroll.
- **The other guitars, faint, behind the roll**, with the name of each note and of each chord where it changes, in
  their colour ("Other guitars"). A shorter pattern is drawn as many times as it repeats under a longer one.
- The **transport bar** shows where the pattern is and where the whole song is (in bars and in minutes), the
  tempo and play / stop (standalone), the pattern's signature and grouping, the loop and the roll following the
  playhead. The standalone app remembers full screen and the last window size and position across launches.
  Leave full screen to return to the previous window. If that display is disconnected, the window fits on
  the primary display. Plug-in windows keep their project settings.
- Sessions of 0.2.0 open as one guitar, as they were: guitar 1 keeps every parameter of the one-guitar versions.

## Architecture

The GRM networks are solved in a background thread when a setting or the roll changes, never in the audio
callback; the audio thread only plays their results (banks of modes, convolutions, the amplifier), handed over
without locks or allocation.

- `core/`, `models/`, `constants/`: the networks, their data with its sources, and the real-time engine, in plain
  C++17 without JUCE (tested and rendered offline).
- `plugin/`: the JUCE plugin: parameters, guitars, solver thread, interface.

The whole story, with diagrams and examples, is in the **[developer documentation](docs/README.md)**:
[the GRM in practice](docs/grm.md), [architecture](docs/architecture.md), [contributing](docs/contributing.md)
and [your own plugin with cppgrm](docs/your-own-plugin.md).

## Tests

Configure with `-DGRMG_BUILD_TESTS=ON`. `ctest` runs the first thirty-two:
- `test_core`: 210 checks that the C++ GRM gives the same numbers as the Python one (values to 1e-9).
- `test_physics`: 140 checks of the networks (body, bridge, room, palm, finger, action, player, strum, string
  losses, loaded top, the listener's distance) and of one string's sound against the proof of concept.
- `test_play`: 79 checks of the playing (hands, sweep, pinch, muscle, picking, palm, loop flags, ringing, endings,
  hand stops, chords on every tuning, scales, fills, dead notes, endings across a pattern change (only the ringing
  note's ending is carried, a string played again forgets it), legato on one
  string, the string's two planes, the hard attack: frets, pick push and scrape, pitch glide).
- `test_amp`: 50 checks of the amplifier (operating points, tone stacks against their H(s), cabinet, the cone's
  breakup and the microphone's place, the box's standing waves, the speaker's impedance loading the power stage,
  clean and high
  gain, compression, aliasing, hiss and gate, presence, the overdrive's tight lows) and of the most violent larsen
  held for 25 s, with and without the amplifier.
- `test_punch`: 10 checks of Punch (the ISO 226 contours, the stage's balance, untouched at 0, the peaks kept and
  the body raised, the release following the tempo).
- `test_pickup`: 44 checks of the magnetic pickups (the poles' window, the humbucker's two coils, the flux against
  the string's distance, what a string's material gives them, each pickup's circuit in its published range).
- `test_guitar_circuit`: 12 checks of the guitar's circuit (the sampled circuit against the same circuit solved by
  hand, knobs turned and two pickups in parallel; what the volume and tone knobs do; no ringing with a pot at its
  end stop; the tone knob heard through the pickup).
- `test_fretted_intonation`: 15 checks of fretted notes (Varieschi & Gower's measured sharpening, a guitar set up
  with its 12th fret in tune, a harder squeeze sharper, the engine sounding the model's pitch, the body never
  pulling a ringing note far from its fret, the human finger squeezing each note differently).
- `test_strings`: 18 checks of the string sets (tensions against the maker's chart, scale lengths, Automatic, the
  losses of each material against Paté's measured Q, the neck's dead spots, nylon).
- `test_tuning`: 18 checks of the tunings (the list, Custom and its notes, set by a host, each guitar its own,
  sessions saved in Custom, the slack-string warning).
- `test_live_playing`: 22 checks of the player (the bar's accents, the groove from bar to bar, successive timings
  leaning early and late, the measured strum spread, Imperfection, chords on the roll strummed as strums).
- `test_articulations`: 46 checks of the left hand (hammer-on, pull-off and tap not struck, a slide fret by fret on
  its beat, a bend a tone up as heard and held to the finger's reach, a vibrato's rate and none on an open string,
  the roll's text and older songs).
- `test_live_expression`: 22 checks of live playing (keyswitches, a soft key hammered on its string and its trill
  back, a chord staying a chord, a live slide, the pitch wheel's range and reach, the modulation wheel, dead and
  palm-muted keys).
- `test_harmonics`: 14 checks of the harmonics (the touched octave without its fundamental, a pinched harmonic
  standing over its note, the F-1 and F#-1 keyswitches, saved and read back).
- `test_roll_tools`: 30 checks of the articulation palette (what each tool writes, a tool changing only its part,
  the selection or the next notes, one undo per click, another guitar showing its own).
- `test_hand_contact`: 4 checks of a hand on a ringing string (the palm landing and lifting, what it keeps and
  takes).
- `test_feel_lanes`: 60 checks of the Feel lanes (the meter and its groupings, the curve through the steps, the
  presets, a new preset keeping the Timing and Palm lanes, lanes written past the pattern's end, clone, variation,
  mixed grids, gesture profiles and inverse links, palm against the accents, notes copied with the Feel under them, saved and loaded).
- `test_feel_editing`: 54 checks of editing the lanes with a simulated mouse and keyboard (lasso, Ctrl+click,
  moving a selection, undo and redo, copy and paste, preview, curve recall, region editing, curve name focus, menu position and scope, baking and triplet snap).
- `test_guitars`: 35 checks of the empty session, song commands, the demo duet, its mix and undo, duplicating and deleting a guitar (settings, patterns, arrangement and mixer strip
  copied, the guitars after it moved up, the selection) and of a guitar's arrangement (following its patterns, saved
  with the session).
- `test_tabs`: 41 checks of tablatures as guitars and back (sections, repeats unfolded with their endings, the same
  section played again as one pattern, odd eighths joined, ties, capo, natural harmonics, frets past the neck, a
  note across a bar line tied with its bend shared out, each guitar's arrangement written in its order).
- `test_gp_read`: 380 checks of Guitar Pro 3, 4 and 5 files (PyGuitarPro's test files, LGPL-3.0, in
  `tests/fixtures/tabs`): each read to its last byte, its effects, harmonics, slides, ties, voices, strokes,
  signatures, sections, repeats and durations found.
- `test_tab_open`: 12 checks of a tablature opened in the plugin (what the dialog says, the guitars, their tunings
  from the list or Custom, patterns and arrangement, the sound of the guitars already there kept).
- `test_host_resume`: 4 checks of a host that plays patterns from the keys, stops, lets a setting change, then
  plays again (the engine never keeps a pattern the solver has freed).
- `test_standalone_window` runs 8 checks for reopening in full screen, returning to the previous window and recovering
  after a monitor is disconnected.
- `test_modal`: 21 checks of the dialogs and the update check (versions compared as numbers, GitHub's answer, the
  equations and the grm-core link on the left of a dialog, closing it).
- `test_presets` runs 45 checks covering factory sounds and name protection, custom preset creation,
  updates, renaming and deletion, unsaved edits, Undo and Redo, mixer isolation and saving without typing.
- `test_performance_stability`: 20 checks that playing a note never changes how the others are played (a slide,
  a note added, moved or deleted, a pinch or a strum: the same dice for the same written beat, whatever the seed).
- `test_note_overlap`: 47 checks of notes and strums, including drawing, dragging, filling, copying,
  chord recall and audio preview.
- `test_global_undo`: 22 checks of the one history (the roll's edits, in order, from any focus, going back to where
  the edit was made, a session load clearing it).
- `test_parameter_undo`: 35 checks of the settings in the history (knobs, buttons and menus as steps, a gesture as
  one step, host automation never recorded, undo heard by the host).
- `test_structure_undo`: 37 checks of patterns, guitars and tablatures in the history (add, delete, paste,
  duplicate, remove, a tab opened; undo and redo give back the same structure and the same sound).
- `test_icons`: every icon is embedded and drawn, every icon button of the interface has its tooltip and its
  design-system size at the editor's smallest size, the mixer follows the guitars.
- `timbre_probe <folder> [take.wav]`: the sound's yardstick: renders and measures the decay and Q of each partial,
  tuning, brightness, a strum's spread, a held chord's motion, and compares the tonal balance with a real recording
  (ctest checks that every sound it renders is finite and audible).
- `plugin_host_test`: the plugin called as a host would (MIDI, patterns, sensors, several guitars, own outputs,
  sessions of 0.2.0, state, the listener moved while the guitar rings without a click).
- `plugin_cpu_test [guitars] [noroom | id=value ...]`: the share of each audio block the plugin takes with several
  guitars (mean, 99th percentile, worst), with any setting given to every guitar (`sensor=1 amp_on=1`).
- `render_offline [out.wav] [song.txt] [acoustic | clean | crunch | lead | metal]`: the whole path without a host,
  acoustic or through the amplifier.
- `editor_snapshot out.png`: the editor drawn to a picture.
- `app_screenshot out.png [seconds]`: the screenshot above, the standalone playing the demo. Pass `empty` after the seconds to show a fresh session.

Measured on the build machine (Linux, 48 kHz, 256-sample blocks): one guitar about 5 % of a block on average,
four guitars about 14 %.

## Build

Needs CMake 3.22+ and Git (JUCE is downloaded by CMake); on Windows, Visual Studio 2022 with the C++ workload.

```bat
cmake -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
ctest --test-dir build -C Release

```

The plugin is in `build\GRMGuitar_artefacts\Release\VST3\GRM Guitar.vst3` (copy it to
`C:\Program Files\Common Files\VST3`), the standalone in `build\GRMGuitar_artefacts\Release\Standalone`.

**Linux:** needs the ALSA, X11, Xrandr, Xinerama, Xcursor, freetype and fontconfig development packages.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build

```

On `x86_64`, Release builds target `x86-64-v3` (requiring **AVX**, **AVX2**, and **FMA**; check with `lscpu | grep -iE "avx|fma"`). If a prebuilt binary crashes at load with `SIGILL` (signal 4) or if the target CPU lacks AVX2, build with `-DGRMG_PORTABLE_CPU=ON`:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DGRMG_PORTABLE_CPU=ON
cmake --build build

```

Release builds use link-time optimisation (`GRMG_LTO`, on by default); a build with `-DGRMG_BUILD_TESTS=ON` turns it
off, so that the tests link quickly. To rebuild only what you need: `--target GRMGuitar_VST3`, `--target test_play`...

**Releases** are built by GitHub Actions (`.github/workflows/release.yml`): a push on `main` whose version in
`CMakeLists.txt` has no release yet builds Windows, Linux and macOS, runs the tests and publishes the release with
`RELEASE_NOTE.md` (its first line, `# <title>`, is the release's title).

**Validation:** [pluginval](https://github.com/Tracktion/pluginval), `pluginval --strictness-level 5 --validate "GRM Guitar.vst3"`.

## Known limits

- The body has seven modes below about 1.4 kHz: its resonances stand out more than on a real guitar, whose modes
  get denser up high (moving the body settings changes the "vowel" more than a real guitar would).
- Some chord shapes chosen by the hand network are unusual (they are playable; edit them in the roll).
- The HSS set uses three fixed positions (65 mm, 160 mm, 255 mm from the saddle) and the three pickups share one
  cable capacitance.
- The string losses are checked against Paté's measured Q of a G3 on a solid body; the wound strings' sustain on a
  solid body has no such measurement to check against yet (Zollner suggests a low E may ring longer).
- The body goes from a flat-top acoustic to a solid body: there is no classical guitar body yet (nylon strings
  play on a flat-top).
- Signatures count quarter notes (1/4 to 12/4): no 6/8 or 7/8 yet (a tab's odd eighths are joined in pairs).
- Tablatures: only Guitar Pro 3 to 5 files are read; grace notes, trills, tremolo picking and the whammy bar are
  left out or simplified (the dialog says so), notes past the 19th fret play an octave lower; a guitar's
  arrangement is kept but not played yet (each pattern plays from its key).
- Some chord names on the roll do not follow a transposed or retuned shape.
- Live MIDI playing has no finger noises (they are computed for the roll), and a live slide has no squeak.
- The pitch wheel only bends up (a finger cannot lower a note): no whammy bar yet.
- A slide goes from one note to the next on its string; a slide of a whole chord shape is still to come.

## Next

Saving to Guitar Pro 5, opening Guitar Pro 6 to 8 and TuxGuitar files, and an arrangement view; a slide between chords;
more lanes under the roll
(automation) and Feel curves recorded from your own playing; signatures in eighth notes; a classical guitar body;
the guitar drawn as it is at each moment; custom tunings shared between projects; a strum and arpeggio editor;
a new look (light and dark); modulators; one network holding all the others (the whole hand, the whole guitar);
12-string guitar and bass.

## Sources

- J. Woodhouse, "Perceptual thresholds for acoustical guitar models", Acta Acustica united with Acustica (2012):
  string losses (new and played), inharmonicity, Helmholtz and top ranges.
- J. Woodhouse et al., Acta Acustica (2021), on the banjo compared with the guitar: top mass with braces and
  bridge, mode Q, why a light, mobile bridge sounds like a banjo.
- US Forest Products Laboratory, Wood Handbook, tables 5-3b and 5-5b: wood density and stiffness.
- H. Lemme's pickup measurements (via ozvalveamps.org): pickup inductance, resistance, capacitance.
- M. Zollner, Physics of the Electric Guitar, ch. 7.7: string decay on electric guitars; ch. 11: loudspeakers (the
  cone's modes, the voice coil's impedance, the cabinet's standing waves, Celestion responses).
- J.-H. Kim et al., "Vibroacoustic analysis of a loudspeaker cone" (Proc. IOA): cone paper's density and Poisson's
  ratio; X. Ni, "Waves in loudspeaker cones" (Southampton): the cone's ring frequency.
- A. Paté, J.-L. Le Carrou, B. Fabre, "Predicting the decay time of solid body electric guitar tones", JASA 135
  (2014): the Q of a string between rigid ends and on a solid body, the neck's dead spots; after C. Valette's air
  losses of a string.
- D'Addario string tension chart: the gauge and unit weight of each string of each set.
- A. Novak et al., DAFx 2018: the magnetic pickup's flux against the string's distance, its window.
- J. Woodhouse (2012) and N. Lynch-Aird & J. Woodhouse (nylon harp strings): the internal losses of nylon strings
  and their stiffening under tension.
- Freire et al., SMC 2018 (hexaphonic pickups on a nylon guitar played with a pick): how a strum spreads across the
  strings and where it falls against the beat.
- E. Räsänen et al., PLoS ONE (2015), on the hi-hat of a virtuoso drum track: how successive intervals lean early
  and late, and how much of the accents repeats from bar to bar.
- H. Hennig et al., "The nature and perception of fluctuations in human musical rhythms", PLoS ONE (2011):
  long-range correlated timing, and what listeners prefer.
- J. Wolfe, UNSW, "How does a guitar work?": the lowest air and top resonances.
- ISO 226:2003, "Normal equal-loudness-level contours": Punch's balance.
- [PyGuitarPro](https://github.com/Perlence/PyGuitarPro) (LGPL-3.0): how the Guitar Pro 3, 4 and 5 files are laid
  out, and its test files.

## Credits

- Icons: [Phosphor Icons](https://phosphoricons.com) (fill style), MIT license. The strum and arpeggio icons are
  drawn for GRM Guitar on the same grid, as are the articulations' and the tablature's.
- Typeface of the plugin's name: Michroma (SIL Open Font License).
