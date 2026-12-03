// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// A tablature as every format gives it (Guitar Pro 3 to 8, TuxGuitar), before it becomes guitars and patterns: the
// bars of the score (signature, tempo, sections, repeats) and, for each track, what each of its bars plays. Times in
// quarter notes; strings counted from the lowest (0), as on the roll; a note's attack is its own (a hammered note is
// legato, even if the format marks the note before it).
#pragma once

#include <array>
#include <string>
#include <tuple>
#include <vector>

#include "core.hpp"

namespace grmg
{
    class Song;

    namespace models
    {
        struct TabNote
        {
            int string = 0;
            int fret = 0;
            double velocity = 0.8;
            bool tie = false; // the note before on its string goes on (no new attack)
            bool dead = false, palm = false, let_ring = false, staccato = false;
            int attack = RollNote::picked;
            std::vector<BendPoint> bend; // over the note's length, as on the roll
            double vibrato = 0.0;        // semitones, lowest to highest
            int harmonic = RollNote::no_harmonic;
            int harmonic_n = 0;      // touched or pinched: its rank (0: where the pick falls)
            bool natural = false;    // a natural harmonic: `fret` is where the finger touches an open string
            auto tied() const
            {
                return std::tie(string, fret, velocity, tie, dead, palm, let_ring, staccato, attack, bend, vibrato, harmonic,
                                harmonic_n, natural);
            }
            bool operator==(const TabNote &o) const { return tied() == o.tied(); }
        };

        struct TabBeat
        {
            double start = 0.0, length = 1.0; // in the bar
            enum Stroke
            {
                no_stroke = 0,
                down = 1,
                up = 2
            };
            int stroke = no_stroke;
            std::vector<TabNote> notes; // none: a rest
            auto tied() const { return std::tie(start, length, stroke, notes); }
            bool operator==(const TabBeat &o) const { return tied() == o.tied(); }
        };

        // a bar of the score, shared by every track
        struct TabMasterBar
        {
            int numerator = 4, denominator = 4;
            double tempo = 120.0;  // quarters a minute
            std::string marker;    // a section's name starting here
            bool repeat_open = false;
            int repeat_close = 0;  // plays this many times in all (0: no repeat closes here)
            int alternate = 0;     // the endings this bar is part of (bit k: ending k + 1)
            double quarters() const { return numerator * 4.0 / denominator; }
        };

        struct TabTrack
        {
            std::string name;
            std::vector<int> tuning; // the open strings' MIDI notes, lowest first
            int capo = 0;
            bool percussion = false;
            std::vector<std::vector<TabBeat>> bars; // one per master bar
        };

        struct TabScore
        {
            std::string title, artist;
            std::vector<TabMasterBar> bars;
            std::vector<TabTrack> tracks;
        };

        // a note as it sounds while a tablature is written, from start to end (quarters), with its stroke
        struct TabSounding
        {
            double start = 0.0, end = 0.0;
            TabNote note;
            int stroke = TabBeat::no_stroke;
        };

        // bars of the score played as one pattern, in the order they play (a repeat unfolded)
        struct TabSection
        {
            std::vector<int> bars;
            std::string name;
        };

        // a guitar of the plugin, from a track or to one: its name, tuning and patterns
        struct TabGuitar
        {
            std::string name;
            std::array<int, 6> open{{40, 45, 50, 55, 59, 64}};
            std::vector<Song> patterns;
        };

        // a song of the plugin: its guitars, and the order their patterns play in (pattern k of every guitar together;
        // a pattern played again comes back in the order: the arrangement)
        struct TabSong
        {
            std::vector<TabGuitar> guitars;
            std::vector<int> order;
        };

        // what an import or an export could not keep as it was, said to the user
        struct TabReport
        {
            std::vector<std::string> lines;
        };
    }
}
