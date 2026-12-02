// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// StepSelection.h
//
// The steps selected in a lane of steps (StepLane): any of them, not only a stretch (a rectangle of selection takes
// the bars it touches, Ctrl+click adds or removes one), as the notes of the roll are selected.
#pragma once

#include <set>
#include <vector>

#include "../../models/ui.hpp"

class StepSelection
{
public:
    bool empty() const { return steps.empty(); }
    bool contains(int step) const { return steps.count(step) > 0; }
    int first() const { return *steps.begin(); } // not empty
    int last() const { return *steps.rbegin(); }  // not empty
    const std::set<int> &all() const { return steps; }

    void clear() { steps.clear(); }
    void add(int step);
    void remove(int step) { steps.erase(step); }
    void setRange(int from, int to); // steps [from, to) only
    void shift(int by);              // every step moved by `by` (those that fall before 0 are dropped)

    // the values of `lane` from the first selected step to the last, and which were selected
    ui::StepClip take(const std::vector<double> &lane) const;

private:
    std::set<int> steps;
};
