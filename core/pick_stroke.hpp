// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#pragma once

#include <algorithm>
#include <cmath>
#include "../constants/core.hpp"

namespace grmg
{
    // Sign chooses the crossing order. Half travel keeps the instrument's live angle
    // (also the exact legacy strum sound). Zero leaves the entire gesture automatic.
    class PickStroke
    {
    public:
        static int step(double beat) { return (int)std::floor(beat / FEEL_STEP_BEATS + 1e-9); }

        static double alternate(int index) { return index % 2 == 0 ? PICK_LIGHT : -PICK_LIGHT; }

        static bool up(double value, double beat)
        {
            return value == 0.0 ? std::lround(beat / FEEL_STEP_BEATS) % 2 != 0 : value < 0.0;
        }

        static double directed(bool upward, double current = 0.0)
        {
            const double depth = current == 0.0 ? PICK_NOMINAL : std::abs(current);
            return upward ? -depth : depth;
        }

        static double angle(double base, double depth)
        {
            if (depth == 0.0 || depth == PICK_NOMINAL)
                return base;
            if (depth < PICK_NOMINAL)
                return base * depth / PICK_NOMINAL;
            return base + (PICK_MAX_DEGREES - base) * (depth - PICK_NOMINAL) / (1.0 - PICK_NOMINAL);
        }
    };
}
