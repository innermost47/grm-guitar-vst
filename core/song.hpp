// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// The guitar roll: what is written for the guitar, string by string.
// A note belongs to a string and a fret: it rings until its end or until the string is played again (one string
// plays one note at a time, as on a guitar). A strum is a chord shape swept by the pick, down or up.
// Times in beats (quarter notes). Plain data, saved as text in the plugin state.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "../constants/core.hpp"
#include "feel_curve.hpp"
#include "meter.hpp"

namespace grmg
{

    class Song
    {
    public:
        std::string name; // the section it plays ("Verse", "Solo"...), empty: none
        int bars = 4;
        int beats_per_bar = 4;
        double tempo = 90.0; // used when the host gives none (standalone)
        std::vector<models::RollNote> notes;
        std::vector<models::RollStrum> strums;
        // hand stops: at these beats a hand is laid flat on every string, whatever rings stops there
        std::vector<double> stops;

        // the loop: between two flags of the ruler (beats); loop_end < 0: the end of the song
        double loop_start = 0.0, loop_end = -1.0;
        int key = 0, scale = 0; // the key and scale of the song (chords.hpp): harmonizing follows them
        // how the bar is felt: its beats' groups (empty: the usual), its Feel preset and lanes (empty: the preset's)
        std::vector<int> grouping;
        int feel_preset = FEEL_NATURAL;
        models::FeelLanes feel;
        static constexpr int MAX_BARS = 256;

        double length_beats() const { return (double)bars * beats_per_bar; }
        Meter meter() const { return Meter(beats_per_bar, grouping); }
        int steps() const { return bars * beats_per_bar * 4; }
        // the Feel as the player plays it (the lanes, or the preset's)
        FeelCurve feel_curve() const { return FeelCurve(feel, feel_preset, meter(), steps()); }
        double max_beats() const { return (double)MAX_BARS * beats_per_bar; }

        // where the loop is, inside the song (the whole song if the flags are not set or out of it)
        std::pair<double, double> loop_range() const
        {
            const double len = length_beats();
            const double a = std::min(std::max(loop_start, 0.0), len);
            const double b = loop_end < 0 ? len : std::min(std::max(loop_end, 0.0), len);
            if (b <= a + 1e-9)
                return {0.0, len};
            return {a, b};
        }

        // the notes and strums that start in [a, b), moved so that a is their 0
        Song section(double a, double b) const
        {
            Song out = *this;
            out.notes.clear();
            out.strums.clear();
            for (auto n : notes)
                if (n.start >= a - 1e-9 && n.start < b - 1e-9)
                {
                    n.start -= a;
                    out.notes.push_back(n);
                }
            for (auto t : strums)
                if (t.start >= a - 1e-9 && t.start < b - 1e-9)
                {
                    t.start -= a;
                    out.strums.push_back(t);
                }
            out.stops.clear();
            for (double t : stops)
                if (t >= a - 1e-9 && t < b - 1e-9)
                    out.stops.push_back(t - a);
            out.bars = std::max(1, (int)std::ceil((b - a) / beats_per_bar - 1e-9));
            if (!feel.empty())
            { // the lanes from a, over the section's bars (the curve repeats the lanes past their end)
                const auto whole = feel_curve();
                out.feel = {};
                for (int s = 0; s < out.steps(); ++s)
                {
                    const double beat = a + 0.25 * s;
                    out.feel.force.push_back(whole.force(beat));
                    out.feel.timing.push_back(whole.timing(beat));
                    out.feel.palm.push_back(whole.palm(beat));
                }
            }
            out.loop_start = 0.0;
            out.loop_end = -1.0;
            return out;
        }

        // the strings of a chord an arpeggio slot picks (arpeggio_slot of grm_guitar.py)
        static std::vector<int> arpeggio_slot(const int *frets, const std::string &slot)
        {
            std::vector<int> played, basses, chosen;
            for (int i = 0; i < 6; ++i)
                if (frets[i] >= 0)
                    played.push_back(i);
            for (int i : played)
                if (i <= 2)
                    basses.push_back(i);
            if (basses.empty() && !played.empty())
                basses.push_back(played[0]);
            std::string token = slot;
            if (token.rfind("B2", 0) == 0)
            {
                if (basses.size() > 1)
                    chosen.push_back(basses[1]);
                token = token.substr(2);
            }
            else if (token.rfind("B", 0) == 0)
            {
                if (!basses.empty())
                    chosen.push_back(basses[0]);
                token = token.substr(1);
            }
            for (char ch : token)
            {
                const int i = 6 - (ch - '0');
                if (i >= 0 && i < 6 && frets[i] >= 0)
                    chosen.push_back(i);
            }
            return chosen;
        }

        void remove_range(double from, double to)
        {
            notes.erase(std::remove_if(notes.begin(), notes.end(), [&](const models::RollNote &n)
                                       { return n.start >= from - 1e-9 && n.start < to - 1e-9; }),
                        notes.end());
            strums.erase(std::remove_if(strums.begin(), strums.end(), [&](const models::RollStrum &s)
                                        { return s.start >= from - 1e-9 && s.start < to - 1e-9; }),
                         strums.end());
        }

        // the chord shape sounding at `beat` (frets per string, -1 not played) and its name: the strum or the notes
        // there; nothing there: all -1
        std::pair<std::array<int, 6>, std::string> shape_at(double beat) const
        {
            std::array<int, 6> f{{-1, -1, -1, -1, -1, -1}};
            std::string chord;
            double since = -1e300;
            for (const auto &t : strums)
                if (t.start <= beat + 1e-9 && beat < t.start + std::max(t.length, 0.25) - 1e-9 && t.start > since)
                {
                    f = t.frets;
                    chord = t.chord;
                    since = t.start;
                }
            if (since > -1e299)
                return {f, chord};
            for (const auto &n : notes)
                if (n.start <= beat + 1e-9 && beat < n.start + n.length - 1e-9 && !n.dead)
                    f[(size_t)n.string] = n.fret;
            return {f, chord};
        }

        // A strum pattern from `from` to `to` (beats, any length). Where a chord is already written (a strum, or notes
        // held together) the strums keep it: the pattern only gives the rhythm; elsewhere they take `fallback`.
        // What was there is replaced by the strums (one way of playing at a time).
        void fill_strums_range(double from, double to, int pattern, const std::array<int, 6> &fallback, const std::string &fallback_name,
                               double ring_beats)
        {
            std::vector<std::pair<std::array<int, 6>, std::string>> shapes;
            const char *steps = STRUM_PATTERNS[pattern].steps;
            const size_t n = std::char_traits<char>::length(steps);
            std::vector<models::RollStrum> made;
            for (double b = from; b < to - 1e-9; b += 4.0)
            {
                for (size_t k = 0; k < n; ++k)
                {
                    const char c = steps[k];
                    if (c == '.')
                        continue;
                    models::RollStrum s;
                    s.start = b + 0.25 * (double)k;
                    if (s.start >= to - 1e-9)
                        break;
                    size_t next = k + 1;
                    while (next < n && steps[next] == '.')
                        ++next;
                    s.length = std::min({ring_beats, 0.25 * (double)((next >= n ? n : next) - k), to - s.start});
                    s.up = c == 'u';
                    s.palm = c == 'x';
                    s.velocity = 0.8;
                    auto here = shape_at(s.start);
                    bool any = false;
                    for (int f : here.first)
                        any |= f >= 0;
                    s.frets = any ? here.first : fallback;
                    s.chord = any ? here.second : fallback_name;
                    made.push_back(s);
                }
            }
            remove_range(from, to);
            // what still rings into the range from before it stops where the strums start
            for (auto &note : notes)
                if (note.start < from && note.start + note.length > from)
                    note.length = from - note.start;
            for (auto &m : made)
                strums.push_back(m);
            sort();
        }

        // an arpeggio from `from` to `to`: one slot per eighth, on the chord written there (or `fallback`)
        void fill_arpeggio_range(double from, double to, int pattern, const std::array<int, 6> &fallback, double ring_beats)
        {
            std::vector<models::RollNote> made;
            int k = 0;
            for (double b = from; b < to - 1e-9; b += 0.5, ++k)
            {
                auto here = shape_at(b);
                bool any = false;
                for (int f : here.first)
                    any |= f >= 0;
                const auto frets = any ? here.first : fallback;
                for (int i : arpeggio_slot(frets.data(), ARPEGGIO_PATTERNS[pattern].slots[k % 8]))
                {
                    models::RollNote nn;
                    nn.string = i;
                    nn.fret = frets[(size_t)i];
                    nn.start = b;
                    nn.length = std::min(ring_beats, to - b);
                    nn.velocity = i <= 2 ? 0.9 : 0.7; // the thumb on the bass is heavier
                    made.push_back(nn);
                }
            }
            remove_range(from, to);
            for (auto &m : made)
                notes.push_back(m);
            trim_overlaps();
            sort();
        }

        // a strum pattern over `count` bars from bar `bar`, with one chord shape
        void fill_strums(int bar, int count, int pattern, int chord, double ring_beats)
        {
            const double from = bar * beats_per_bar, to = (bar + count) * beats_per_bar;
            remove_range(from, to);
            const char *steps = STRUM_PATTERNS[pattern].steps;
            const size_t n = std::char_traits<char>::length(steps);
            for (double b = from; b < to - 1e-9; b += 4.0)
            {
                for (size_t k = 0; k < n; ++k)
                {
                    const char c = steps[k];
                    if (c == '.')
                        continue;
                    models::RollStrum s;
                    s.start = b + 0.25 * (double)k;
                    if (s.start >= to - 1e-9)
                        break;
                    // a strum rings until the next one (or `ring_beats`)
                    size_t next = k + 1;
                    while (next < n && steps[next] == '.')
                        ++next;
                    s.length = std::min(ring_beats, 0.25 * (double)(next - k));
                    if (next >= n)
                        s.length = std::min(ring_beats, 0.25 * (double)(n - k));
                    s.up = c == 'u';
                    s.palm = c == 'x';
                    s.velocity = 0.8;
                    for (int i = 0; i < 6; ++i)
                        s.frets[(size_t)i] = CHORD_SHAPES[chord].frets[i];
                    s.chord = CHORD_SHAPES[chord].name;
                    strums.push_back(s);
                }
            }
            sort();
        }

        // an arpeggio over `count` bars: one slot per eighth; every note rings until its string plays again
        void fill_arpeggio(int bar, int count, int pattern, int chord, double ring_beats)
        {
            const double from = bar * beats_per_bar, to = (bar + count) * beats_per_bar;
            remove_range(from, to);
            const int *frets = CHORD_SHAPES[chord].frets;
            int k = 0;
            for (double b = from; b < to - 1e-9; b += 0.5, ++k)
            {
                for (int i : arpeggio_slot(frets, ARPEGGIO_PATTERNS[pattern].slots[k % 8]))
                {
                    models::RollNote n;
                    n.string = i;
                    n.fret = frets[i];
                    n.start = b;
                    n.length = ring_beats;
                    n.velocity = i <= 2 ? 0.9 : 0.7; // the thumb on the bass is heavier
                    notes.push_back(n);
                }
            }
            trim_overlaps();
            sort();
        }

        void sort()
        {
            std::sort(notes.begin(), notes.end(), [](const models::RollNote &a, const models::RollNote &b)
                      { return a.start < b.start - 1e-9 || (std::abs(a.start - b.start) <= 1e-9 && a.string < b.string); });
            std::sort(strums.begin(), strums.end(), [](const models::RollStrum &a, const models::RollStrum &b)
                      { return a.start < b.start; });
            std::sort(stops.begin(), stops.end());
            stops.erase(std::unique(stops.begin(), stops.end(), [](double a, double b)
                                    { return std::abs(a - b) < 1e-6; }),
                        stops.end());
        }

        // ------------------------------------------------------------ one string, one note at a time
        // The notes of a string never overlap: a note ends at the latest where the next one on its string starts.
        // One problem per note that starts before the notes before it on its string have ended.
        std::vector<models::Problem> overlaps() const
        {
            std::vector<models::Problem> out;
            for (int i = 0; i < NUM_STRINGS; ++i)
            {
                std::vector<std::pair<double, double>> spans;
                for (const auto &n : notes)
                    if (n.string == i)
                        spans.push_back({n.start, n.start + n.length});
                std::sort(spans.begin(), spans.end());
                double end = -1e300;
                for (const auto &[from, to] : spans)
                {
                    if (from < end - 1e-9)
                        out.push_back({from, "notes overlap on string " + std::to_string(NUM_STRINGS - i)});
                    end = std::max(end, to);
                }
            }
            return out;
        }

        // is there room on `string` for a note from `start` for `length` beats?
        bool string_free(int string, double start, double length) const
        {
            for (const auto &n : notes)
                if (n.string == string && n.start < start + length - 1e-9 && start < n.start + n.length - 1e-9)
                    return false;
            return true;
        }

        // every note cut where the next one on its string starts (a note rings until its string plays again, so
        // what is heard stays): for what a generator writes with a ring time longer than the gap to the next note
        void trim_overlaps()
        {
            for (int i = 0; i < NUM_STRINGS; ++i)
            {
                std::vector<models::RollNote *> row;
                for (auto &n : notes)
                    if (n.string == i)
                        row.push_back(&n);
                std::sort(row.begin(), row.end(), [](const models::RollNote *a, const models::RollNote *b)
                          { return a->start < b->start; });
                for (size_t k = 1; k < row.size(); ++k)
                    if (row[k]->start > row[k - 1]->start + 1e-9)
                        row[k - 1]->length = std::min(row[k - 1]->length, row[k]->start - row[k - 1]->start);
            }
        }

        // ------------------------------------------------------------ text form (plugin state)
        // a note's articulation after its other fields, when it has one: attack, vibrato, bend points (at, semitones),
        // harmonic and its number
        static void read_articulation(std::istream &in, models::RollNote &n)
        {
            int attack = 0;
            size_t points = 0;
            if (!(in >> attack >> n.vibrato >> points))
            {
                in.clear();
                n.vibrato = 0.0;
                return;
            }
            n.attack = std::clamp(attack, (int)models::RollNote::picked, (int)models::RollNote::slide);
            n.vibrato = std::clamp(n.vibrato, 0.0, VIBRATO_MAX_SEMITONES);
            for (size_t k = 0; k < std::min(points, MAX_BEND_POINTS); ++k)
            {
                models::BendPoint p;
                if (!(in >> p.at >> p.semitones))
                    break;
                n.bend.push_back({std::clamp(p.at, 0.0, 1.0), std::clamp(p.semitones, 0.0, BEND_MAX_SEMITONES)});
            }
            int harmonic = 0, harmonic_n = 0;
            if (in >> harmonic >> harmonic_n)
            {
                n.harmonic = std::clamp(harmonic, (int)models::RollNote::no_harmonic, (int)models::RollNote::pinch);
                n.harmonic_n = std::clamp(harmonic_n, 0, HARMONIC_MAX_N);
            }
            else
                in.clear(); // written before harmonics
        }

        std::string to_text() const
        {
            std::ostringstream o;
            o.precision(10);
            o << "grm-guitar-roll 1\n";
            o << "bars " << bars << " " << beats_per_bar << " " << tempo << "\n";
            if (!name.empty())
                o << "name " << name << "\n";
            if (loop_start > 0 || loop_end >= 0)
                o << "loop " << loop_start << " " << loop_end << "\n";
            if (key != 0 || scale != 0)
                o << "key " << key << " " << scale << "\n";
            for (double t : stops)
                o << "stop " << t << "\n";
            if (!grouping.empty())
            {
                o << "group";
                for (int g : grouping)
                    o << " " << g;
                o << "\n";
            }
            if (feel_preset != FEEL_NATURAL)
                o << "feel_preset " << feel_preset << "\n";
            auto lane = [&](const char *name, const std::vector<double> &v)
            {
                o << name << " " << v.size();
                for (double x : v)
                    o << " " << x;
                o << "\n";
            };
            if (!feel.empty())
            {
                lane("feel_force", feel.force);
                lane("feel_timing", feel.timing);
                lane("feel_palm", feel.palm);
            }
            for (const auto &n : notes)
            {
                o << "note " << n.string << " " << n.fret << " " << n.start << " " << n.length << " " << n.velocity << " "
                  << (n.palm ? 1 : 0) << " " << n.end << " " << (n.dead ? 1 : 0);
                // its articulation, only when it has one (an older version skips the rest of the line)
                if (n.attack != models::RollNote::picked || n.vibrato > 0.0 || !n.bend.empty() ||
                    n.harmonic != models::RollNote::no_harmonic)
                {
                    o << " " << n.attack << " " << n.vibrato << " " << n.bend.size();
                    for (const auto &p : n.bend)
                        o << " " << p.at << " " << p.semitones;
                    o << " " << n.harmonic << " " << n.harmonic_n;
                }
                o << "\n";
            }
            for (const auto &s : strums)
            {
                o << "strum " << s.start << " " << s.length << " " << (s.up ? 1 : 0) << " " << s.velocity << " "
                  << (s.palm ? 1 : 0);
                for (int f : s.frets)
                    o << " " << f;
                o << " " << (s.chord.empty() ? "-" : s.chord) << "\n";
            }
            return o.str();
        }

        bool from_text(const std::string &text)
        {
            std::istringstream in(text);
            std::string word;
            int version = 0;
            if (!(in >> word >> version) || word != "grm-guitar-roll")
                return false;
            Song s;
            while (in >> word)
            {
                if (word == "bars")
                {
                    in >> s.bars >> s.beats_per_bar >> s.tempo;
                }
                else if (word == "name")
                {
                    std::getline(in >> std::ws, s.name);
                }
                else if (word == "loop")
                {
                    in >> s.loop_start >> s.loop_end;
                }
                else if (word == "key")
                {
                    in >> s.key >> s.scale;
                }
                else if (word == "group")
                {
                    std::string rest;
                    std::getline(in, rest);
                    std::istringstream g(rest);
                    for (int beats = 0; g >> beats;)
                        s.grouping.push_back(beats);
                }
                else if (word == "feel_preset")
                {
                    in >> s.feel_preset;
                    s.feel_preset = std::clamp(s.feel_preset, 0, NUM_FEEL_PRESETS - 1);
                }
                else if (word == "feel_force" || word == "feel_timing" || word == "feel_palm")
                {
                    auto &lane = word == "feel_force" ? s.feel.force : (word == "feel_timing" ? s.feel.timing : s.feel.palm);
                    size_t count = 0;
                    in >> count;
                    lane.assign(std::min<size_t>(count, (size_t)MAX_BARS * 12 * 4), 0.0);
                    for (auto &x : lane)
                        in >> x;
                }
                else if (word == "stop")
                {
                    double t = 0;
                    if (in >> t)
                        s.stops.push_back(t);
                }
                else if (word == "note")
                {
                    models::RollNote n;
                    int palm = 0;
                    in >> n.string >> n.fret >> n.start >> n.length >> n.velocity >> palm;
                    n.palm = palm != 0;
                    int end = 0;
                    if (in >> end)
                    {
                        n.end = std::min(std::max(end, 0), 2); // older songs: no ending written (it rings)
                        int dead = 0;
                        if (in >> dead)
                        {
                            n.dead = dead != 0;
                            read_articulation(in, n);
                        }
                        else
                            in.clear();
                    }
                    else
                    {
                        in.clear();
                    }
                    if (n.string >= 0 && n.string < 6)
                        s.notes.push_back(n);
                }
                else if (word == "strum")
                {
                    models::RollStrum t;
                    int up = 0, palm = 0;
                    in >> t.start >> t.length >> up >> t.velocity >> palm;
                    for (auto &f : t.frets)
                        in >> f;
                    in >> t.chord;
                    if (t.chord == "-")
                        t.chord.clear();
                    t.up = up != 0;
                    t.palm = palm != 0;
                    s.strums.push_back(t);
                }
                else
                {
                    std::string rest;
                    std::getline(in, rest);
                }
            }
            if (in.bad())
                return false;
            s.bars = std::max(1, std::min(s.bars, MAX_BARS));
            s.beats_per_bar = std::max(1, std::min(s.beats_per_bar, 12));
            // lanes written in part: none (the preset plays)
            if (s.feel.force.size() != s.feel.timing.size() || s.feel.force.size() != s.feel.palm.size())
                s.feel = {};
            *this = s;
            sort();
            return true;
        }

        // a first song so the roll is not empty (an original riff, grunge in E minor, 118 bpm): verses of palm-muted
        // E5 eighths opening up on their accents, a chorus of open chords hit hard on 2 and 4; its Feel lanes carry
        // the chorus's backbeat and a light palm on its upstrokes
        static Song demo()
        {
            Song s;
            s.bars = 8;
            s.tempo = 118.0;
            s.key = 4;   // E
            s.scale = 1; // natural minor
            const std::array<int, 6> E5{{0, 2, 2, -1, -1, -1}}, G5{{3, 5, 5, -1, -1, -1}}, A5{{-1, 0, 2, 2, -1, -1}},
                C5{{-1, 3, 5, 5, -1, -1}}, B5{{-1, 2, 4, 4, -1, -1}};
            auto hit = [&](double start, double length, const std::array<int, 6> &frets, bool palm, bool up, double velocity,
                           const char *chord)
            {
                models::RollStrum t;
                t.start = start;
                t.length = length;
                t.frets = frets;
                t.palm = palm;
                t.up = up;
                t.velocity = velocity;
                t.chord = chord;
                s.strums.push_back(t);
            };
            // the verse: chugs, then the accents left ringing
            for (int bar = 0; bar < 4; ++bar)
            {
                const double b = 4.0 * bar;
                const int chugs = bar % 2 == 0 ? 6 : 4;
                for (int k = 0; k < chugs; ++k)
                    hit(b + 0.5 * k, 0.5, E5, true, false, k % 2 == 0 ? 0.85 : 0.7, "E5");
                if (bar % 2 == 0)
                {
                    hit(b + 3.0, 0.5, G5, false, false, 0.95, "G5");
                    hit(b + 3.5, 0.5, A5, false, false, 0.95, "A5");
                }
                else if (bar == 1)
                {
                    hit(b + 2.0, 1.0, C5, false, false, 0.95, "C5");
                    hit(b + 3.0, 1.0, B5, false, false, 0.95, "B5");
                }
                else
                {
                    hit(b + 2.0, 0.5, G5, false, false, 0.95, "G5");
                    hit(b + 2.5, 0.5, A5, false, false, 0.9, "A5");
                    hit(b + 3.0, 1.0, B5, false, false, 1.0, "B5");
                }
            }
            // the chorus: open chords in eighths, down on the beats, up between
            const std::pair<int, const char *> chorus[4] = {{1, "Em"}, {6, "C"}, {7, "G"}, {5, "D"}};
            for (int bar = 0; bar < 4; ++bar)
            {
                std::array<int, 6> frets{};
                for (int i = 0; i < 6; ++i)
                    frets[(size_t)i] = CHORD_SHAPES[chorus[bar].first].frets[i];
                for (int k = 0; k < 8; ++k)
                    hit(16.0 + 4.0 * bar + 0.5 * k, 0.5, frets, false, k % 2 == 1, 0.85, chorus[bar].second);
            }
            s.sort();
            // the Feel: the meter's accents, the chorus hit on 2 and 4, a light palm on its upstrokes
            s.feel = FeelCurve::preset_lanes(FEEL_NATURAL, s.meter(), s.steps());
            for (int step = 64; step < s.steps(); ++step)
            {
                const int in_bar = step % 16;
                if (in_bar == 4 || in_bar == 12)
                    s.feel.force[(size_t)step] = 1.0;
                if (in_bar % 4 == 2)
                    s.feel.palm[(size_t)step] = 0.375;
            }
            return s;
        }
    };

} // namespace grmg
