// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// One setting in the global history: a parameter (by its identifier) and the value it had (normalised, 0 to 1) and
// the one it got. Undoing it writes the old value back as a gesture, so the host hears it and can record it.
#pragma once

#include <juce_data_structures/juce_data_structures.h>

class ParameterRecorder;

class ParameterEdit : public juce::UndoableAction
{
public:
    // alreadyDone: the parameter already holds `after` (the user moved it): the first perform, which records the
    // edit, writes nothing
    ParameterEdit(ParameterRecorder &recorder, juce::String id, float before, float after, bool alreadyDone);

    bool perform() override;
    bool undo() override;
    int getSizeInUnits() override { return 1; } // a few bytes: the history is bounded by the text of the patterns

private:
    ParameterRecorder &recorder;
    const juce::String id;
    const float before, after;
    bool alreadyDone;
};
