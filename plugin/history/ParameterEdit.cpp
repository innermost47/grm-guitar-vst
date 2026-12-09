// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#include "ParameterEdit.h"
#include "ParameterRecorder.h"

ParameterEdit::ParameterEdit(ParameterRecorder &r, juce::String i, float b, float a, bool done)
    : recorder(r), id(std::move(i)), before(b), after(a), alreadyDone(done) {}

bool ParameterEdit::perform()
{
    if (alreadyDone)
    {
        alreadyDone = false; // a redo writes it
        return true;
    }
    return recorder.write(id, after);
}

bool ParameterEdit::undo() { return recorder.write(id, before); }
