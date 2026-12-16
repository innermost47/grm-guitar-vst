// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// Editing the Feel lanes as the roll's notes (Anthony, 02/12/2026): a rectangle of selection (Ctrl+drag), Ctrl+click
// to add or remove a bar, Ctrl+drag a selected bar to move the selection (steps and notches, one undo), undo / redo
// as in the roll (Ctrl+Shift+Z redoes), copy / paste / duplicate of any selection; and in the roll, notes copied take
// the Feel under them, which shows where they are pasted, past the pattern's end too.
#include <cstdio>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../plugin/PluginProcessor.h"
#include "../plugin/views/RollView.h"
#include "../plugin/widgets/StepLane.h"
#include "support/mouse.hpp"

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

static bool near(double a, double b) { return std::abs(a - b) < 1e-9; }

static bool same(const StepSelection &s, std::set<int> steps) { return s.all() == steps; }

// a lane of 64 steps (32 in the pattern), 20 px a step after a gutter of 40 px, 60 px high: a notch is 3.5 px
static constexpr int GUTTER = 40;

static void lane_gestures()
{
    std::vector<double> values(64, 0.0);
    values[2] = 0.5;
    values[3] = 0.25;
    values[4] = -0.25;
    values[5] = 0.75;
    int gestures = 0, undos = 0, redos = 0;
    StepLane::Host host;
    host.values = [&]() -> const std::vector<double> & { return values; };
    host.beatToX = [](double b) { return (float)(GUTTER + b * 80.0); };
    host.xToBeat = [](float x) { return (x - GUTTER) / 80.0; };
    host.beatsPerBar = [] { return 4; };
    host.patternSteps = [] { return 32; };
    host.maxSteps = [] { return 64; };
    host.edit = [&](const std::function<void(std::vector<double> &)> &change, int, bool gesture)
    {
        gestures += gesture ? 1 : 0;
        change(values);
    };
    host.undo = [&] { ++undos; };
    host.redo = [&] { ++redos; };
    StepLane lane("Force", juce::Colours::gold, true, GUTTER, host);
    lane.setSize(GUTTER + 1280, 60);
    test_support::Mouse mouse(lane);
    auto x = [](int step) { return (float)(GUTTER + step * 20 + 10); };
    const auto ctrl = juce::ModifierKeys(juce::ModifierKeys::commandModifier);

    // a rectangle of selection, over steps 2 to 5
    mouse.stroke({x(2) - 8.0f, 1.0f}, {x(5) + 8.0f, 59.0f}, ctrl);
    check(same(lane.getSelection(), {2, 3, 4, 5}) && gestures == 0, "Ctrl+drag: the bars in the rectangle, nothing drawn");
    // Ctrl+click: one more, one less
    mouse.click({x(8), 30.0f}, ctrl);
    mouse.click({x(3), 30.0f}, ctrl);
    check(same(lane.getSelection(), {2, 4, 5, 8}), "Ctrl+click: a bar added, a selected one removed");

    // Ctrl+drag a selected bar: 4 steps later, 2 notches higher, in one undoable gesture
    mouse.stroke({x(2), 30.0f}, {x(6), 23.0f}, ctrl);
    check(near(values[6], 0.75) && near(values[8], 0.0) && near(values[9], 1.0) && near(values[12], 0.25),
          "the selection moves: along the lane and up by notches");
    check(near(values[2], 0.0) && near(values[4], 0.0) && near(values[5], 0.0) && near(values[3], 0.25),
          "the steps it left are neutral, the others untouched");
    check(gestures == 1 && same(lane.getSelection(), {6, 8, 9, 12}), "one undo for the move, the selection follows it");

    // undo and redo as in the roll
    lane.keyPressed(juce::KeyPress('z', ctrl, 0));
    lane.keyPressed(juce::KeyPress('z', ctrl.withFlags(juce::ModifierKeys::shiftModifier), 0));
    lane.keyPressed(juce::KeyPress('y', ctrl, 0));
    check(undos == 1 && redos == 2, "Ctrl+Z undoes, Ctrl+Shift+Z and Ctrl+Y redo");

    // copy a selection with holes, paste it where Ctrl last clicked: only its bars are written
    lane.keyPressed(juce::KeyPress('c', ctrl, 0));
    values[21] = -0.5;
    mouse.click({x(20), 30.0f}, ctrl);
    lane.keyPressed(juce::KeyPress('v', ctrl, 0));
    check(near(values[20], 0.75) && near(values[22], 0.0) && near(values[23], 1.0) && near(values[26], 0.25) &&
              near(values[21], -0.5),
          "paste: the copied bars where Ctrl+V pastes, the holes between them left as they were");
    check(same(lane.getSelection(), {20, 22, 23, 26}), "paste: the pasted bars are selected");
    lane.keyPressed(juce::KeyPress('d', ctrl, 0));
    check(near(values[27], 0.75) && near(values[30], 1.0) && near(values[33], 0.25) && same(lane.getSelection(), {27, 29, 30, 33}),
          "Ctrl+D: the selection again right after it");
    lane.keyPressed(juce::KeyPress(juce::KeyPress::deleteKey));
    check(near(values[27], 0.0) && near(values[30], 0.0), "Del: the selected bars neutral");
    lane.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey));
    check(lane.getSelection().empty(), "Esc: nothing selected");

    // a plain drag draws, and forgets the selection
    mouse.click({x(40), 30.0f}, ctrl);
    mouse.stroke({x(41), 2.0f}, {x(43), 2.0f});
    check(near(values[41], 1.0) && near(values[43], 1.0) && lane.getSelection().empty(), "a drag draws (past the pattern's end too)");
}

// in the roll: notes duplicated past the pattern's end take their Feel there, and it shows
static void roll_copies_feel()
{
    GRMGuitarProcessor processor;
    RollView roll(processor);
    roll.setSize(1500, 600);
    roll.edit([](grmg::Song &s)
              {
                  s.notes.clear();
                  s.strums.clear();
                  s.bars = 2;
                  grmg::models::RollNote n;
                  n.string = 0;
                  n.fret = 3;
                  n.start = 4.0;
                  n.length = 1.0;
                  n.selected = true;
                  s.notes.push_back(n);
                  s.feel = {};
                  grmg::FeelGenerator::ensure_lanes(s);
                  s.feel.force[16] = 0.875;
                  s.feel.palm[17] = 0.5;
                  s.set_pick(4.0, -0.625); });
    std::vector<StepLane *> lanes;
    for (auto *c : roll.getChildren())
        if (auto *l = dynamic_cast<StepLane *>(c))
            lanes.push_back(l);
    check(lanes.size() == 4, "the roll has its four Feel lanes");
    const int end = roll.getSong().steps();
    check(!lanes.empty() && (int)lanes[0]->shownValues().size() == grmg::FeelGenerator::max_steps(roll.getSong()) &&
              near(lanes[0]->shownValues()[(size_t)end + 16], roll.getSong().feel.force[16]),
          "the lanes show past the pattern's end what would play there");

    roll.keyPressed(juce::KeyPress('d', juce::ModifierKeys(juce::ModifierKeys::commandModifier), 0));
    const auto &song = roll.getSong();
    bool copied = false;
    for (const auto &n : song.notes)
        copied |= near(n.start, 8.0) && n.fret == 3;
    check(copied, "Ctrl+D: the note again, past the pattern's end");
    check((int)song.feel.force.size() == 36 && near(song.feel.force[32], 0.875) && near(song.feel.palm[33], 0.5) && near(song.pick_at(8.0), -0.625),
          "its Feel goes with it");
    check(!lanes.empty() && near(lanes[0]->shownValues()[32], 0.875) && near(lanes[2]->shownValues()[33], 0.5),
          "and shows there at once, the loop flags untouched");
    roll.undo();
    check(roll.getSong().notes.size() == 1 && (int)roll.getSong().feel.force.size() == end, "one undo takes both back");
    if (lanes.size() != grmg::FEEL_LANES)
        return;
    auto &pick = *lanes.back();
    test_support::Mouse mouse(pick);
    mouse.click({78.0f, 5.0f});
    const double down = roll.getSong().pick_at(0.0);
    check(down > 0.5 && down < 1.0, "Pick: a continuous downstroke above the centre");
    mouse.click({78.0f, (float)pick.getHeight() - 5.0f});
    check(near(roll.getSong().pick_at(0.0), -down), "Pick: an upstroke below the centre");
    roll.undo();
    check(near(roll.getSong().pick_at(0.0), down), "Pick: one undo restores the angle");
    mouse.click({78.0f, pick.getHeight() * 0.5f});
    check(near(roll.getSong().pick_at(0.0), 0.0), "Pick: the centre restores the automatic arm");
    processor.params.getParameter("attack")->setValueNotifyingHost(1.0f);
    roll.edit([](grmg::Song &s)
              {
                  grmg::models::RollStrum chord;
                  chord.frets = {{0, 2, 2, -1, -1, -1}};
                  chord.start = 1.0;
                  s.strums = {chord};
              });
    const auto original = roll.getSong().feel.pick;
    mouse.click({78.0f, 4.0f});
    mouse.click({150.0f, 4.0f});
    check(!pick.isEnabled() && roll.getSong().feel.pick == original && lanes.front()->isEnabled(),
          "fingerstyle disables the whole Pick lane including strums");
    processor.params.getParameter("attack")->setValueNotifyingHost(0.0f);
    roll.updateView();
    check(pick.isEnabled() && roll.getSong().feel.pick == original, "returning to pick preserves the strokes");
}

static void erase_feel()
{
    GRMGuitarProcessor processor;
    RollView roll(processor);
    roll.setSize(1500, 600);
    const auto demo = roll.getSong();
    grmg::Song restored;
    check(restored.from_text(grmg::Song::blank(1, 3).to_text()) && restored.feel.pick.size() == 12 &&
              restored.pick_at(0.0) == grmg::PICK_LIGHT && restored.pick_at(0.25) == -grmg::PICK_LIGHT,
          "new patterns retain gentle alternate sixteenths on reload");
    const double depth = demo.pick_at(0.0);
    check(depth > 0 && depth < grmg::PICK_NOMINAL && demo.pick_at(0.5) == -depth,
          "demo starts with gentle alternate eighths");
    const juce::KeyPress erase(juce::KeyPress::deleteKey);
    roll.keyPressed(juce::KeyPress('a', juce::ModifierKeys(juce::ModifierKeys::commandModifier), 0));
    roll.keyPressed(erase);
    const auto &song = roll.getSong();
    check(song.strums.empty() && song.feel.force.at(68) == 0 && song.feel.palm.at(66) == 0 &&
              song.pick_at(0.25) == -depth, "deleting demo clears automation and restores gentle alternate picking");
    roll.undo();
    check(roll.getSong().to_text() == demo.to_text(), "undo restores demo and automation together");
    roll.edit([](grmg::Song &s)
              {
                  s.strums.clear();
                  grmg::models::RollNote n;
                  n.start = 0;
                  n.length = 1;
                  n.selected = true;
                  s.notes = {n};
                  n.string = 1;
                  n.selected = false;
                  n.length = 0.25;
                  s.notes.push_back(n);
                  s.feel.timing[0] = s.feel.timing[1] = s.feel.timing[5] = 0.75;
                  s.set_pick(0.25, 0.9);
              });
    check(song.notes.size() == 2, "both adjacent strings accepted before deletion");
    roll.keyPressed(erase);
    check(song.notes.size() == 1 && song.feel.timing[0] == 0.75 && song.feel.timing[1] == 0 &&
              song.feel.timing[5] == 0.75 && song.pick_at(0.25) == -depth,
          "only vacated steps reset, keeping shared and unrelated automation");
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    erase_feel();
    lane_gestures();
    roll_copies_feel();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
