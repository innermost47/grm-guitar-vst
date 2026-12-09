// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// dice.hpp
//
// The player's luck, drawn by what it is for, not by when it is asked. A generator that hands out numbers in
// sequence ties every draw to all the draws made before it: add one note and every note after it (or, drawn string
// by string, on the strings after it) gets another number, so the player seems to play the whole song again. Here a
// draw is a pure function of the seed, its purpose and where the roll writes the thing it is for (the beat to the
// 1/960 and the string): the same note, on the same seed, is played the same way wherever the other notes are.
#pragma once

#include <cmath>
#include <cstdint>

namespace grmg
{
    class Dice
    {
    public:
        // what a draw is for: two purposes never share a number, even for the same note
        enum class Purpose : std::uint32_t
        {
            player = 1,      // the seed of the live player (accents, signature, drift, error of the gesture)
            legato_timing,   // a note born from the fretting hand: its timing error
            pinch_delay,     // fingers plucking together: when each one goes
            pinch_force,     // ... and how hard
            miss,            // a stroke that misses its last string
            brush,           // ... that brushes the next one
            choke,           // ... that chokes one string of the chord
            choke_pick,      // ... and which one
            lift_before,     // how long before a stroke the hand leaves its shape
            release_before,  // ... the same, for a note that ends under a hand leaving for a new chord shape
            release_spread,  // the strings of a chord are left a few milliseconds apart
            finger_lead,     // a single finger moves at the last moment before the pick
            lift_time,       // the hand lifts off the old fret
            land_time,       // the hand lands on the new one
            vibrato_rate,    // the rate of a vibrato
            squeeze          // how hard a fretting finger presses
        };

        Dice() = default;
        explicit Dice(std::uint32_t seed) : seed_(seed) {}

        // 64 well-mixed bits
        std::uint64_t bits(Purpose why, long beat, int slot, unsigned draw = 0) const
        {
            std::uint64_t x = seed_;
            x = mix(x ^ (static_cast<std::uint64_t>(why) << 32 | draw));
            x = mix(x ^ static_cast<std::uint64_t>(beat));
            return mix(x ^ (static_cast<std::uint64_t>(static_cast<std::int64_t>(slot)) * 0x9E3779B97F4A7C15ull));
        }

        // in [0, 1)
        double uniform(Purpose why, long beat, int slot, unsigned draw = 0) const
        {
            return static_cast<double>(bits(why, beat, slot, draw) >> 11) * (1.0 / 9007199254740992.0);
        }

        // one of `count` (count > 0)
        std::size_t pick(Purpose why, long beat, int slot, std::size_t count) const
        {
            return static_cast<std::size_t>(uniform(why, beat, slot) * static_cast<double>(count));
        }

        // a normal draw (mean 0, deviation 1)
        double normal(Purpose why, long beat, int slot) const
        {
            const double u1 = 1.0 - uniform(why, beat, slot, 0); // (0, 1]: the logarithm stays finite
            const double u2 = uniform(why, beat, slot, 1);
            return std::sqrt(-2.0 * std::log(u1)) * std::cos(2.0 * 3.14159265358979323846 * u2);
        }

    private:
        // splitmix64's finaliser
        static std::uint64_t mix(std::uint64_t x)
        {
            x += 0x9E3779B97F4A7C15ull;
            x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
            x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
            return x ^ (x >> 31);
        }

        std::uint32_t seed_ = 0;
    };
}
