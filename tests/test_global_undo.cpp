// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// One history for the whole plugin (Anthony, 09/12/2026): Ctrl+Z undoes the last thing done, wherever it was done,
// not the edits of the pattern shown. After a change of pattern, Ctrl+Z used to touch the pattern shown (its own
// older edits) and left what was just done elsewhere; now it goes back to where the last edit was made, shows it, and
// the pattern shown is not touched. Ctrl+Y and Ctrl+Shift+Z redo, from the roll and from anywhere in the editor.
#include <cstdio>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../core/song.hpp"
#include "../plugin/PluginEditor.h"
#include "../plugin/PluginProcessor.h"
#include "../plugin/views/RollView.h"
#include "support/mouse.hpp"
#include "support/roll_pixels.hpp"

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
static const juce::KeyPress redoKey('z', ctrl.withFlags(juce::ModifierKeys::shiftModifier), 0);
static const juce::KeyPress redoYKey('y', ctrl, 0);

static RollNote note(int string, int fret, double start)
{
    RollNote n;
    n.string = string;
    n.fret = fret;
    n.start = start;
    n.length = 1.0;
    return n;
}

static void write(RollView &roll, int string, int fret, double start)
{
    roll.edit([&](Song &s)
              { s.notes.push_back(note(string, fret, start)); });
}

static size_t count(GRMGuitarProcessor &p, int guitar, int pattern) { return p.guitar(guitar).getPatterns()[(size_t)pattern].notes.size(); }

// a processor with one guitar of two patterns, the first one shown
struct Setup
{
    GRMGuitarProcessor processor;
    RollView roll{processor};

    Setup()
    {
        roll.setSize(1500, 600);
        processor.guitar(0).setPatterns({Song(), Song()}, 0, grmg::Arrangement{{0, 1}});
        roll.updateView();
    }
    void show(int pattern)
    {
        processor.selectPattern(pattern);
        roll.updateView();
    }
};

// ---- Anthony's case: an edit, another pattern shown, Ctrl+Z
static void undo_after_a_change_of_pattern()
{
    Setup s;
    write(s.roll, 3, 3, 0.0); // pattern 0
    s.show(1);
    check(s.processor.getEditingPattern() == 1 && s.roll.getSong().notes.empty(), "pattern 1 is shown, empty");
    s.roll.keyPressed(undoKey);
    check(count(s.processor, 0, 0) == 0, "Ctrl+Z after a change of pattern undoes the last edit: the one made on pattern 0");
    check(count(s.processor, 0, 1) == 0 && s.processor.getEditingPattern() == 0, "...it shows that pattern; the one that was shown is not touched");
    s.roll.keyPressed(redoKey);
    check(count(s.processor, 0, 0) == 1 && s.processor.getEditingPattern() == 0 && s.roll.getSong().notes.size() == 1, "redo puts it back, and shows it");
}

// ---- a line of edits on two patterns: undone and redone in the order they were done
static void one_line_over_two_patterns()
{
    Setup s;
    write(s.roll, 3, 3, 0.0); // pattern 0
    s.show(1);
    write(s.roll, 2, 5, 0.0); // pattern 1
    write(s.roll, 2, 7, 2.0); // pattern 1
    s.show(0);
    s.roll.keyPressed(undoKey);
    check(count(s.processor, 0, 1) == 1 && s.processor.getEditingPattern() == 1 && count(s.processor, 0, 0) == 1,
          "undo: the last edit (pattern 1), shown, pattern 0 is as it was");
    s.roll.keyPressed(undoKey);
    s.roll.keyPressed(undoKey);
    check(count(s.processor, 0, 1) == 0 && count(s.processor, 0, 0) == 0 && s.processor.getEditingPattern() == 0, "three undos: the three edits, back to the first pattern");
    s.roll.keyPressed(undoKey);
    check(count(s.processor, 0, 0) == 0 && !s.processor.getHistory().canUndo(), "nothing more to undo");
    s.roll.keyPressed(redoKey);
    s.roll.keyPressed(redoYKey);
    s.roll.keyPressed(redoYKey);
    check(count(s.processor, 0, 0) == 1 && count(s.processor, 0, 1) == 2 && s.processor.getEditingPattern() == 1 && !s.processor.getHistory().canRedo(),
          "Ctrl+Shift+Z and Ctrl+Y redo them in order");
    s.roll.keyPressed(undoKey);
    write(s.roll, 1, 1, 3.0);
    check(!s.processor.getHistory().canRedo(), "a new edit forgets what was undone");
}

// ---- a gesture is one step
static void a_gesture_is_one_step()
{
    Setup s;
    write(s.roll, 3, 3, 0.0);
    test_support::Mouse mouse(s.roll);
    mouse.stroke({test_support::xOfBeat(2.0) + 2.0f, test_support::yOfString(s.roll, 2)}, {test_support::xOfBeat(4.0), test_support::yOfString(s.roll, 2)});
    check(count(s.processor, 0, 0) == 2, "a note drawn with the mouse");
    s.roll.keyPressed(undoKey);
    check(count(s.processor, 0, 0) == 1 && s.processor.getHistory().canUndo(), "one undo takes the whole gesture, the edit before it stays");

    // several writes of one step (a Feel lane's gesture): one undo goes back to where the step began
    auto &history = s.processor.getHistory();
    const auto first = s.processor.getSong().to_text();
    history.beginStep();
    std::string last = first;
    for (int k = 1; k <= 4; ++k)
    {
        auto song = s.processor.getSong();
        song.notes.push_back(note(1, k, 0.5 * k));
        s.processor.setSong(song);
        history.recordPatternEdit(0, 0, last, song.to_text());
        last = song.to_text();
    }
    check(count(s.processor, 0, 0) == 5, "four writes in one step");
    history.undo();
    check(count(s.processor, 0, 0) == 1, "one undo: back to before the step");
    history.redo();
    check(count(s.processor, 0, 0) == 5, "one redo: all of it");
}

// ---- what changes the numbers of patterns and guitars drops the history: no undo ever lands on another pattern
static void structure_drops_the_history()
{
    Setup s;
    write(s.roll, 3, 3, 0.0);
    s.processor.addPattern(false);
    s.roll.updateView();
    check(!s.processor.getHistory().canUndo(), "a pattern added: the history is dropped");
    s.roll.keyPressed(undoKey);
    check(count(s.processor, 0, 0) == 1 && s.processor.getEditingPattern() == 1, "Ctrl+Z then changes nothing");

    write(s.roll, 2, 2, 0.0);
    s.processor.deletePattern();
    s.roll.updateView();
    check(!s.processor.getHistory().canUndo(), "a pattern deleted: dropped");
    write(s.roll, 2, 2, 0.0);
    s.processor.addGuitar();
    s.roll.updateView();
    check(!s.processor.getHistory().canUndo(), "a guitar added: dropped");
    write(s.roll, 2, 2, 0.0);
    s.processor.removeGuitar(1);
    check(!s.processor.getHistory().canUndo(), "a guitar removed: dropped");
}

// ---- from anywhere in the editor, and for what is done to another guitar
static void from_the_editor()
{
    GRMGuitarProcessor processor;
    processor.addGuitar(); // guitar 1 selected
    processor.selectGuitar(0);
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditorIfNeeded());
    const auto theme = ui::theme::AppTheme::fromScale(1.0f);
    editor->setSize(theme.dimensions.editorMinWidth, theme.dimensions.editorMinHeight);

    Song items;
    items.notes = {note(2, 7, 0.0)};
    processor.addToGuitar(1, items); // copied to the other guitar: a step of its own
    check(count(processor, 1, 0) == 1 && processor.getSelectedGuitar() == 0, "a note copied to guitar 2, guitar 1 stays shown");
    check(editor->keyPressed(undoKey), "the editor takes Ctrl+Z whoever has the focus");
    check(count(processor, 1, 0) == 0 && processor.getSelectedGuitar() == 1, "it was undone on guitar 2, which is shown");
    check(editor->keyPressed(redoYKey) && count(processor, 1, 0) == 1, "Ctrl+Y redoes it");
    check(!editor->keyPressed(juce::KeyPress('a', ctrl, 0)), "another key is not its business");
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    undo_after_a_change_of_pattern();
    one_line_over_two_patterns();
    a_gesture_is_one_step();
    structure_drops_the_history();
    from_the_editor();
    std::printf("%d / %d checks passed\n", checks - failures, checks);
    return failures == 0 ? 0 : 1;
}
