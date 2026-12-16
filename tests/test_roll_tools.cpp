// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// The roll's articulation palette (03/12/2026): pick, legato, slide, bend, vibrato, harmonic, pinched harmonic. A
// tool that is off is switched on, on the selected notes or, when none is, for the notes written next; on, it opens its amounts
// (or switches off). A tool changes only what it writes (a vibrato keeps the bend); one click is one undo; the
// palette shows the selected note, or the brush.
#include <cstdio>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../core/articulation_tool.hpp"
#include "../plugin/PluginProcessor.h"
#include "../plugin/views/RollView.h"
#include "../plugin/widgets/ToolPalette.h"
#include "support/mouse.hpp"

using grmg::ArticulationTool;
using grmg::models::ArticulationBrush;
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

static bool near(double a, double b) { return std::abs(a - b) < 1e-9; }

static double bend_top(const RollNote &n)
{
    double top = 0.0;
    for (const auto &p : n.bend)
        top = std::max(top, p.semitones);
    return top;
}

// ---- the tools themselves
static void tools()
{
    // a note reads back the brush it was written with, for every bend shape
    for (int shape = 0; shape <= ArticulationBrush::prebend_release; ++shape)
    {
        ArticulationBrush b;
        ArticulationTool::choose(b, ArticulationTool::bend, 3.0, shape);
        RollNote n;
        ArticulationTool::apply(b, n);
        const auto back = ArticulationTool::of(n, {});
        check(back.bend && back.bend_shape == shape && near(back.bend_semitones, 3.0), "a bend's shape and amount read back from its note");
    }
    ArticulationBrush b;
    check(ArticulationTool::on(b, ArticulationTool::pick), "a new brush: picked, nothing else");
    ArticulationTool::set(b, ArticulationTool::slide, true);
    check(ArticulationTool::on(b, ArticulationTool::slide) && !ArticulationTool::on(b, ArticulationTool::pick),
          "an attack replaces the other");
    ArticulationTool::set(b, ArticulationTool::slide, false);
    check(ArticulationTool::on(b, ArticulationTool::slide), "an attack cannot be switched off: one is always there");
    ArticulationTool::set(b, ArticulationTool::harmonic, true);
    ArticulationTool::choose(b, ArticulationTool::pinch, 5.0);
    check(ArticulationTool::on(b, ArticulationTool::pinch) && !ArticulationTool::on(b, ArticulationTool::harmonic) && b.pinch_n == 5,
          "a pinched harmonic replaces a touched one, its rank chosen");
    ArticulationTool::set(b, ArticulationTool::harmonic, false);
    check(ArticulationTool::on(b, ArticulationTool::pinch), "switching the touched harmonic off leaves the pinched one");
    // one tool writes only its own part
    RollNote n;
    n.bend = {{0.0, 0.0}, {0.3, 1.0}, {0.9, 1.0}}; // a bend drawn by hand
    ArticulationBrush v;
    ArticulationTool::set(v, ArticulationTool::vibrato, true);
    ArticulationTool::apply(v, ArticulationTool::vibrato, n);
    check(n.vibrato > 0.0 && n.bend.size() == 3, "a vibrato added keeps the bend the note had");
}

// ---- in the roll, as the editor wires them
static void palette_on_roll()
{
    GRMGuitarProcessor processor;
    RollView roll(processor);
    roll.setSize(1500, 600);
    ToolPalette palette;
    palette.available = [&](ToolPalette::Tool t) { return roll.canUseTool(t); };
    palette.shown = [&] { return roll.shownArticulation(); };
    palette.onSet = [&](ToolPalette::Tool t, bool on) { roll.setTool(t, on); };
    palette.onChoose = [&](ToolPalette::Tool t, double a, int shape) { roll.chooseAmount(t, a, shape); };
    roll.edit([](grmg::Song &s)
              {
                  s.notes.clear();
                  s.strums.clear();
                  s.bars = 2;
                  for (int k = 0; k < 2; ++k)
                  {
                      RollNote n;
                      n.string = 3;
                      n.fret = 5 + 2 * k;
                      n.start = k;
                      n.length = 1.0;
                      n.selected = k == 1;
                      s.notes.push_back(n);
                  } });
    roll.edit([](grmg::Song &s) { s.notes[0].fret = 8; s.notes[1].fret = 2; });
    palette.refresh();
    check(!palette.button(ArticulationTool::legato).isEnabled() && palette.button(ArticulationTool::slide).isEnabled(),
          "8 to 2 requires a shift, slide remains available");
    palette.click(ArticulationTool::legato);
    check(roll.getSong().notes[1].attack == RollNote::picked, "a disabled legato cannot be applied");
    palette.click(ArticulationTool::tap);
    check(roll.getSong().notes[1].attack == RollNote::tap, "an explicit tap ignores the previous fret");
    roll.edit([](grmg::Song &s) { s.notes[0].fret = 16; s.notes[1].fret = 10; });
    palette.refresh();
    check(palette.button(ArticulationTool::legato).isEnabled(), "the same fret count higher up fits the hand");
    roll.edit([](grmg::Song &s) { s.notes[0].fret = 5; s.notes[1].fret = 7; s.notes[1].attack = RollNote::picked; });
    auto second = [&]() -> const RollNote & { return roll.getSong().notes[1]; };

    palette.click(ArticulationTool::legato);
    check(second().attack == RollNote::legato && roll.getSong().notes[0].attack == RollNote::picked,
          "Legato: the selected note is hammered on, the other stays picked");
    palette.click(ArticulationTool::bend);
    check(near(bend_top(second()), 2.0), "Bend: the selected note bends a tone");
    palette.click(ArticulationTool::vibrato);
    check(second().vibrato > 0.0 && near(bend_top(second()), 2.0), "Vibrato: added, the bend kept");
    palette.onChoose(ArticulationTool::bend, 1.0, ArticulationBrush::bend_release); // the menu's "Half a tone" under "Bend and release"
    check(near(bend_top(second()), 1.0) && near(second().bend.back().semitones, 0.0), "a bend's amount and shape from its menu");
    const auto shown = roll.shownArticulation();
    check(ArticulationTool::on(shown, ArticulationTool::legato) && shown.bend && shown.vibrato,
          "the palette shows the selected note's articulation");
    roll.undo();
    check(near(bend_top(second()), 2.0) && second().vibrato > 0.0, "one undo takes back one tool");
    roll.keyPressed(juce::KeyPress('a', juce::ModifierKeys(juce::ModifierKeys::commandModifier), 0)); // an undo forgets the selection
    palette.click(ArticulationTool::pinch);
    check(second().harmonic == RollNote::pinch && second().harmonic_n == 0 && roll.getSong().notes[0].harmonic == RollNote::pinch,
          "Pinched harmonic on every selected note: where the pick falls");
    check(roll.getSong().notes[0].attack == RollNote::picked && second().attack == RollNote::legato,
          "each note keeps its own attack");
    palette.onSet(ArticulationTool::pinch, false); // the menu's "Off"
    check(second().harmonic == RollNote::no_harmonic, "switched off from its menu");

    // nothing selected: the tools are for the next notes; a new note, written in an empty place, takes them
    roll.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey));
    palette.click(ArticulationTool::legato);
    palette.click(ArticulationTool::bend);
    palette.click(ArticulationTool::vibrato);
    check(roll.getSong().notes[0].attack == RollNote::picked && roll.getSong().notes[0].vibrato == 0.0, "nothing selected: no note changes");
    const auto rows = roll.stringRows();
    const float lane = (float)(rows.getLength() - 36) / 6.0f;
    test_support::Mouse mouse(roll);
    const juce::Point<float> at(roll.getWidth() - 100.0f, rows.getStart() + 5.5f * lane); // the low E, near the end
    mouse.click(at);
    const RollNote *added = nullptr;
    for (const auto &n : roll.getSong().notes)
        if (n.string == 0)
            added = &n;
    check(added != nullptr, "a click in an empty place writes a note");
    check(added != nullptr && added->attack == RollNote::legato && bend_top(*added) > 0.0 && added->vibrato > 0.0 &&
              added->harmonic == RollNote::no_harmonic,
          "a new note takes the palette's articulation");
}

// ---- Anthony (03/12/2026): a note selected and slid on a guitar, another guitar chosen in the mixer: the palette
// stayed lit. A tool clicked on a selection changes the selection, not the next notes; another guitar shows its own
static void another_guitar()
{
    GRMGuitarProcessor processor;
    RollView roll(processor);
    roll.setSize(1500, 600);
    roll.edit([](grmg::Song &s)
              {
                  s.notes.clear();
                  s.strums.clear();
                  s.bars = 2;
                  RollNote n;
                  n.string = 3;
                  n.fret = 7;
                  n.selected = true;
                  s.notes.push_back(n); });
    roll.setTool(ArticulationTool::slide, true);
    roll.setTool(ArticulationTool::vibrato, true);
    check(roll.getSong().notes[0].attack == RollNote::slide, "the selected note slides");
    roll.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey));
    const auto none = roll.shownArticulation();
    check(ArticulationTool::on(none, ArticulationTool::pick) && !none.vibrato, "nothing selected: the next notes are as they were");
    processor.addGuitar();
    roll.reload();
    const auto other = roll.shownArticulation();
    check(ArticulationTool::on(other, ArticulationTool::pick) && !other.vibrato && !other.bend && other.harmonic == RollNote::no_harmonic,
          "another guitar: no tool lit");
    // a brush chosen with nothing selected is the next notes' on this guitar, not on another one
    roll.setTool(ArticulationTool::legato, true);
    check(ArticulationTool::on(roll.shownArticulation(), ArticulationTool::legato), "nothing selected: the tool is for the next notes");
    processor.selectGuitar(0);
    roll.reload();
    const auto back = roll.shownArticulation();
    check(!ArticulationTool::on(back, ArticulationTool::legato) && back.vibrato == roll.getSong().notes[0].selected,
          "back on the first guitar: the other guitar's Legato does not follow (only its own selection shows)");
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    tools();
    palette_on_roll();
    another_guitar();
    std::printf("%d / %d checks passed\n", checks - failures, checks);
    return failures == 0 ? 0 : 1;
}
