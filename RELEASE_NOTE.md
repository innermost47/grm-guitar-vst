# GRM Guitar 0.6.0: open your Guitar Pro tabs

Thousands of songs are written as Guitar Pro tablatures. GRM Guitar now opens them: each guitar of the tab becomes a
guitar of the plugin, with its tuning, its notes and the way they are played, cut into patterns you can play from
your keys and edit in the roll.

## Guitar Pro tablatures

- **Open a tab** with the new button at the top of the sidebar, next to the WAV export. Guitar Pro 3, 4 and 5 files
  are read (`.gp3`, `.gp4`, `.gp5`; TuxGuitar saves `.gp5` too).
- **Each six-string guitar track becomes a guitar** (up to 8), with its tuning: one of the list when it has one
  (Drop D, DADGAD...), Custom with the tab's own notes otherwise. A capo is played as it sounds. The guitars already
  in your session keep their sound; bass and drum tracks are left aside, and said so.
- **The song is cut into patterns** where a section starts (the tab's markers), and where the signature, the tempo, a
  repeat or an ending changes. A section played again, or written out again note for note, is one pattern: a song
  with verses and choruses gives you a verse and a chorus to play.
- **The way the notes are played comes with them**: hammer-ons and pull-offs, slides, bends, vibratos (wide ones
  too), natural, artificial, tapped and pinched harmonics, palm muting, dead notes, ghost notes and accents, let ring,
  staccato, ties, and the direction of each strum.
- **Before anything changes**, a dialog tells what the tab gives (guitars, patterns, the sections of the song) and
  what it cannot keep: grace notes, tremolo picking (played once), trills (played as the note), whammy bar moves,
  and notes past the 19th fret (played an octave lower).

## The song's order, kept

Repeats are played through, each pass taking its own ending, and the order of the patterns is kept with each guitar:
it is saved with your session, and follows your patterns when you add or delete one. Nothing plays it yet (each
pattern still plays from its own key): it is there for the arrangement view to come, which will show and edit it.

## Also

- The name of the plugin is now written in its own typeface, Michroma.
- The interface's fonts are loaded once instead of at every redraw of a label.

## Coming next

Saving your guitars as a Guitar Pro 5 file; opening Guitar Pro 6 to 8 files (`.gpx`, `.gp`) and TuxGuitar's own
`.tg`; an arrangement view next to the guitar roll.
