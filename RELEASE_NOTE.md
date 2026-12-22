# GRM Guitar 0.8.2 — Rename presets without duplicates

Renaming a custom preset now removes the old name from the menu and the preset folder. Click the disk,
edit the name and press **Enter** or choose **Rename**. The saved sound stays intact, even if a few knobs
have moved since the last save.

## Managing sounds

- A `*` beside the preset name flags unsaved sound changes. It clears when the settings match again,
  including after Undo. Mixer and pattern edits leave it alone.
- Keep the name and choose **Save** to update a custom sound. Choose **Save copy** with a new name
  to keep both versions.
- Factory presets and their names are protected. Save a custom copy to keep a variation.
- Deleting a custom preset asks for confirmation. Guitars using it keep their sound.

## Starting a song

- Fresh sessions open with one guitar and four empty bars in 4/4. The standalone app starts at 120 BPM.
  Existing projects still open with their music.
- Open **Song** above the roll or **Browse demo songs** in the empty mixer to play **Patio de luz**,
  the editable flamenco duet for two nylon-string guitars.
- **Reset All Patterns** clears notes, strums, Feel edits and arrangements across all guitars.
  It restores four empty bars in 4/4 and 120 BPM in standalone, keeping the instruments and mix.
  In a DAW, the host controls tempo.
- **New Song** also resets the instruments and mix. One Undo brings the previous song back after
  either reset or loading the demo.

The standalone app remembers full screen and the previous window size and position. If the original
display is disconnected, the window fits on an available screen.
