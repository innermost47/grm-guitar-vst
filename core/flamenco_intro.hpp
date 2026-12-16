// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#pragma once
#include "gesture_generator.hpp"

namespace grmg
{
    // Patio de luz. Six twelve-beat cycles starting on the accented twelve.
    class FlamencoIntro
    {
        using Shape = std::array<int, NUM_STRINGS>;

    public:
        static Song part(bool lead)
        {
            Song s = Song::blank(INTRO_BARS, INTRO_BEATS);
            s.tempo = INTRO_TEMPO;
            s.name = lead ? "Patio de luz - Falseta" : "Patio de luz - Compas";
            s.grouping = {3, 3, 2, 2, 2};
            s.key = 4;
            s.scale = 5; // E Phrygian, with G sharp in the cadences
            if (lead)
                melody(s);
            else
                rhythm(s);
            s.sort();
            shapePhrases(s, lead);
            return s;
        }

    private:
        static void note(Song &s, double beat, int string, int fret, double length, double velocity,
                         bool slur = false)
        {
            models::RollNote n;
            n.start = beat;
            n.string = string;
            n.fret = fret;
            n.length = length;
            n.velocity = velocity;
            n.end = models::RollNote::stop;
            if (slur)
                n.attack = models::RollNote::legato;
            if (length > 1 && fret > 0)
                n.vibrato = 0.12;
            s.notes.push_back(n);
        }

        static void rhythm(Song &s)
        {
            constexpr Shape chords[] = {{{0,2,2,1,0,0}}, {{1,-1,3,2,1,0}}, {{3,2,0,0,0,3}},
                {{-1,0,2,2,1,0}}, {{-1,-1,0,2,3,1}}, {{-1,3,2,0,1,0}}, {{-1,2,1,2,0,2}}};
            constexpr const char *names[] = {"E", "Fmaj7", "G", "Am", "Dm", "C", "B7"};
            constexpr int changes[][5] = {{0,1,0,1,0}, {3,2,1,1,0}, {3,4,5,6,0},
                                         {3,2,1,1,0}, {4,3,2,1,0}, {3,2,1,1,0}};
            constexpr int accents[] = {0,3,6,8,10};
            for (int bar = 0; bar < INTRO_BARS; ++bar)
            {
                for (int group = 0; group < 5; ++group)
                {
                    const double b = bar * INTRO_BEATS + accents[group];
                    const int chord = changes[bar][group];
                    const auto &shape = chords[chord];
                    const int bass = shape[0] >= 0 ? 0 : shape[1] >= 0 ? 1 : 2;
                    auto hit = [&](double at, double length, double force, bool up, bool high)
                    {
                        models::RollStrum st;
                        st.start = b + at;
                        st.length = length;
                        st.velocity = force;
                        st.frets = shape;
                        st.chord = names[chord];
                        if (high)
                            for (int i = 0; i < 3; ++i) st.frets[(size_t)i] = -1;
                        s.strums.push_back(st);
                        s.set_pick(st.start, up ? -0.31 : 0.44);
                    };
                    if (bar == INTRO_BARS - 1 && group == 4)
                    {
                        hit(0, 1.65, 1.0, false, false);
                        s.stops.push_back(b + 1.72);
                    }
                    else if (bar == 2 || (bar == 4 && group < 2))
                    {
                        note(s, b, bass, shape[(size_t)bass], 1.85, 0.93);
                        for (int i = 1; i < (group < 2 ? 6 : 4); ++i)
                        {
                            const int string = 5 - std::abs(3 - i);
                            note(s, b + i * 0.5, string, shape[(size_t)string], std::min(0.85, (group < 2 ? 3.0 : 2.0) - i * 0.5 - 0.04), 0.56 + i * 0.035);
                        }
                    }
                    else if (group == 3 || (bar == 5 && group == 2))
                    {
                        // Three quick brushes resolving to the closing downstroke.
                        note(s, b, bass, shape[(size_t)bass], 0.78, 0.95);
                        hit(1, 0.24, 0.55, false, true);
                        hit(1.25, 0.24, 0.66, true, true);
                        hit(1.5, 0.42, 0.8, false, false);
                    }
                    else if (group < 2)
                    {
                        if (bar == 0 && group == 0)
                        {
                            hit(0, 0.30, 0.88, false, false);
                            hit(1.0 / 3, 0.27, 0.60, true, true);
                            hit(2.0 / 3, 0.30, 0.78, false, false);
                        }
                        else
                            hit(0, 0.80, 0.9, false, false);
                        note(s, b + 1, bass, shape[(size_t)bass], 0.44, 0.74);
                        hit(1.5, 0.38, 0.57, true, true);
                        hit(2, 0.45, 0.72, false, true);
                        if (bar % 2) hit(2.5, 0.36, 0.48, true, true);
                    }
                    else
                    {
                        hit(0, 1.07, 0.91, false, false);
                        if (group == 2 || bar == 1) hit(1.5, 0.38, 0.58, true, true);
                    }
                }
            }
        }

        static void melody(Song &s)
        {
            // Half-beats. Zero sustains, negative values leave space for the other guitarist.
            constexpr int line[][24] = {
                {-1, 0, 64,65,68,69, 72,0,69,68,65,0, 64,0,0,-1, 62,64,65,62, 64,0,0,-1},
                {69,0,72,71,69,67, 67,0,64,62,59,0, 60,62,65,69, 68,65,64,62, 59,0,64,68},
                {69,0,0,0,-1,72, 74,0,77,76,74,0, 72,0,67,0, 66,0,63,0, 64,0,-1,0},
                {-1,0,60,64,69,72, 71,0,67,71,74,0, 77,76,74,72, 69,68,65,62, 64,0,0,68},
                {69,0,74,0,72,74, 76,0,72,71,69,0, 71,74,79,77, 76,74,72,69, 68,0,64,-1},
                {76,0,72,71,69,72, 74,71,67,64,62,59, 60,62,65,69, 72,69,65,0, 64,0,0,-1}};
            for (int bar = 0; bar < INTRO_BARS; ++bar)
                for (int j = 0; j < 24; ++j)
                {
                    const int midi = line[bar][j];
                    if (midi <= 0) continue;
                    const double b = bar * INTRO_BEATS + 0.5 * j;
                    const int string = midi >= 64 ? 5 : 4;
                    const int fret = midi - TUNINGS[0].midi[string];
                    int slots = 1;
                    while (j + slots < 24 && line[bar][j + slots] == 0) ++slots;
                    const bool accent = j == 0 || j == 6 || j == 12 || j == 16 || j == 20;
                    const bool slur = !accent && j % 2 && !s.notes.empty() && s.notes.back().string == string &&
                        s.notes.back().start + 0.5 == b && std::abs(s.notes.back().fret - fret) <= 2 &&
                        s.notes.back().fret != fret;
                    if (slur) s.notes.back().length = 0.5;
                    if (bar == 5 && j == 18)
                    {
                        note(s, b, 5, 1, 1.0 / 3, 0.88);
                        note(s, b + 1.0 / 3, 5, 3, 1.0 / 3, 0.76, true);
                        note(s, b + 2.0 / 3, 5, 1, 0.31, 0.85, true);
                    }
                    else if (bar == 3 && j == 12)
                    {
                        note(s, b, 5, 12, 0.25, 0.79);
                        note(s, b + 0.25, 5, 13, 0.25, 0.92, true);
                    }
                    else
                        note(s, b, string, fret, slots * 0.5 - 0.035, accent ? 0.99 : j % 2 ? 0.72 : 0.86, slur);
                }
        }

        static void shapePhrases(Song &s, bool lead)
        {
            constexpr int dynamics[][INTRO_BARS] = {{3,6,2,3,0,3},{0,7,2,0,3,1}};
            constexpr int timing[][INTRO_BARS] = {{8,2,7,8,2,9},{7,8,1,5,8,9}};
            for (int bar = 0; bar < INTRO_BARS; ++bar)
            {
                const int n = INTRO_BEATS * FEEL_BASE;
                models::Gesture g;
                g.phase = lead ? 0.36 : 0;
                g.start = 0.38;
                g.end = 0.83;
                g.variation = lead ? 0.45 : 0.34;
                g.smooth = bar == 2 ? 0.85 : 0.52;
                g.shape = dynamics[lead][bar];
                g.amount = lead ? 0.57 : 0.72;
                GestureGenerator::apply(s, FEEL_BASE, bar * n, n, g);
                g.lane = 1;
                g.shape = timing[lead][bar];
                g.amount = lead ? 0.49 : 0.28;
                g.source = 0;
                g.link = -0.18;
                GestureGenerator::apply(s, FEEL_BASE, bar * n, n, g);
                g.lane = 2;
                g.shape = bar == 5 ? 1 : bar == 2 ? 5 : bar % 2 ? 8 : 4;
                g.link = -0.63;
                g.amount = lead ? 0.012 : bar == 2 ? 0.035 : 0.085;
                GestureGenerator::apply(s, FEEL_BASE, bar * n, n, g);
            }
        }
    };
} // namespace grmg
