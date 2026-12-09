// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// One edit of a pattern's roll, as the global history keeps it: the guitar and pattern it was made on, what the
// pattern was (its text form, see Song::to_text) and what it became. Undoing it writes the old text back to that
// pattern, whichever pattern is shown, and shows it.
#pragma once

#include <string>

#include <juce_data_structures/juce_data_structures.h>

class GRMGuitarProcessor;

class PatternEdit : public juce::UndoableAction
{
public:
    // alreadyDone: the pattern already holds `after` (the roll wrote it as the user edited): the first perform, the
    // one that records the edit, writes nothing
    PatternEdit(GRMGuitarProcessor &processor, int guitar, int pattern, std::string before, std::string after, bool alreadyDone);

    bool perform() override;
    bool undo() override;
    int getSizeInUnits() override; // kilobytes of text: the history is bounded by what it holds, not by a count
    // two edits of one pattern in the same transaction (a gesture) are one: from the first's before to the last's after
    juce::UndoableAction *createCoalescedAction(juce::UndoableAction *next) override;

private:
    bool write(const std::string &text);

    GRMGuitarProcessor &processor;
    const int guitar, pattern;
    const std::string before, after;
    bool alreadyDone;
};
