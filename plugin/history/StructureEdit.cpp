// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#include "StructureEdit.h"
#include "../PluginProcessor.h"

StructureEdit::StructureEdit(GRMGuitarProcessor &p, grmg::models::Structure b, grmg::models::Structure a, bool done)
    : processor(p), before(std::move(b)), after(std::move(a)), alreadyDone(done) {}

bool StructureEdit::perform()
{
    if (alreadyDone)
    {
        alreadyDone = false; // a redo writes it
        return true;
    }
    return processor.restoreStructure(after);
}

bool StructureEdit::undo() { return processor.restoreStructure(before); }

int StructureEdit::getSizeInUnits() { return (int)((before.bytes() + after.bytes()) / 1024) + 1; }
