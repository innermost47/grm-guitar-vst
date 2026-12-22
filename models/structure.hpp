// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// What the guitars and patterns are, as the global history keeps it (lot 3 of the global Ctrl+Z): the number of guitars,
// the one shown and, for each guitar, its patterns (their text form, see Song::to_text), the one being edited, its
// arrangement and the name of its preset. The settings of each guitar are parameters: the history keeps those as
// ParameterEdits.
#pragma once

#include <cstddef>
#include <string>
#include <tuple>
#include <vector>

namespace grmg::models
{
    struct GuitarShape
    {
        std::vector<std::string> patterns;
        int editing = 0;
        std::string arrangement; // Arrangement::to_text
        std::string preset;

        // declared before the operators: a deduced return type must be known where it is used (GCC)
        auto tied() const { return std::tie(patterns, editing, arrangement, preset); }
        bool operator==(const GuitarShape &o) const { return tied() == o.tied(); }
        bool operator!=(const GuitarShape &o) const { return !(*this == o); }
    };

    struct Structure
    {
        int guitars = 1;
        int selected = 0;
        int key = 0, scale = 0, chordRoot = 0, chordQuality = 0;
        std::vector<GuitarShape> shapes; // one for each guitar

        auto tied() const { return std::tie(guitars, selected, key, scale, chordRoot, chordQuality, shapes); }
        bool operator==(const Structure &o) const { return tied() == o.tied(); }
        bool operator!=(const Structure &o) const { return !(*this == o); }

        // the text it holds, in bytes: the history is bounded by what it holds
        std::size_t bytes() const
        {
            std::size_t n = sizeof(*this);
            for (const auto &shape : shapes)
            {
                n += shape.arrangement.size() + shape.preset.size();
                for (const auto &text : shape.patterns)
                    n += text.size();
            }
            return n;
        }
    };
}
