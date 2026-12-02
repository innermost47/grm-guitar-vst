// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#include "StepSelection.h"

#include <algorithm>

void StepSelection::add(int step)
{
    if (step >= 0)
        steps.insert(step);
}

void StepSelection::setRange(int from, int to)
{
    steps.clear();
    for (int s = std::max(0, from); s < to; ++s)
        steps.insert(s);
}

void StepSelection::shift(int by)
{
    std::set<int> moved;
    for (int s : steps)
        if (s + by >= 0)
            moved.insert(s + by);
    steps = std::move(moved);
}

ui::StepClip StepSelection::take(const std::vector<double> &lane) const
{
    ui::StepClip clip;
    if (steps.empty())
        return clip;
    for (int s = first(); s <= last() && s < (int)lane.size(); ++s)
    {
        clip.values.push_back(lane[(size_t)s]);
        clip.taken.push_back(contains(s));
    }
    return clip;
}
