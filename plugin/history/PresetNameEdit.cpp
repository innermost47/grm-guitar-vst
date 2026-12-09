// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#include "PresetNameEdit.h"
#include "../PluginProcessor.h"

PresetNameEdit::PresetNameEdit(GRMGuitarProcessor &p, int g, juce::String b, juce::String a, bool done)
    : processor(p), guitar(g), before(std::move(b)), after(std::move(a)), alreadyDone(done) {}

bool PresetNameEdit::perform()
{
    if (alreadyDone)
    {
        alreadyDone = false; // a redo writes it
        return true;
    }
    processor.setPresetName(guitar, after);
    return true;
}

bool PresetNameEdit::undo()
{
    processor.setPresetName(guitar, before);
    return true;
}
