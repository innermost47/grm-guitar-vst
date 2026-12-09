// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#include "EditHistory.h"
#include "ParameterEdit.h"
#include "PatternEdit.h"
#include "PresetNameEdit.h"
#include "StructureEdit.h"
#include "../../constants/ui.hpp"

// about 64 MB of text, and always the last 200 steps
EditHistory::EditHistory(GRMGuitarProcessor &p) : processor(p), manager(ui::HISTORY_MAX_KILOBYTES, ui::HISTORY_MIN_STEPS) {}

void EditHistory::dropIfStale()
{
    if (stale.exchange(false))
        manager.clearUndoHistory();
}

void EditHistory::beginStep()
{
    dropIfStale();
    manager.beginNewTransaction();
}

void EditHistory::recordPatternEdit(int guitar, int pattern, std::string before, std::string after)
{
    dropIfStale();
    if (before == after)
        return;
    manager.perform(new PatternEdit(processor, guitar, pattern, std::move(before), std::move(after), true));
}

void EditHistory::recordParameterEdit(const juce::String &id, float before, float after)
{
    dropIfStale();
    manager.perform(new ParameterEdit(recorder, id, before, after, true));
}

void EditHistory::recordPresetName(int guitar, juce::String before, juce::String after)
{
    dropIfStale();
    if (before == after)
        return;
    manager.perform(new PresetNameEdit(processor, guitar, std::move(before), std::move(after), true));
}

void EditHistory::recordStructure(grmg::models::Structure before, grmg::models::Structure after)
{
    dropIfStale();
    manager.perform(new StructureEdit(processor, std::move(before), std::move(after), true));
}

bool EditHistory::undo()
{
    dropIfStale();
    return manager.undo();
}

bool EditHistory::redo()
{
    dropIfStale();
    return manager.redo();
}

bool EditHistory::canUndo()
{
    dropIfStale();
    return manager.canUndo();
}

bool EditHistory::canRedo()
{
    dropIfStale();
    return manager.canRedo();
}

bool EditHistory::isHistoryKey(const juce::KeyPress &key, bool &redo)
{
    const auto mods = key.getModifiers();
    if (!(mods.isCommandDown() || mods.isCtrlDown()))
        return false;
    const int code = key.getKeyCode();
    if (code == 'Z' || code == 'z')
    {
        redo = mods.isShiftDown();
        return true;
    }
    if (code == 'Y' || code == 'y')
    {
        redo = true;
        return true;
    }
    return false;
}
