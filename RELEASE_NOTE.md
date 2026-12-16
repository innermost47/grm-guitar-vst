# GRM Guitar 0.8.0 — Shape the performance

GRM Guitar now opens with *Patio de luz*, an original flamenco duet for two nylon-string guitars.
Listen to the rhythm on the left and the melody on the right, then double-click a curve under
the roll to see how each phrase was played.

## Compose a phrase in Feel

- Click a lane name to shape Force, Timing, Palm or Pick. Select steps, notes or strums to work
  on a passage, or leave the selection empty to shape the entire pattern. The lanes follow the
  snap grid, including triplets.
- Preview a curve during playback and apply it in one undoable edit. Save favourite curves for
  reuse. Double-click a generated region to recall its settings and see the actual values.
- Link two lanes to make them move together or in opposite directions. Try linking Palm to Force
  with a negative amount so the stronger accents ring out. Edits to Force update Palm automatically.
- Pencil corrections survive regeneration. Use **Reset manual edits** to clear those corrections
  or **Bake** to keep the current values and disconnect the generator.
- Performance profiles shape several lanes together. Continuous microvariations carry across
  loop boundaries and repeat predictably when playback restarts.

## Switch between pick and fingers

- Draw the direction and angle of each stroke on the Pick lane. Right-click for automatic motion,
  gentle alternate strokes, all down or all up.
- Right-click any Feel lane to choose Pick, Fingers or the guitar setting. A selection takes
  priority. With no selection, click in a bar to change that bar or on the lane name to change
  the whole pattern. Finger passages keep the stored pick angles for later.
- Hear a strum as soon as it lands on the roll when note preview is enabled. New chords reuse
  the last chord placed, edited or selected.

## Editing and navigation

- The editor groups transport and undo controls together, puts key and MIDI controls under the
  fretboard and uses compact sidebar icons. Resizing and full-screen behaviour have been improved
  on high-resolution displays. The editor remembers view settings for each guitar in the session.
- In the standalone app, press Space to play or stop outside text fields and dialogs.
- Strums can no longer overlap. Deleting notes or strums resets unused automation steps and
  preserves steps still shared by other notes.

Existing projects keep their written automation. To try the new duet in an open session,
**Load duo** asks for confirmation and can be undone in one step.
