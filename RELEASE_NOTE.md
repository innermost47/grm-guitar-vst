# GRM Guitar 0.4.2: edit the feel, duplicate a guitar

The Feel lanes under the roll can now be edited the way you edit notes. A guitar can be duplicated from the mixer. And
two fixes: saving a preset in Bitwig, and notes left ringing after a pattern change.

## The Feel lanes

- **Copied notes take their feel with them.** Copy, cut, paste or duplicate notes on the roll and the Force, Timing
  and Palm steps under them come along. A paste past the loop now shows its steps at once (they used to appear only
  once the loop flags were moved).
- **Select steps as you select notes.** Ctrl+drag draws a lasso (Ctrl+Shift+drag adds to the selection), Ctrl+click
  adds or removes one step.
- **Move a selection.** Ctrl+drag a selected step to move the whole selection, left and right by steps, up and down
  by notches. One undo puts it back.
- **Undo and redo** in the lanes: Ctrl+Z, Ctrl+Shift+Z or Ctrl+Y.
- A selection with gaps is copied and pasted with its gaps: the steps you did not select stay as they were.

## Several guitars

- **Duplicate a guitar.** Right-click its strip in the mixer and choose **Duplicate**: the copy, with the same
  sound, patterns and mixer settings, comes right after it and is selected. **Delete** is in the same menu.

## Presets

- **Saving a preset works in Bitwig Studio.** Some hosts keep the keyboard, so the name could not be typed and Save
  stayed disabled. The name field now comes filled with a free name ("Custom", "Custom 2"...), or with the name of
  your selected preset to replace it, and Save is always available.
- Your own presets are listed under **Custom** in the menu (they were under "User").

## Fixes

- **Notes left ringing after a pattern change.** When notes ended with a mute (stop at their end, or muted with the
  hand), switching to another pattern could leave notes ringing. Now the ending of the note that is ringing is kept
  across the change, and a string played again in the new pattern is not cut by it.

## Downloads: macOS, and every platform built the same way

- **macOS, for the first time**: VST3, Audio Unit and the standalone app, for Apple silicon and Intel (macOS 11 or
  later). They are not notarized by Apple yet: after copying them, lift the quarantine once in a terminal, for example
  `xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/GRM Guitar.vst3"` (and the same for
  `GRM Guitar.component` and `GRM Guitar.app`).
- Windows, Linux and macOS are now built and tested automatically for every release, with the same file names:
  `GRM-Guitar-<platform>-vst3.zip` and `GRM-Guitar-<platform>-standalone`. The Linux standalone comes zipped, so it
  keeps its permission to run.

## For developers

- `plugin_cpu_test [guitars] [id=value ...]` measures what any setting costs, applied to every guitar (for example
  `plugin_cpu_test 4 sensor=1 amp_on=1`, or `noroom`).
- Two new test suites: `test_feel_editing` (editing the Feel lanes) and `test_guitars` (duplicating and deleting a
  guitar). `ctest` now runs 17 suites.

## For existing projects

Projects from earlier versions open as they were saved. Presets saved before keep working; they are now shown under
Custom.
