// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// The plugin's one history (Anthony, 09/12/2026): Ctrl+Z and Ctrl+Y undo and redo whatever was done last, wherever it
// was done, not the edits of the pattern shown. A juce::UndoManager holds it, so other kinds of edit (parameters,
// patterns, guitars) take their place in the same line as actions of their own. For now it holds the edits of a
// pattern's roll (PatternEdit); a change of structure (patterns or guitars added, removed, loaded) invalidates it.
// Message thread only, except `invalidate`, which any thread may call.
#pragma once

#include <atomic>
#include <string>

#include <juce_data_structures/juce_data_structures.h>
#include <juce_gui_basics/juce_gui_basics.h>

class GRMGuitarProcessor;

class EditHistory
{
public:
    explicit EditHistory(GRMGuitarProcessor &processor);

    // what comes next belongs to a new step of the history (a gesture's edits after it are still one step)
    void beginStep();
    // pattern `pattern` of guitar `guitar` went from the text `before` to `after` (already written there): recorded
    void recordPatternEdit(int guitar, int pattern, std::string before, std::string after);

    bool undo();
    bool redo();
    bool canUndo();
    bool canRedo();
    // the indexes of guitars and patterns it holds no longer mean what they did: forgotten at the next use
    void invalidate() { stale.store(true); }

    // the keys of the history: Ctrl+Z undoes, Ctrl+Shift+Z and Ctrl+Y redo. Sets `redo`; false for any other key.
    static bool isHistoryKey(const juce::KeyPress &key, bool &redo);

private:
    void dropIfStale();

    GRMGuitarProcessor &processor;
    juce::UndoManager manager;
    std::atomic<bool> stale{false};
};
