// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// Guitar Pro 3, 4 and 5 files read as tablatures (Anthony, 03/12/2026: open Guitar Pro tabs in the roll). Every test
// file of PyGuitarPro (tests/fixtures/tabs) is read to its last byte, and what it shows is found: the notes and their
// lengths, ties, hammer-ons and slides on the note they lead to, bends, vibratos, harmonics of every kind, dead and
// palm-muted notes, accents, strokes, repeats and endings, a second voice, sections, tempo changes.
// `test_gp_read <file>` prints what a file reads as.
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "../core/tab/gp_reader.hpp"
#include "../core/tab/tab_import.hpp"

using namespace grmg;
using namespace grmg::models;

static int failures = 0, checks = 0;
static void check(bool ok, const std::string &what)
{
    ++checks;
    if (!ok)
    {
        ++failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

static std::vector<std::uint8_t> bytes_of(const std::string &path)
{
    std::ifstream f(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

static std::string fixture(const char *name) { return std::string(GRMG_TAB_FIXTURES) + "/" + name; }

// a file read whole; its report
static TabScore load(const char *name, TabReport &report)
{
    const auto bytes = bytes_of(fixture(name));
    check(!bytes.empty(), std::string(name) + ": the file is there");
    size_t unread = 1;
    try
    {
        auto s = GpReader::read(bytes, report, &unread);
        // some files Guitar Pro 3 and 4 saved end with a few zeros of padding
        bool padding = unread <= 8;
        for (size_t k = bytes.size() - std::min(unread, bytes.size()); k < bytes.size(); ++k)
            padding &= bytes[k] == 0;
        check(padding, std::string(name) + ": read to its last byte (" + std::to_string(unread) + " left)");
        return s;
    }
    catch (const std::exception &e)
    {
        check(false, std::string(name) + ": " + e.what());
        return {};
    }
}

static TabScore load(const char *name)
{
    TabReport report;
    return load(name, report);
}

// every note of a track, in order
struct Found
{
    int bar;
    const TabBeat *beat;
    const TabNote *note;
};

static std::vector<Found> notes_of(const TabScore &s, size_t track = 0)
{
    std::vector<Found> out;
    if (track >= s.tracks.size())
        return out;
    for (size_t b = 0; b < s.tracks[track].bars.size(); ++b)
        for (const auto &beat : s.tracks[track].bars[b])
            for (const auto &n : beat.notes)
                out.push_back({(int)b, &beat, &n});
    return out;
}

template <class Pred>
static int count(const TabScore &s, Pred p, size_t track = 0)
{
    int k = 0;
    for (const auto &f : notes_of(s, track))
        k += p(*f.note, *f.beat) ? 1 : 0;
    return k;
}

static void dump(const TabScore &s, const TabReport &r)
{
    std::printf("\"%s\" by \"%s\", %zu bars, %zu tracks\n", s.title.c_str(), s.artist.c_str(), s.bars.size(), s.tracks.size());
    for (size_t b = 0; b < s.bars.size(); ++b)
    {
        const auto &m = s.bars[b];
        std::printf("bar %zu: %d/%d %.0f bpm%s%s%s", b + 1, m.numerator, m.denominator, m.tempo, m.repeat_open ? " |:" : "",
                    m.repeat_close ? (" :| x" + std::to_string(m.repeat_close)).c_str() : "", m.marker.empty() ? "" : (" [" + m.marker + "]").c_str());
        if (m.alternate)
            std::printf(" ending %d", m.alternate);
        std::printf("\n");
    }
    for (const auto &t : s.tracks)
    {
        std::printf("track \"%s\"%s capo %d tuning", t.name.c_str(), t.percussion ? " (drums)" : "", t.capo);
        for (int n : t.tuning)
            std::printf(" %d", n);
        std::printf("\n");
        for (size_t b = 0; b < t.bars.size(); ++b)
            for (const auto &beat : t.bars[b])
            {
                std::printf("  %zu @%.3f +%.3f%s:", b + 1, beat.start, beat.length,
                            beat.stroke == TabBeat::down ? " down" : beat.stroke == TabBeat::up ? " up" : "");
                if (beat.notes.empty())
                    std::printf(" rest");
                for (const auto &n : beat.notes)
                {
                    std::printf(" s%d f%d v%.2f", n.string, n.fret, n.velocity);
                    if (n.tie) std::printf(" tie");
                    if (n.dead) std::printf(" dead");
                    if (n.palm) std::printf(" palm");
                    if (n.let_ring) std::printf(" ring");
                    if (n.staccato) std::printf(" stacc");
                    if (n.attack == RollNote::legato) std::printf(" legato");
                    if (n.attack == RollNote::tap) std::printf(" tap");
                    if (n.attack == RollNote::slide) std::printf(" slide");
                    if (!n.bend.empty()) std::printf(" bend%.2f", n.bend.size() > 1 ? n.bend[1].semitones : n.bend[0].semitones);
                    if (n.vibrato > 0) std::printf(" vib%.2f", n.vibrato);
                    if (n.natural) std::printf(" NH");
                    if (n.harmonic == RollNote::touched) std::printf(" AH%d", n.harmonic_n);
                    if (n.harmonic == RollNote::pinch) std::printf(" PH");
                    std::printf(";");
                }
                std::printf("\n");
            }
    }
    for (const auto &l : r.lines)
        std::printf("report: %s\n", l.c_str());
}

static const char *ALL[] = {
    "Accent-force.gp3", "Chord Old Format.gp3", "Chords.gp3", "Chords.gp4", "Chords.gp5", "Directions.gp5",
    "Duration.gp3", "Effects.gp3", "Effects.gp4", "Effects.gp5", "Harmonics.gp3", "Harmonics.gp4", "Harmonics.gp5",
    "Key.gp4", "Measure Header.gp3", "Measure Header.gp4", "Measure Header.gp5", "RSE.gp5", "Repeat.gp4",
    "Repeat.gp5", "Slides.gp4", "Slides.gp5", "Strokes.gp4", "Strokes.gp5", "Tie.gp5", "Vibrato.gp4", "Voices.gp5",
    "Wah.gp5"};

static void every_file_reads()
{
    for (const char *name : ALL)
    {
        const auto s = load(name);
        check(!s.bars.empty() && !s.tracks.empty(), std::string(name) + ": bars and tracks");
        for (const auto &t : s.tracks)
        {
            check(t.bars.size() == s.bars.size(), std::string(name) + ": every track has every bar");
            for (size_t b = 0; b < t.bars.size(); ++b)
            {
                double end = 0.0;
                for (const auto &beat : t.bars[b])
                    end = std::max(end, beat.start + beat.length);
                check(end <= s.bars[b].quarters() + 1e-6, std::string(name) + ": bar " + std::to_string(b + 1) + " holds its beats");
            }
        }
    }
}

static bool says(const TabReport &r, const char *part)
{
    for (const auto &l : r.lines)
        if (l.find(part) != std::string::npos)
            return true;
    return false;
}

// the note of a track playing `fret` on the lowest string (the effect files climb it fret by fret)
static const TabNote *at_fret(const TabScore &s, int fret)
{
    for (const auto &f : notes_of(s))
        if (f.note->string == 0 && f.note->fret == fret && !f.note->tie)
            return f.note;
    return nullptr;
}

static void effects()
{
    const auto gp3 = load("Effects.gp3");
    const auto *tap = at_fret(gp3, 23);
    check(tap && tap->attack == RollNote::tap, "Effects.gp3: a tap after earlier notes");
    for (const char *name : {"Effects.gp4", "Effects.gp5"})
    {
        const std::string n = name;
        TabReport r;
        const auto s = load(name, r);
        auto has = [&](int fret, auto pred, const char *what)
        {
            const TabNote *note = at_fret(s, fret);
            check(note && pred(*note), n + ": " + what);
        };
        has(0, [](const TabNote &t) { return t.dead; }, "a dead note");
        has(2, [](const TabNote &t) { return std::abs(t.velocity - TAB_GHOST_VELOCITY) < 1e-9; }, "a ghost note, soft");
        has(3, [](const TabNote &t) { return t.velocity > TAB_DYNAMICS[5]; }, "an accent, louder");
        has(4, [](const TabNote &t) { return t.let_ring; }, "let ring");
        has(5, [](const TabNote &t) { return t.natural; }, "a natural harmonic");
        has(6, [](const TabNote &t) { return t.harmonic == RollNote::touched && t.harmonic_n == 2; }, "an artificial harmonic at the octave");
        has(8, [](const TabNote &t) { return t.attack == RollNote::legato; }, "a hammer-on, on the note it leads to");
        has(8, [](const TabNote &t)
            { double top = 0.0; for (const auto &p : t.bend) top = std::max(top, p.semitones); return std::abs(top - 2.0) < 1e-9; },
            "a full bend");
        has(7, [](const TabNote &t) { return t.attack == RollNote::picked; }, "the hammer's first note is picked");
        has(12, [](const TabNote &t) { return t.attack == RollNote::slide; }, "a slide, on the note it leads to");
        has(16, [](const TabNote &t) { return std::abs(t.vibrato - TAB_VIBRATO) < 1e-9; }, "a vibrato");
        has(17, [](const TabNote &t) { return std::abs(t.vibrato - TAB_WIDE_VIBRATO) < 1e-9; }, "a wide vibrato");
        has(21, [](const TabNote &t) { return t.palm; }, "palm muting");
        has(22, [](const TabNote &t) { return t.staccato; }, "staccato");
        has(23, [](const TabNote &t) { return t.attack == RollNote::tap; }, "a tap after earlier notes");
        has(1, [](const TabNote &t) { return !t.dead && !t.palm && t.attack == RollNote::picked && t.vibrato == 0.0 && t.bend.empty(); },
            "a plain note");
        check(count(s, [](const TabNote &t, const TabBeat &) { return t.harmonic == RollNote::pinch; }) == 1, n + ": a pinch harmonic");
        check(count(s, [](const TabNote &, const TabBeat &b) { return b.stroke == TabBeat::down; }) == 2, n + ": a stroke down (two strings)");
        check(says(r, "1 grace note: left out") && says(r, "2 tremolo-picked notes: played once") && says(r, "1 trill: played as") &&
                  says(r, "1 whammy bar move: left out"), n + ": what is left out is said");
    }
}

static void harmonics()
{
    for (const char *name : {"Harmonics.gp4", "Harmonics.gp5"})
    {
        const auto s = load(name);
        std::vector<int> ranks;
        for (const auto &f : notes_of(s))
            ranks.push_back(f.note->harmonic == RollNote::touched ? f.note->harmonic_n : 0);
        // tapped 12 frets up, then artificial an octave, two octaves, an octave and a fifth up
        check(ranks == std::vector<int>({2, 2, 4, 3}), std::string(name) + ": tapped and artificial harmonics, their ranks");
    }
}

static void slides()
{
    for (const char *name : {"Slides.gp4", "Slides.gp5"})
    {
        const auto s = load(name);
        std::vector<int> attacks;
        for (const auto &f : notes_of(s))
            attacks.push_back(f.note->attack);
        const int p = RollNote::picked, l = RollNote::slide;
        std::vector<int> expected{p, l, p, l, l, l, p, p};
        if (s.bars.size() == 3) // Guitar Pro 5 adds a bar of slides into and to the next note on every one
            expected.insert(expected.end(), {l, l, l, l});
        check(attacks == expected, std::string(name) + ": slides to the next note and into a note");
    }
}

static void ties_and_voices()
{
    const auto tie = load("Tie.gp5");
    const auto ties = notes_of(tie);
    int tied = 0, right = 0;
    for (size_t k = 0; k < ties.size(); ++k)
        if (ties[k].note->tie && ties[k].note->string == 5)
        {
            ++tied;
            for (size_t j = k; j-- > 0;) // the note it holds: the last one before on its string
                if (ties[j].note->string == 5)
                {
                    right += ties[j].note->fret == ties[k].note->fret;
                    break;
                }
        }
    check(tied == 6 && right == tied, "Tie.gp5: a tied note keeps the fret of the note it holds");

    const auto voices = load("Voices.gp5");
    std::vector<int> frets;
    for (const auto &f : notes_of(voices))
        if (f.bar == 0)
            frets.push_back(f.note->fret);
    check(frets == std::vector<int>({1, 5, 2, 6, 3, 4, 7}), "Voices.gp5: both voices, in time order");
}

static void strokes()
{
    for (const char *name : {"Strokes.gp4", "Strokes.gp5"})
    {
        const auto s = load(name);
        std::vector<int> dirs;
        for (int b = 0; b < 3; ++b)
            for (const auto &beat : s.tracks[0].bars[(size_t)b])
                dirs.push_back(beat.stroke);
        const int d = TabBeat::down, u = TabBeat::up;
        check(dirs == std::vector<int>({d, d, d, d, u, u, u, u, d, u, d, u}), std::string(name) + ": strokes down and up");
    }
}

static void headers_and_lengths()
{
    for (const char *name : {"Measure Header.gp3", "Measure Header.gp4", "Measure Header.gp5"})
    {
        const auto s = load(name);
        const std::string n = name;
        check(s.bars.size() == 3 && s.bars[1].numerator == 3 && s.bars[1].denominator == 4 && s.bars[2].numerator == 4,
              n + ": a bar of 3/4 between two of 4/4");
        check(s.bars[1].marker == "Marker" && s.bars[0].marker.empty(), n + ": a section's name");
        check(s.bars[0].repeat_close > 0 && s.bars[1].alternate != 0, n + ": a repeat and an ending");
    }
    const auto repeat = load("Repeat.gp5");
    check(repeat.bars[0].repeat_open && repeat.bars[4].repeat_open && repeat.bars[7].repeat_open && !repeat.bars[1].repeat_open,
          "Repeat.gp5: where repeats open");
    check(repeat.bars[0].tempo == 400.0, "Repeat.gp5: the song's tempo");

    const auto d = load("Duration.gp3");
    auto lengths = [&](int b)
    {
        std::vector<double> out;
        for (const auto &beat : d.tracks[0].bars[(size_t)b])
            out.push_back(beat.length);
        return out;
    };
    check(lengths(3) == std::vector<double>({1.5, 0.5, 1.0, 1.0}), "Duration.gp3: a dotted quarter");
    check(lengths(4).size() == 6 && std::abs(lengths(4)[0] - 2.0 / 3.0) < 1e-9, "Duration.gp3: triplets");
    check(lengths(5).size() == 13 && std::abs(lengths(5)[0] - 4.0 / 13.0) < 1e-9, "Duration.gp3: thirteen in the time of eight");

    const auto rse = load("RSE.gp5");
    check(rse.tracks.size() == 2 && rse.tracks[1].name == "Track 2" && rse.tracks[0].tuning == std::vector<int>({40, 45, 50, 55, 59, 64}),
          "RSE.gp5: two tracks, their names and tuning (lowest first)");
    const auto chords = load("Chords.gp5");
    check(!chords.tracks[0].bars[0].empty() && chords.tracks[0].bars[0][0].notes.size() == 5, "Chords.gp5: a chord's notes");
}

// a file all the way to the plugin's guitars and patterns
static void as_guitars()
{
    TabReport r;
    const auto g = TabImport::guitars(load("Measure Header.gp5"), r);
    check(g.size() == 1 && g[0].order == std::vector<int>({0, 0, 1, 2}), "Measure Header.gp5: the first bar repeated, then the ending and the last bar");
    check(g.size() == 1 && g[0].patterns.size() == 3, "Measure Header.gp5: a guitar, a pattern at each change");
    check(g.size() == 1 && g[0].patterns[1].name == "Marker" && g[0].patterns[1].beats_per_bar == 3,
          "Measure Header.gp5: the section's pattern, its name and its 3/4");
    const auto two = TabImport::guitars(load("RSE.gp5"), r);
    check(two.size() == 2 && two[1].name == "Track 2", "RSE.gp5: a guitar for each track");
}

static void refuses_what_is_not_a_tab()
{
    TabReport r;
    bool threw = false;
    try
    {
        std::vector<std::uint8_t> junk(64, 7);
        GpReader::read(junk, r);
    }
    catch (const std::runtime_error &)
    {
        threw = true;
    }
    check(threw, "junk is refused");
    threw = false;
    try
    {
        auto bytes = bytes_of(fixture("Effects.gp5"));
        bytes.resize(bytes.size() / 2);
        GpReader::read(bytes, r);
    }
    catch (const std::runtime_error &)
    {
        threw = true;
    }
    check(threw, "a cut file is refused");
}

int main(int argc, char **argv)
{
    if (argc > 1)
    {
        TabReport r;
        try
        {
            size_t unread = 0;
            const auto s = GpReader::read(bytes_of(argv[1]), r, &unread);
            dump(s, r);
            std::printf("%zu bytes unread\n", unread);
        }
        catch (const std::exception &e)
        {
            std::printf("error: %s\n", e.what());
            return 1;
        }
        return 0;
    }
    every_file_reads();
    effects();
    harmonics();
    slides();
    ties_and_voices();
    strokes();
    headers_and_lengths();
    as_guitars();
    refuses_what_is_not_a_tab();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
