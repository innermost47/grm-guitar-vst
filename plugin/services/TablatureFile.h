// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// TablatureFile.h
//
// A tablature file (Guitar Pro, later TuxGuitar) opened as the plugin's guitars: read, cut into patterns and their
// arrangement (core/tab), with what it gives and what it leaves out worded for the dialog that asks before opening.
#pragma once

#include <vector>

#include <JuceHeader.h>

#include "../../models/tab.hpp"

class TablatureFile
{
public:
    struct Opened
    {
        juce::String name; // the song's title, or the file's name
        std::vector<grmg::models::TabGuitar> guitars;
        grmg::models::TabReport report;
        juce::String error; // not empty: the file could not be read
    };

    static Opened open(const juce::File &file);

    // the file picker's patterns ("*.gp3;*.gp4;*.gp5")
    static juce::String patterns();

    // what opening it does, for the dialog
    static juce::String summary(const Opened &opened);
};
