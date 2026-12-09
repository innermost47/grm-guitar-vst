// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// The name of the preset a guitar shows, as the global history keeps it: a preset sets many parameters (each its own
// ParameterEdit) and this name, in one step.
#pragma once

#include <juce_data_structures/juce_data_structures.h>

class GRMGuitarProcessor;

class PresetNameEdit : public juce::UndoableAction
{
public:
    // alreadyDone: the guitar already shows `after`: the first perform, which records the edit, writes nothing
    PresetNameEdit(GRMGuitarProcessor &processor, int guitar, juce::String before, juce::String after, bool alreadyDone);

    bool perform() override;
    bool undo() override;
    int getSizeInUnits() override { return 1; }

private:
    GRMGuitarProcessor &processor;
    const int guitar;
    const juce::String before, after;
    bool alreadyDone;
};
