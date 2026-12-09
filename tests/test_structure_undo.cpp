// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// The structure in the plugin's one history (Anthony, 09/12/2026, lot 3 of the global Ctrl+Z): a pattern added,
// deleted, duplicated or pasted, a guitar added, removed or duplicated, a tablature opened (with its tuning) are
// steps of the same line as the roll's edits and the settings. They used to drop the whole history (an undo must never
// land on another pattern: the edits are addressed by guitar and pattern numbers, which these change); now each is
// undone in its turn, so every edit before it finds its pattern where it left it. Only loading a session drops it.
#include <cstdio>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include "../core/song.hpp"
#include "../models/tab.hpp"
#include "../plugin/PluginEditor.h"
#include "../plugin/PluginProcessor.h"
#include "../plugin/views/RollView.h"

using grmg::Song;
using grmg::models::RollNote;

static int failures = 0, checks = 0;

static void check(bool ok, const char *what)
{
    ++checks;
    if (!ok)
    {
        ++failures;
        std::printf("FAIL  %s\n", what);
    }
}

static const auto ctrl = juce::ModifierKeys(juce::ModifierKeys::commandModifier);
static const juce::KeyPress undoKey('z', ctrl, 0);

static RollNote note(int string, int fret, double start)
{
    RollNote n;
    n.string = string;
    n.fret = fret;
    n.start = start;
    n.length = 1.0;
    return n;
}

// a pattern with `count` notes on one string, `fret` telling it from the others
static Song pattern(int fret, int count = 1)
{
    Song s;
    for (int k = 0; k < count; ++k)
        s.notes.push_back(note(2, fret, 2.0 * k));
    return s;
}

static size_t patterns(GRMGuitarProcessor &p, int guitar) { return p.guitar(guitar).getPatterns().size(); }
static int fretOf(GRMGuitarProcessor &p, int guitar, int k) { return p.guitar(guitar).getPatterns()[(size_t)k].notes.front().fret; }
static float value(GRMGuitarProcessor &p, const juce::String &id) { return p.params.getRawParameterValue(id)->load(); }
static bool near(float a, float b) { return std::abs(a - b) < 1e-3f; }

static void drag(GRMGuitarProcessor &p, const juce::String &id, float v)
{
    auto &q = *p.params.getParameter(id);
    q.beginChangeGesture();
    q.setValueNotifyingHost(q.convertTo0to1(v));
    q.endChangeGesture();
}

// how many steps the history holds: undo until nothing is left, then redo them all back
static int steps(GRMGuitarProcessor &p)
{
    int n = 0;
    while (p.getHistory().undo())
        ++n;
    for (int k = 0; k < n; ++k)
        p.getHistory().redo();
    return n;
}

// a guitar with three patterns (3, 5 and 7 on the fret), the arrangement 0 1 2 1, the first one shown
struct Setup
{
    GRMGuitarProcessor processor;
    RollView roll{processor};

    Setup()
    {
        roll.setSize(1500, 600);
        processor.guitar(0).setPatterns({pattern(3), pattern(5), pattern(7)}, 0, grmg::Arrangement{{0, 1, 2, 1}});
        roll.updateView();
    }
};

static void a_pattern_added()
{
    Setup s;
    auto &p = s.processor;
    p.addPattern(false);
    check(patterns(p, 0) == 4 && p.getEditingPattern() == 1, "a pattern added after the one shown");
    check(steps(p) == 1, "it is one step");
    p.getHistory().undo();
    check(patterns(p, 0) == 3 && p.getEditingPattern() == 0, "undo: three patterns again, the first one shown");
    check(p.guitar(0).getArrangement().order == std::vector<int>({0, 1, 2, 1}), "...and the arrangement as it was");
    p.getHistory().redo();
    check(patterns(p, 0) == 4 && p.getEditingPattern() == 1, "redo: the pattern is back, shown");
}

static void a_pattern_deleted()
{
    Setup s;
    auto &p = s.processor;
    p.deletePattern(); // the first one
    check(patterns(p, 0) == 2 && fretOf(p, 0, 0) == 5, "the first pattern deleted: the others move down");
    check(p.guitar(0).getArrangement().order == std::vector<int>({0, 1, 0}), "...and so does the arrangement");
    p.getHistory().undo();
    check(patterns(p, 0) == 3 && fretOf(p, 0, 0) == 3 && fretOf(p, 0, 1) == 5 && fretOf(p, 0, 2) == 7 && p.getEditingPattern() == 0,
          "undo: the pattern comes back at its place, with its notes");
    check(p.guitar(0).getArrangement().order == std::vector<int>({0, 1, 2, 1}), "...and the arrangement as it was");
    p.getHistory().redo();
    check(patterns(p, 0) == 2 && fretOf(p, 0, 0) == 5, "redo: deleted again");
}

// the reason the history was dropped: an edit is addressed by the numbers of its guitar and pattern
static void edits_before_a_structure_step_find_their_pattern()
{
    Setup s;
    auto &p = s.processor;
    p.selectPattern(1);
    s.roll.updateView();
    s.roll.edit([&](Song &song)
                { song.notes.push_back(note(4, 9, 6.0)); }); // an edit of pattern 1
    p.selectPattern(0);
    s.roll.updateView();
    p.deletePattern(); // the numbers move: what was pattern 1 is now pattern 0
    check(patterns(p, 0) == 2 && p.guitar(0).getPatterns()[0].notes.size() == 2, "the edited pattern is now the first");
    s.roll.keyPressed(undoKey); // the deletion
    check(patterns(p, 0) == 3 && p.guitar(0).getPatterns()[1].notes.size() == 2, "undo: the deletion goes, the edited pattern is the second again");
    s.roll.keyPressed(undoKey); // the edit, on pattern 1
    check(p.guitar(0).getPatterns()[1].notes.size() == 1 && p.guitar(0).getPatterns()[0].notes.size() == 1 && p.guitar(0).getPatterns()[2].notes.size() == 1 &&
              p.getEditingPattern() == 1,
          "the next undo takes the edit back on the pattern it was made on, and shows it");
}

static void a_pattern_duplicated_and_pasted()
{
    Setup s;
    auto &p = s.processor;
    p.addPattern(true); // a copy of the first, after it
    check(patterns(p, 0) == 4 && fretOf(p, 0, 1) == 3, "the pattern duplicated");
    p.getHistory().undo();
    check(patterns(p, 0) == 3 && fretOf(p, 0, 1) == 5, "undo: the copy goes");
    p.selectPattern(2);
    p.copyPattern();
    check(p.pastePattern() && patterns(p, 0) == 4 && fretOf(p, 0, 3) == 7, "the pattern pasted after the one shown");
    p.getHistory().undo();
    check(patterns(p, 0) == 3 && p.getEditingPattern() == 2, "undo: the pasted pattern goes, the one shown is back");
}

static void a_guitar_added()
{
    Setup s;
    auto &p = s.processor;
    p.addGuitar();
    check(p.getGuitarCount() == 2 && p.getSelectedGuitar() == 1, "a guitar added and shown");
    check(steps(p) == 1, "it is one step");
    p.getHistory().undo();
    check(p.getGuitarCount() == 1 && p.getSelectedGuitar() == 0 && patterns(p, 0) == 3, "undo: one guitar again, the first shown, its patterns there");
    p.getHistory().redo();
    check(p.getGuitarCount() == 2 && p.getSelectedGuitar() == 1 && patterns(p, 1) == 1, "redo: the guitar is back, with its one empty pattern");
}

// guitars removed or duplicated move the settings and patterns of those after them
static void guitars_removed_and_duplicated()
{
    Setup s;
    auto &p = s.processor;
    p.addGuitar();
    p.guitar(1).setPatterns({pattern(11)}, 0, {});
    drag(p, "brightness", 0.9f);                                            // guitar 1
    drag(p, GuitarTrack::paramId(1, "brightness"), 0.2f);            // guitar 2
    p.removeGuitar(0);
    check(p.getGuitarCount() == 1 && fretOf(p, 0, 0) == 11 && near(value(p, "brightness"), 0.2f), "guitar 1 removed: guitar 2 is the first, with its sound and patterns");
    p.getHistory().undo();
    check(p.getGuitarCount() == 2 && fretOf(p, 0, 0) == 3 && fretOf(p, 1, 0) == 11, "undo: both guitars and their patterns");
    check(near(value(p, "brightness"), 0.9f) && near(value(p, GuitarTrack::paramId(1, "brightness")), 0.2f), "...and their sounds");
    p.getHistory().redo();
    check(p.getGuitarCount() == 1 && near(value(p, "brightness"), 0.2f), "redo: removed again");
    p.getHistory().undo();

    p.duplicateGuitar(0);
    check(p.getGuitarCount() == 3 && fretOf(p, 1, 0) == 3 && fretOf(p, 2, 0) == 11 && near(value(p, GuitarTrack::paramId(1, "brightness")), 0.9f),
          "guitar 1 duplicated right after it: the second is its copy, the third is the old second");
    p.getHistory().undo();
    check(p.getGuitarCount() == 2 && fretOf(p, 1, 0) == 11 && near(value(p, GuitarTrack::paramId(1, "brightness")), 0.2f) && p.getSelectedGuitar() == 1,
          "undo: two guitars, each with its own sound and patterns, the one that was shown shown again");
}

static void a_tablature_opened()
{
    Setup s;
    auto &p = s.processor;
    const auto standard = p.guitar(0).openNotes();
    std::vector<grmg::models::TabGuitar> tab(2);
    tab[0].open = {{38, 45, 50, 55, 59, 64}}; // drop D
    tab[0].patterns = {pattern(1), pattern(2)};
    tab[0].order = {0, 1};
    tab[1].patterns = {pattern(4)};
    tab[1].order = {0};
    p.openTablature(tab);
    check(p.getGuitarCount() == 2 && patterns(p, 0) == 2 && p.guitar(0).openNotes()[0] == 38, "the tablature opened: two guitars, the first in drop D");
    check(steps(p) == 1, "opening it is one step");
    p.getHistory().undo();
    check(p.getGuitarCount() == 1 && patterns(p, 0) == 3 && fretOf(p, 0, 0) == 3 && p.guitar(0).openNotes() == standard,
          "undo: the guitar, its patterns and its tuning as they were");
    p.getHistory().redo();
    check(p.getGuitarCount() == 2 && fretOf(p, 1, 0) == 4 && p.guitar(0).openNotes()[0] == 38, "redo: the tablature again");
}

static void mixed_with_the_roll_and_the_settings()
{
    Setup s;
    auto &p = s.processor;
    s.roll.edit([&](Song &song)
                { song.notes.push_back(note(4, 9, 6.0)); });
    drag(p, "volume", 1.5f);
    p.addPattern(false);
    p.addGuitar();
    check(steps(p) == 4, "a note, a knob, a pattern, a guitar: four steps");
    p.getHistory().undo();
    check(p.getGuitarCount() == 1 && patterns(p, 0) == 4, "undo: the guitar goes");
    p.getHistory().undo();
    check(patterns(p, 0) == 3 && near(value(p, "volume"), 1.5f), "undo: the pattern goes, the knob stays");
    p.getHistory().undo();
    check(near(value(p, "volume"), 1.0f) && p.guitar(0).getPatterns()[0].notes.size() == 2, "undo: the knob goes, the note stays");
    p.getHistory().undo();
    check(p.guitar(0).getPatterns()[0].notes.size() == 1 && !p.getHistory().canUndo(), "undo: the note goes, nothing more");
}

// the guitars of a session loaded are other guitars: what the history holds belongs to the one before
static void a_session_drops_the_history()
{
    Setup s;
    auto &p = s.processor;
    p.addPattern(false);
    juce::MemoryBlock state;
    p.getStateInformation(state);
    p.setStateInformation(state.getData(), (int)state.getSize());
    check(!p.getHistory().canUndo(), "a session loaded: the history is dropped");
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    a_pattern_added();
    a_pattern_deleted();
    edits_before_a_structure_step_find_their_pattern();
    a_pattern_duplicated_and_pasted();
    a_guitar_added();
    guitars_removed_and_duplicated();
    a_tablature_opened();
    mixed_with_the_roll_and_the_settings();
    a_session_drops_the_history();
    std::printf("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
