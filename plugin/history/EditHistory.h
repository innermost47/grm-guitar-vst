// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// The plugin's one history (Anthony, 09/12/2026): Ctrl+Z and Ctrl+Y undo and redo whatever was done last, wherever it
// was done, not the edits of the pattern shown. A juce::UndoManager holds it, so every kind of edit takes its place
// in the same line as an action of its own: the edits of a pattern's roll (PatternEdit), the settings (ParameterEdit,
// taken by the ParameterRecorder from the gestures of the interface), a preset's name (PresetNameEdit) and the
// structure (patterns and guitars added, removed, duplicated, pasted, a tablature opened: StructureEdit, made by a
// StructureStep). Only loading a session invalidates it: its guitars are other guitars.
// Message thread only, except `invalidate`, which any thread may call.
#pragma once

#include <atomic>
#include <string>

#include <juce_data_structures/juce_data_structures.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "ParameterRecorder.h"
#include "../../models/structure.hpp"

class GRMGuitarProcessor;

class EditHistory
{
public:
    explicit EditHistory(GRMGuitarProcessor &processor);

    // what comes next belongs to a new step of the history (a gesture's edits after it are still one step)
    void beginStep();
    // pattern `pattern` of guitar `guitar` went from the text `before` to `after` (already written there): recorded
    void recordPatternEdit(int guitar, int pattern, std::string before, std::string after);
    // the parameter `id` went from `before` to `after` (normalised, already written there): recorded (by the recorder)
    void recordParameterEdit(const juce::String &id, float before, float after);
    // the preset shown on guitar `guitar` went from `before` to `after` (already written there): recorded
    void recordPresetName(int guitar, juce::String before, juce::String after);
    // the guitars and patterns went from `before` to `after` (already written there): recorded
    void recordStructure(grmg::models::Structure before, grmg::models::Structure after);
    // StructureSteps nest: true for the outermost one, which is the one that records
    bool enterStructure() { return structureDepth++ == 0; }
    bool leaveStructure() { return --structureDepth == 0; }

    // what the code changes together (a preset sets many parameters) is one step: every parameter set while a Group
    // lives, and the gestures made inside it, belong to the step it opens
    class Group
    {
    public:
        explicit Group(EditHistory &h) : history(h) { history.recorder.open(); }
        ~Group() { history.recorder.close(); }
        Group(const Group &) = delete;
        Group &operator=(const Group &) = delete;

    private:
        EditHistory &history;
    };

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
    ParameterRecorder recorder{*this, processor};
    int structureDepth = 0;
};
