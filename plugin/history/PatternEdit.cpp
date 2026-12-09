// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#include "PatternEdit.h"
#include "../PluginProcessor.h"

PatternEdit::PatternEdit(GRMGuitarProcessor &p, int g, int k, std::string b, std::string a, bool done)
    : processor(p), guitar(g), pattern(k), before(std::move(b)), after(std::move(a)), alreadyDone(done) {}

bool PatternEdit::perform()
{
    if (alreadyDone)
    {
        alreadyDone = false; // a redo writes it
        return true;
    }
    return write(after);
}

bool PatternEdit::undo() { return write(before); }

int PatternEdit::getSizeInUnits() { return (int)((before.size() + after.size()) / 1024) + 1; }

juce::UndoableAction *PatternEdit::createCoalescedAction(juce::UndoableAction *next)
{
    auto *later = dynamic_cast<PatternEdit *>(next);
    if (later == nullptr || later->guitar != guitar || later->pattern != pattern)
        return nullptr;
    return new PatternEdit(processor, guitar, pattern, before, later->after, false);
}

// false when the pattern is not there any more: the history then drops what it holds
bool PatternEdit::write(const std::string &text)
{
    grmg::Song song;
    return song.from_text(text) && processor.restorePattern(guitar, pattern, song);
}
