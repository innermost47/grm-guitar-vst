// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// Tablatures as guitars and patterns, and back (Anthony, 03/12/2026: open Guitar Pro and TuxGuitar tabs in the roll,
// save the roll as a Guitar Pro 5 file). Each six-string track a guitar; the score cut into patterns at its
// sections, signatures, tempos, repeats and endings; odd eighths joined in pairs; ties, capo, natural harmonics,
// frets past the neck. Back: pattern k of every guitar side by side, a note crossing a cut tied with its bend shared
// out; a round trip keeps the roll.
#include <cmath>
#include <cstdio>
#include <string>

#include "../core/arrangement.hpp"
#include "../core/tab/tab_export.hpp"
#include "../core/tab/tab_import.hpp"

using namespace grmg;
using namespace grmg::models;

static int failures = 0, checks = 0;
static void check(bool ok, const char *what)
{
    ++checks;
    if (!ok)
    {
        ++failures;
        std::printf("FAIL  %s\n", what);
    }
}

static bool near(double a, double b) { return std::abs(a - b) < 1e-9; }

static bool says(const TabReport &r, const std::string &part)
{
    for (const auto &l : r.lines)
        if (l.find(part) != std::string::npos)
            return true;
    return false;
}

static TabMasterBar bar(int num, int den, double tempo, const char *marker = "")
{
    TabMasterBar b;
    b.numerator = num;
    b.denominator = den;
    b.tempo = tempo;
    b.marker = marker;
    return b;
}

static TabNote tab(int string, int fret)
{
    TabNote n;
    n.string = string;
    n.fret = fret;
    return n;
}

static TabBeat beat(double start, double length, std::vector<TabNote> notes)
{
    TabBeat b;
    b.start = start;
    b.length = length;
    b.notes = std::move(notes);
    return b;
}

static TabTrack guitar_track(const char *name, size_t bars)
{
    TabTrack t;
    t.name = name;
    t.tuning = {40, 45, 50, 55, 59, 64};
    t.bars.resize(bars);
    return t;
}

// ---- a score as guitars and patterns
static void import()
{
    TabScore score;
    score.bars = {bar(4, 4, 100, "Intro"), bar(4, 4, 100), bar(4, 4, 100, "Verse"), bar(4, 4, 100), bar(7, 8, 100),
                  bar(7, 8, 100), bar(4, 4, 140)};
    score.bars[2].repeat_open = true;
    score.bars[3].repeat_close = 2;
    auto lead = guitar_track("Lead", score.bars.size());
    lead.capo = 2;
    lead.bars[0] = {beat(0, 1, {tab(3, 5)}), beat(1, 1, {[] { auto n = tab(3, 5); n.tie = true; return n; }()}),
                    beat(2, 1, {[] { auto n = tab(3, 7); n.attack = RollNote::legato; return n; }()}),
                    beat(3, 1, {[] { auto n = tab(2, 7); n.natural = true; return n; }()})};
    lead.bars[1] = {beat(0, 2, {[] { auto n = tab(4, 22); n.let_ring = true; return n; }()}),
                    beat(2, 1, {[] { auto n = tab(5, 3); n.staccato = true; n.bend = {{0, 0}, {0.5, 2}}; return n; }()})};
    lead.bars[4] = {beat(3, 0.5, {tab(0, 0)})};
    lead.bars[5] = {beat(3, 0.5, {tab(0, 3)})};
    TabTrack drums;
    drums.name = "Drums";
    drums.percussion = true;
    TabTrack bass = guitar_track("Bass", score.bars.size());
    bass.tuning = {28, 33, 38, 43};
    auto drop = guitar_track("Rhythm", score.bars.size());
    drop.tuning[0] = 38;
    score.tracks = {lead, drums, bass, drop};

    TabReport report;
    const auto guitars = TabImport::guitars(score, report);
    check(guitars.size() == 2 && guitars[0].name == "Lead" && guitars[1].name == "Rhythm", "the six-string tracks become guitars");
    check(says(report, "Drums: drums") && says(report, "Bass: 4 strings"), "the drums and the bass are said to be left out");
    check(guitars[1].open[0] == 38, "a track's tuning (drop D)");
    const auto &p = guitars[0].patterns;
    check(p.size() == 4 && guitars[1].patterns.size() == 4, "patterns at the sections, the repeat, the 7/8 and the tempo change");
    check(p.size() == 4 && p[0].name == "Intro" && p[1].name == "Verse" && p[0].bars == 2 && p[1].bars == 2,
          "a pattern takes its section's name and bars");
    check(p.size() == 4 && p[2].beats_per_bar == 7 && p[2].bars == 1, "two bars of 7/8: one bar of 7 quarters");
    check(p.size() == 4 && near(p[3].tempo, 140.0) && near(p[0].tempo, 100.0), "each pattern its tempo");
    // the notes
    const auto &n = p[0].notes;
    check(n.size() == 5, "a tie adds no note");
    if (n.size() == 5)
    {
        check(n[0].fret == 7 && near(n[0].length, 2.0), "a tie lengthens the note; a capo at 2 raises every fret");
        check(n[1].attack == RollNote::legato && n[1].fret == 9, "a hammered note stays legato");
        check(n[2].fret == 2 && n[2].harmonic == RollNote::touched && n[2].harmonic_n == 3,
              "a natural harmonic over the 7th fret: the open string (at the capo), touched, the third harmonic");
        check(n[3].fret == 12 && n[3].end == RollNote::ring && says(report, "played an octave lower"),
              "past the neck: an octave lower, said; let ring rings");
        check(near(n[4].length, 0.5) && n[4].end == RollNote::stop && n[4].bend.size() == 2, "staccato: half its value; its bend kept");
    }
    check(p.size() == 4 && p[2].notes.size() == 2 && near(p[2].notes[1].start, 6.5), "the second 7/8 bar starts 3.5 quarters later");
    check(guitars[0].order == std::vector<int>({0, 1, 1, 2, 3}) && guitars[1].order == guitars[0].order,
          "every guitar's arrangement: the repeated verse comes back");
    // more sections than patterns: joined, the shortest of the same signature and tempo first
    TabScore many;
    many.tracks = {guitar_track("G", 30)};
    for (int k = 0; k < 30; ++k)
    {
        many.bars.push_back(bar(4, 4, k < 15 ? 100 : 120, ("S" + std::to_string(k)).c_str()));
        many.tracks[0].bars[(size_t)k] = {beat(0, 1, {tab(0, k % 20)}), beat(1, 1, {tab(1, k / 20)})}; // each its own
    }
    TabReport joined;
    const auto fitted = TabImport::guitars(many, joined);
    int bars = 0;
    bool cut_at_change = false; // a pattern starts at bar 15, where the tempo changes
    for (const auto &s : fitted[0].patterns)
    {
        cut_at_change |= bars == 15 && near(s.tempo, 120.0);
        bars += s.bars;
    }
    check(fitted[0].patterns.size() == (size_t)MAX_PATTERNS && bars == 30 && says(joined, "30 sections joined into 24"),
          "30 sections: 24 patterns, every bar kept, said");
    check(cut_at_change,
          "the tempo change still starts a pattern");
    // nothing but the tempo changes: still two patterns
    TabScore faster;
    faster.bars = {bar(4, 4, 90), bar(4, 4, 90), bar(4, 4, 150)};
    faster.tracks = {guitar_track("G", 3)};
    TabReport f;
    const auto tempos = TabImport::guitars(faster, f);
    check(tempos[0].patterns.size() == 2 && near(tempos[0].patterns[1].tempo, 150.0), "a tempo change alone starts a pattern");
    // a song longer than a pattern
    TabScore longer;
    longer.bars.assign(300, bar(4, 4, 90));
    longer.tracks = {guitar_track("G", 300)};
    TabReport r;
    const auto split = TabImport::guitars(longer, r);
    check(split[0].patterns.size() == 2 && split[0].patterns[0].bars == Song::MAX_BARS && split[0].patterns[1].bars == 44,
          "300 bars: a pattern of 256, then the rest");
}

// ---- natural harmonics: the fret a tablature writes, the rank it plays
static void naturals()
{
    check(Harmonics::natural_n(12) == 2 && Harmonics::natural_n(7) == 3 && Harmonics::natural_n(19) == 3 &&
              Harmonics::natural_n(5) == 4 && Harmonics::natural_n(4) == 5 && Harmonics::natural_n(9) == 5 &&
              Harmonics::natural_n(3.2) == 6,
          "natural harmonics: 12 the octave, 7 and 19 the 3rd, 5 the 4th, 4 and 9 the 5th, 3.2 the 6th");
}

static RollNote note(int string, int fret, double start, double length, int end = RollNote::stop)
{
    RollNote n;
    n.string = string;
    n.fret = fret;
    n.start = start;
    n.length = length;
    n.end = end;
    return n;
}

// ---- guitars as a tablature, and back
static void export_and_back()
{
    TabGuitar a, b;
    a.name = "A";
    b.name = "B";
    b.open[0] = 38;
    Song one; // one bar
    one.bars = 1;
    one.name = "Riff";
    one.tempo = 132.0;
    one.notes = {note(0, 0, 0.0, 1.0), note(0, 3, 1.0, 1.0)};
    RollStrum s;
    s.start = 2.0;
    s.length = 2.0;
    one.direct_strum(s.start, true);
    s.frets = {{0, 2, 2, -1, -1, -1}};
    one.strums = {s};
    Song two; // two bars, a note across the bar line, bent
    two.bars = 2;
    two.notes = {note(3, 7, 3.0, 2.0), note(5, 12, 6.0, 1.5, RollNote::ring)};
    two.notes[0].bend = {{0.0, 0.0}, {0.5, 2.0}};
    two.notes[0].attack = RollNote::slide;
    two.notes[1].harmonic = RollNote::touched;
    two.notes[1].harmonic_n = 2;
    two.notes[1].vibrato = 0.5;
    a.patterns = {one};
    b.patterns = {two};
    TabReport report;
    const auto score = TabExport::score({a, b}, report);
    check(score.bars.size() == 2 && score.tracks.size() == 2 && score.bars[0].marker == "Riff" && near(score.bars[0].tempo, 132.0),
          "pattern 1 of both guitars: as long as the longest, named, its tempo");
    check(score.tracks[1].tuning[0] == 38, "a guitar's tuning");
    // A's bar repeated under B's two
    int a_notes = 0, strokes = 0;
    for (const auto &bb : score.tracks[0].bars)
        for (const auto &bt : bb)
        {
            for (const auto &n : bt.notes)
                a_notes += !n.tie;
            strokes += bt.stroke == TabBeat::up;
        }
    check(a_notes == 2 * (2 + 3) && strokes == 2, "a shorter pattern repeated under a longer one; a strum's notes, struck up");
    // B: the note across the bar line, tied, its bend shared out
    const auto &b0 = score.tracks[1].bars[0], &b1 = score.tracks[1].bars[1];
    const TabNote *first = nullptr, *second = nullptr;
    for (const auto &bt : b0)
        for (const auto &n : bt.notes)
            if (n.string == 3)
                first = &n;
    for (const auto &bt : b1)
        for (const auto &n : bt.notes)
            if (n.string == 3 && n.tie)
                second = &n;
    check(first && second && !first->tie && first->attack == RollNote::slide && second->attack == RollNote::picked,
          "a note across the bar line: tied, the slide on its attack only");
    check(first && second && near(first->bend.back().semitones, 2.0) && near(second->bend.front().semitones, 2.0),
          "its bend reaches a tone at the bar line and holds there");
    // and back: the roll as it was
    TabReport back;
    const auto again = TabImport::guitars(score, back);
    check(again.size() == 2 && again[1].patterns.size() == 1, "read back: two guitars, one pattern");
    if (again.size() == 2 && !again[1].patterns.empty())
    {
        const auto &p = again[1].patterns[0];
        check(p.name == "Riff" && p.bars == 2 && p.beats_per_bar == 4, "its name and length");
        check(p.notes.size() == 2 && p.notes[0].fret == 7 && near(p.notes[0].start, 3.0) && near(p.notes[0].length, 2.0) &&
                  p.notes[0].attack == RollNote::slide,
              "the tied note whole again");
        check(p.notes.size() == 2 && p.notes[1].harmonic == RollNote::touched && p.notes[1].end == RollNote::ring &&
                  near(p.notes[1].vibrato, 0.5),
              "a harmonic, its vibrato, let ring");
    }
}

// ---- a tie continues both the note and its time-dependent bend
static void tied_bends()
{
    TabScore score;
    score.bars = {bar(4, 4, 120), bar(4, 4, 120)};
    auto track = guitar_track("G", 2);
    auto first = tab(0, 7), continuation = first;
    first.bend = {{0.0, 0.0}, {1.0, 2.0}};
    continuation.tie = true;
    continuation.bend = {{0.0, 2.0}, {1.0, 0.0}};
    track.bars[0] = {beat(3, 1, {first})};
    track.bars[1] = {beat(0, 1, {continuation})};
    score.tracks = {track};
    TabReport report;
    auto guitar = TabImport::guitars(score, report);
    const auto &bent = guitar[0].patterns[0].notes;
    check(bent.size() == 1 && near(bent[0].length, 2.0), "a bend and release across a tie is one note");
    check(bent.size() == 1 && bent[0].bend == std::vector<BendPoint>({{0.0, 0.0}, {0.5, 2.0}, {1.0, 0.0}}),
          "the bend reaches its peak at the tie and releases in the second beat");

    // No bend on the first beat: the later tied segment is where the bend begins.
    first.bend.clear();
    continuation.bend = {{0.0, 0.0}, {1.0, 2.0}};
    score.tracks[0].bars[0] = {beat(3, 1, {first})};
    score.tracks[0].bars[1] = {beat(0, 1, {continuation})};
    guitar = TabImport::guitars(score, report);
    check(guitar[0].patterns[0].notes[0].bend == std::vector<BendPoint>({{0.0, 0.0}, {0.5, 0.0}, {1.0, 2.0}}),
          "a bend on the second beat is not discarded");

    // A plain tie preserves the earlier bend's timing (it holds its final pitch).
    first.bend = {{0.0, 0.0}, {1.0, 2.0}};
    continuation.bend.clear();
    score.tracks[0].bars[0] = {beat(3, 1, {first})};
    score.tracks[0].bars[1] = {beat(0, 1, {continuation})};
    guitar = TabImport::guitars(score, report);
    check(guitar[0].patterns[0].notes[0].bend == std::vector<BendPoint>({{0.0, 0.0}, {0.5, 2.0}}),
          "a plain tie does not slow down the preceding bend");

    // Export splits the bend at the bar line; reimport must keep its original timing.
    TabGuitar source;
    source.name = "G";
    Song pattern;
    pattern.bars = 2;
    pattern.notes = {note(0, 7, 3.0, 3.0)};
    pattern.notes[0].bend = {{0.0, 0.0}, {1.0 / 3.0, 2.0}, {1.0, 0.0}};
    source.patterns = {pattern};
    const auto roundtrip = TabImport::guitars(TabExport::score({source}, report), report);
    const auto &notes = roundtrip[0].patterns[0].notes;
    check(notes.size() == 1 && near(notes[0].length, 3.0) && notes[0].bend.size() == 3 &&
              near(notes[0].bend[1].at, 1.0 / 3.0) && near(notes[0].bend[1].semitones, 2.0) &&
              near(notes[0].bend.back().at, 1.0) && near(notes[0].bend.back().semitones, 0.0),
          "a bend with unequal tied segments keeps its timing and release after export and import");
}

// ---- repeats played through, each pass taking its ending; a section played or written again is the same pattern
static void arrangement()
{
    // |: A | B (1st ending) :| C (2nd ending) | D
    std::vector<TabMasterBar> bars(4, bar(4, 4, 120));
    bars[0].repeat_open = true;
    bars[1].alternate = 1;
    bars[1].repeat_close = 2;
    bars[2].alternate = 2;
    check(TabImport::unfold(bars) == std::vector<int>({0, 1, 0, 2, 3}), "two endings: the first, back, then the second");
    // three times, the first two through the same ending
    bars[1].alternate = 3;
    bars[1].repeat_close = 3;
    bars[2].alternate = 4;
    check(TabImport::unfold(bars) == std::vector<int>({0, 1, 0, 1, 0, 2, 3}), "three times: endings 1-2, then 3");
    // a repeat that never opened goes back to the start
    std::vector<TabMasterBar> plain(2, bar(4, 4, 120));
    plain[1].repeat_close = 2;
    check(TabImport::unfold(plain) == std::vector<int>({0, 1, 0, 1}), "a repeat with no opening: from the start");

    // verse, chorus, verse written out again, chorus again: two patterns played four times
    TabScore score;
    score.tracks = {guitar_track("G", 8)};
    const char *names[] = {"Verse", "", "Chorus", "", "Verse 2", "", "Chorus", ""};
    for (int k = 0; k < 8; ++k)
    {
        score.bars.push_back(bar(4, 4, 120, names[k]));
        const bool chorus = (k / 2) % 2 == 1;
        score.tracks[0].bars[(size_t)k] = {beat(0, 2, {tab(chorus ? 2 : 0, 3 + k % 2)})};
    }
    TabReport report;
    const auto song = TabImport::guitars(score, report);
    check(song.size() == 1 && song[0].patterns.size() == 2 && song[0].order == std::vector<int>({0, 1, 0, 1}),
          "a section written out again note for note: the same pattern, played again");
    check(song.size() == 1 && song[0].patterns[0].name == "Verse", "the pattern keeps the first name");
    // written back in its order, and read again the same
    TabReport out, in;
    const auto again = TabImport::guitars(TabExport::score(song, out), in);
    check(again.size() == 1 && again[0].order == song[0].order && again[0].patterns.size() == 2 &&
              again[0].patterns[1].notes.size() == 2,
          "exported in its order (each pass written out), read back: the same patterns and order");

    // two guitars, two arrangements: section j is entry j of each; the second rests in the middle
    TabGuitar lead, rhythm;
    lead.name = "Lead";
    rhythm.name = "Rhythm";
    Song one, two;
    one.bars = 1;
    one.notes = {note(0, 3, 0.0, 1.0)};
    two.bars = 2;
    two.notes = {note(1, 5, 0.0, 1.0)};
    lead.patterns = {one, two};
    lead.order = {0, 1, 0};
    rhythm.patterns = {two};
    rhythm.order = {0, -1, 0};
    TabReport both;
    const auto score2 = TabExport::score({lead, rhythm}, both);
    auto rests = [](const std::vector<TabBeat> &bar)
    { return bar.size() == 1 && bar[0].notes.empty(); };
    int rhythmNotes = 0;
    for (size_t b = 0; b < score2.tracks[1].bars.size(); ++b)
        for (const auto &bt : score2.tracks[1].bars[b])
            rhythmNotes += (int)bt.notes.size();
    check(score2.bars.size() == 2 + 2 + 2 && rhythmNotes == 2 && rests(score2.tracks[1].bars[2]) && rests(score2.tracks[1].bars[3]),
          "each guitar its own arrangement: the longer pattern sets each section's length, a guitar may rest");

    // an arrangement follows its guitar's patterns
    Arrangement a;
    a.order = {0, 2, 1, 2};
    a.inserted(1);
    check(a.order == std::vector<int>({0, 3, 2, 3}), "a pattern inserted: the later ones move up");
    a.removed(2);
    check(a.order == std::vector<int>({0, 2, 2}), "a pattern deleted: it leaves the song, the later ones move down");
    check(Arrangement::from_text(a.to_text(), 3) == a && Arrangement::from_text("0 5 1 x", 3).order == std::vector<int>({0, 1}),
          "saved and read back; what the guitar does not have is left out");
}

// ---- a pattern's name is kept with the song
static void names()
{
    Song s;
    s.name = "Pre chorus 2";
    Song back;
    check(back.from_text(s.to_text()) && back.name == "Pre chorus 2", "a pattern's name, saved and read back");
    Song old;
    check(old.from_text("grm-guitar-roll 1\nbars 1 4 100\n") && old.name.empty(), "an older song: no name");
}

int main()
{
    import();
    naturals();
    export_and_back();
    tied_bends();
    arrangement();
    names();
    std::printf("%d / %d checks passed\n", checks - failures, checks);
    return failures == 0 ? 0 : 1;
}
