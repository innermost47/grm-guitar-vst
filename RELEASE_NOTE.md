# GRM Guitar 0.7.1: one undo for everything, steadier playing, a tidier interface

This release fixes how editing feels: Ctrl+Z now undoes nearly everything, notes no longer overlap, and editing one
note never changes how the others are played.

## Undo and redo

- **One history for the whole plugin** (Ctrl+Z, Ctrl+Shift+Z or Ctrl+Y), whichever panel has the focus. It undoes the
  roll's edits, the Feel lanes, every knob, button and menu of the sidebar and the mixer (one drag is one step),
  presets, adding or deleting a pattern, adding, duplicating or removing a guitar, and opening a tablature.
- Undoing takes you back to where the edit was made: the guitar and the pattern are selected again.
- Your host's automation is never recorded in the history, and undoing a knob is heard by the host.
- Only loading a session clears the history. Before, several actions silently dropped it.
- The preset menu follows undo and redo at once.

## Playing

- Fixed: with Human feel on, a **Slide** (or any edit of one note) could change how the notes before it were played.
  The player's small accidents are now tied to each note's place in the song, so a note you edit never changes the
  others.
- Fixed: two notes could overlap on the same string (writing, dragging, duplicating, an arpeggio fill, a tablature
  import, copying to another guitar). Notes now never overlap on a string.

## Interface

- Changing a guitar's tuning redraws the fretboard notes in the roll.
- The networks panel sits at the bottom of the sidebar, full width, wraps instead of scrolling sideways, and has a
  discreet background.
- The mixer: strips 100 pixels wide, the panel takes 30 % of the height, pan and gain have no text box, and Mute / Solo are slimmer.
- The standalone's full screen no longer goes behind the Windows taskbar.
- A slightly lighter background.

## Good to know

- macOS builds are not notarised: the first time, right-click the plugin or the app and choose Open, or allow it in
  System Settings > Privacy & Security.
