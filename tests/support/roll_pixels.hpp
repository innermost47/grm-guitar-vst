// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// Where things are in a RollView of the interface tests (not scrolled, 72 px a beat after its gutter): the pixel of a
// beat and of a string, to aim a simulated mouse at.
#pragma once

#include "../../plugin/views/RollView.h"

namespace test_support
{
    inline float xOfBeat(double beat) { return 70.0f + (float)(beat * 72.0); }

    // the middle of the lane of `string` (0 the low E, drawn at the bottom)
    inline float yOfString(const RollView &roll, int string)
    {
        const auto rows = roll.stringRows();
        const float lane = (float)(rows.getLength() - 36) / 6.0f;
        return rows.getStart() + (float)(5 - string + 0.5) * lane;
    }
}
