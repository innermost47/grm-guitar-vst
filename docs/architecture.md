# Architecture

GRM Guitar rests on one split: **the GRM networks are solved when something changes, never in the audio
callback.** Their results are plain data; the audio thread only plays them. Everything below follows from that.

```
 settings (parameters)          guitar roll (patterns)
        |                               |
        v                               v
 +--------------- solver thread (SolverThread, one per plugin) ---------------+
 |  Model::solve       the networks of the sound   -> grmg::Model            |
 |  compile_song       the networks of the player  -> grmg::Performance      |
 +-----------------------------------------------------------------------------+
        |  Mailbox::post (no lock)              |  Mailbox::post
        v                                       v
 +--------------------------- audio thread (processBlock) --------------------+
 |  Engine: strings (banks of modes) -> force on the bridge, pickups, amp      |
 |  GuitarTrack::finish: body and room (convolution), listener, mixer strip    |
 +-----------------------------------------------------------------------------+
        |  atomics (levels, playhead)
        v
 editor (message thread, refreshed by VBlankAttachment)
```

## The core, without JUCE

Everything in `core/`, `models/` and `constants/` is plain C++17 with no JUCE: it is tested, rendered offline and
measured without a host.

- `constants/`: the measured data and the tables (`core.hpp`: strings, woods, pickups, rooms, the player's
  sigmas, each with its source; `ui.hpp`, `sizes.hpp`, `theme.hpp`, `fonts.hpp`: the design system).
- `models/`: the structs that travel between the parts (`Settings`, `Place`, `Body`, `Palm`, `Stroke`,
  `AmpModel`...).
- The networks, one function each, returning a `grm::Result` or a struct of `models/`:
  - `core/guitar_networks.hpp`: the string at a fret, its losses, the attack (pick or finger);
  - `core/physics.hpp`: body and bridge, palm, room, fingers on wound strings and frets, the pickups' circuit and
    sensing, the player (`player_network`), the pick crossing the strings;
  - `core/amp/amp_networks.hpp`: the amplifier's circuits (triodes sharing a supply, tone stack, power stage,
    pedal, cabinet). The cabinet's close microphone is computed by `ConeField` (`cone_field.hpp`: the cone's modes
    and the Rayleigh integral to the microphone) and played as a minimum-phase response (`min_phase.hpp`,
    `cabinet.hpp`);
  - `core/feedback.hpp`: the larsen's loop.
- `core/model.hpp`: **`Model`**, everything the networks give for one set of settings: each string at each of its
  frets, losses, attack, palm, pickups, body and room impulse responses, amplifier, larsen.
- `core/song.hpp`, `chords.hpp`, `playability.hpp`, `ringing.hpp`: the roll as data, chords and scales, what a
  hand can play, how long notes ring.
- `core/meter.hpp`, `feel_curve.hpp`, `feel_generator.hpp`, `player_feel.hpp`: the groove: the bar's accents, the
  Feel lanes, what the player aims at on each stroke. `Song::feel_rate` defaults to four subdivisions
  per quarter. `FeelGenerator::refine` takes the least common multiple with the requested grid on edits,
  up to 24 subdivisions. Snap alone changes the displayed projection. The optional `feel_grid`,
  `feel_motion` and `feel_pressure` records accompany the four lanes in the song text.
- `core/gesture_generator.hpp` writes a selected span of ordinary steps from a shape or profile.
  Profiles write Force before dependent Palm.
  The contact mask gives newly drawn Palm steps full pressure control. Legacy steps keep the earlier
  light-contact and explicit-mute behavior. Continuous movement is a sum of smooth oscillations.
  The engine advances it in musical beats across wraps and resets it at stop. It changes strike gain
  and pick depth only on marked steps. The existing player and imperfection settings remain separate.
- The optional `feel_technique` lane stores discrete attack overrides on the Feel grid. Zero inherits
  the instrument setting, +1 selects a pick and −1 selects fingers. The compiler uses the written onset
  for the whole gesture, including delayed strum contacts. The editor solves alternate preview contacts
  before queuing them, keeping the attack network off the audio thread.
- `core/gesture_zones.hpp` stores the recipe and manual overrides for each generated range.
  The roll resolves source links at edit time and rejects cycles. Baking a range removes the
  recipe there while keeping its steps. Older sessions keep their values without inferred recipes.
- `core/flamenco_intro.hpp` scores both parts of *Patio de luz*. The plug-in factory calls
  `loadIntro()` to set the patterns, nylon guitars, stereo balance and room. Loading the duo
  from the editor records one structural undo step.
- The shapes are musical interpretations. Measurements of [palm pressure during picking](https://speech.di.uoa.gr/ICMC-SMC-2014/images/VOL_2/1483.pdf)
  motivate modelling contact alongside the attack. [Electric guitar groove performance](https://pubmed.ncbi.nlm.nih.gov/32113267/)
  motivates profiles combining timing with articulation. [Temporal correlations in rhythm](https://journals.plos.org/plosone/article?id=10.1371/journal.pone.0026457)
  motivate connected variations. The coefficients and genre profiles are design choices, not fitted data.
- `core/pick_stroke.hpp` maps signed Pick steps to direction and attack angle. The compiler chooses
  the string order before the sweep. The voice applies the angle against the current guitar settings.
  New patterns use `Song::blank` for light alternate picking. `FeelGenerator::erase_events` resets
  only vacated steps during explicit deletion, keeping the gesture on any remaining strings.
  The roll and preview use the same steps. The song reader migrates legacy strum directions when
  `feel_pick` is absent, and the writer mirrors the direction in each strum for older readers.
- `core/dice.hpp`: **`Dice`**, the player's chances drawn by key (seed, purpose, written beat, string) and not in
  sequence, so that editing one note never changes how the others are played.
- `core/performance.hpp`: **`Compiler`**, from the roll to a **`Performance`**: a list of events in beats (strikes
  with their shape and force, palms landing and lifting, fingers, endings, bends, vibratos, harmonics' touches),
  computed by the player, sweep, palm and finger networks.
- `core/finger_response.hpp` solves pad contact and recovery per string before playback.
  [Fretted gestures](fretted-gestures.md) describes the reach test and the contact model.
- `core/fretting_hand.hpp`, `harmonics.hpp`, `articulation_tool.hpp`: the left hand's gestures (a finger landing,
  leaving, sliding fret by fret), shared by the roll and live playing; where a harmonic is touched; what each tool of
  the roll's palette writes on a note. `core/live_hand.hpp`: the keys held live, string by string, and the style the
  keyswitches chose.
- `core/engine.hpp`, `core/voice.hpp`, `core/magnetic_pickup.hpp`, `core/amp/*`: the real-time part.
- `core/offline_renderer.hpp`: the engine without a host, for tools and tests.
- `core/arrangement.hpp`: **`Arrangement`**, the order a guitar's patterns play in through a song; it follows the
  patterns when one is inserted or deleted.
- `core/tab/`: tablatures. `models/tab.hpp` holds a tab as every format gives it (**`TabScore`**: bars, tracks,
  beats, notes and their articulations). `tab_file.hpp` picks the reader by extension (a new format is one line of
  its table); `gp_reader.hpp` reads Guitar Pro 3 to 5 (on `gp_bytes.hpp`); `tab_import.hpp` turns a score into
  guitars, patterns and their arrangement (repeats unfolded, identical sections shared); `tab_export.hpp` does the
  reverse, for the writers to come.

## The solver thread

`plugin/solver/SolverThread.cpp` loops over the guitars, every 30 ms, and calls `GuitarTrack::solveStep`:

1. **The sound.** If the settings that feed a network changed, a new `Model` is solved. It is done twice: first a
   quick one without the palm networks (heard at once), then the full one. `Model::solve` takes the previous model
   and keeps what did not change (`same_strings`, `same_attack`, `same_body`, `same_room`...): moving the room
   does not solve the strings again. Settings that need no network (string age, pickups, sympathy) only patch a
   copy of the model.
2. **The playing.** If a pattern, the tempo, the seed, the player's settings or the model changed, the patterns are
   compiled into `Performance`s (only the changed ones when nothing else moved).

A setting no network can solve throws; the error is logged and the guitar keeps its last model.

## From the solver to the audio thread: `Mailbox`

`grmg::Mailbox<T>` (`core/engine.hpp`) hands a finished object to the audio thread without a lock and without
freeing memory there:

- the solver `post`s a new object (`new`), replacing one the audio thread has not taken yet;
- the audio thread `take`s it between two blocks and puts the old one in a trash slot;
- the solver frees the trash on its next pass (`collect`).

The audio thread never allocates, never frees, never waits. `GuitarTrack` has two mailboxes: `modelBox` (the
model with its body and room impulse responses ready for the convolutions) and `perfBox` (the compiled patterns).

## The audio thread

`GRMGuitarProcessor::processBlock` reads the host's transport and MIDI, then for each guitar:

- `GuitarTrack::begin`: takes a new model or performance from the mailboxes, if any.
- `Engine::render` (`core/engine.hpp`): reads the performance's events at the playhead and runs the strings. Each
  string is a `StringVoice` (`core/voice.hpp`): a bank of up to 80 modes, each a damped complex oscillator, whose
  frequencies and losses come from the model. A hand landing on a string (`damp`) or leaving it (`lift`) moves the
  modes over a few milliseconds. A bend or a vibrato retunes every mode with the string's tension (`bend`,
  `vibrato`); a finger touching a node damps the modes that move there (`touch`): harmonics. The strings nobody plays answer through the bridge (sympathetic strings). The
  output is the force on the bridge in newtons, and the string's motion over the magnetic pickups
  (`MagneticPickup`: the window of the poles, the coils), through the cable and, if on, the amplifier rig.
- `GuitarTrack::finish`: the sensor's signal (microphone: through the body's impulse response; piezo; magnetic:
  the jack), then the listener's place in the room and the room's reverberation. Guitars in the same room share
  one reverberation (`roomKey`): it costs as much as the strings.
- The mixer strip (gain, level, pan, mute, solo), the guitar's own output or the main one, the main volume, and
  a peak limiter on every output.

Levels for the meters go back to the editor through atomics (`takeStripPeaks`, `takeMasterPeaks`).

## The plugin and its interface

- `plugin/PluginProcessor.*`: the parameters (one set per guitar, prefixed by its index: `paramId`), the guitars,
  the shared rooms, the state (the parameters, and each guitar's patterns as text, Feel lanes included, and its
  arrangement). `openTablature` puts a tab's guitars in place of the session's.
- `plugin/GuitarTrack.*`: one guitar: reads its parameters into a `models::Settings` (`readSettings`), owns its
  patterns and their arrangement, its engine and its mailboxes. Another GRM instrument would plug in here.
- `plugin/services/`: what the interface asks of the outside world: `UpdateChecker`, `PresetLibrary`,
  `GuitarTuning` (a guitar's tuning, from the list or Custom), `TablatureFile` (a tab opened and the summary its
  dialog shows). `StandaloneWindowState` restores the standalone window on the first attached frame and
  remembers its normal rectangle separately from the full-screen flag. `AppSettings` locates the separate
  window and update preferences. Hosted editors keep their size in the project.
- `plugin/history/`: the one undo history of the plugin (`EditHistory`, a `juce::UndoManager`). A step is a
  `PatternEdit` (a pattern's notes, one guitar), a `ParameterEdit` (one setting, recorded by `ParameterRecorder`,
  which listens to every parameter and keeps only the gestures made on the interface, never the host's automation),
  a `PresetNameEdit`, or a `StructureEdit` (patterns, guitars and tablatures: a `models::Structure` before and
  after, recorded by the `StructureStep` scope that wraps the change). `EditHistory::Group` makes several changes
  one step. Only loading a session clears the history.
- `GRMGuitarEditor::songMenu` shares demo entries between the welcome shortcut and the Song menu.
  Each entry opens a confirmation dialog before invoking one processor action. `StructureStep` groups
  the pattern, arrangement, key, chord and parameter changes into one undo step. A fresh processor has
  one empty track. The demo is loaded explicitly, including by the documentation capture tool.
- `plugin/PluginEditor.*`: the layout. On the left the settings of the selected guitar (`SideTabs`, `ParamPanel`)
  with eight icon tabs, and the networks' figures (`NetworksView`); on top the transport (`TransportBar`), the mixer (`MixerView`,
  `MasterStrip`) and the neck (`NeckView`). A shared JUCE grid aligns the two toolbars above
  `RollView`. Its four `StepLane` widgets share the roll's time axis.
  `GesturePanel` uses a custom `Modal` body. A preview is a solver-only copy in `GuitarTrack`,
  excluded from project state and undo. Applying records one normal roll edit. Named recipes are
  XML files in a Feel directory beside the preset library.
- `plugin/widgets/`: one widget per file (`IconButton`, `VuMeter`, `StepLane` with its `StepSelection`, `TimeGrid`
  shared by the roll and its lanes, `ToolPalette` the roll's articulations, `Modal`...). The roll draws each note's
  articulation with `plugin/views/ArticulationMarks`.
- `plugin/style/CustomLookAndFeel.*`: how every control is drawn, from the design system of `constants/`.
- Views refresh with a `juce::VBlankAttachment` (never a `Timer`): they read atomics or a snapshot of the model
  (`GuitarTrack::shownModel`).

## Threads at a glance

| Thread | Does | Never does |
| --- | --- | --- |
| audio | plays the strings, the amp, the convolutions | solve a network, allocate, lock |
| solver | solves the networks, compiles the patterns, frees old results | touch the audio buffers |
| message | the interface, the parameters, edits of the roll (under `songLock`) | wait for the solver |
