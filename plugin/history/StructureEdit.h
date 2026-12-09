// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// One change of the structure in the global history: what the guitars and patterns were (models::Structure) and what
// they became (a pattern added, deleted, duplicated or pasted, a guitar added, removed or duplicated, a tablature
// opened). Undoing it writes the old structure back; the settings it moved are ParameterEdits of the same step.
#pragma once

#include <juce_data_structures/juce_data_structures.h>

#include "../../models/structure.hpp"

class GRMGuitarProcessor;

class StructureEdit : public juce::UndoableAction
{
public:
    // alreadyDone: the processor already holds `after` (the operation just made it): the first perform, which records
    // the edit, writes nothing
    StructureEdit(GRMGuitarProcessor &processor, grmg::models::Structure before, grmg::models::Structure after, bool alreadyDone);

    bool perform() override;
    bool undo() override;
    int getSizeInUnits() override; // kilobytes of text, as for a pattern's edit

private:
    GRMGuitarProcessor &processor;
    const grmg::models::Structure before, after;
    bool alreadyDone;
};
