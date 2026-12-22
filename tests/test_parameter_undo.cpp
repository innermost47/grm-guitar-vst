// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// The settings in the plugin's one history (Anthony, 09/12/2026, lot 2 of the global Ctrl+Z): a knob, a button, a
// menu and a preset are steps of the same line as the roll's edits. A drag of a knob is one step, a click one step, a
// preset one step (its settings and its name); what the host automates never enters the history, and undoing tells
// the host (a gesture on each parameter it writes) without adding a step.
#include <cmath>
#include <cstdio>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include "../constants/core.hpp"
#include "../core/song.hpp"
#include "../plugin/PluginProcessor.h"
#include "../plugin/views/RollView.h"
#include "support/mouse.hpp"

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

static float value(GRMGuitarProcessor &p, const char *id) { return p.params.getRawParameterValue(id)->load(); }
static juce::RangedAudioParameter &param(GRMGuitarProcessor &p, const char *id) { return *p.params.getParameter(id); }

// what a slider's drag does to its parameter: a gesture, with the values it passes through
static void drag(GRMGuitarProcessor &p, const char *id, std::initializer_list<float> values)
{
    auto &q = param(p, id);
    q.beginChangeGesture();
    for (float v : values)
        q.setValueNotifyingHost(q.convertTo0to1(v));
    q.endChangeGesture();
}

static void choose(GRMGuitarProcessor &p, const char *id, int index)
{
    auto &q = param(p, id);
    q.beginChangeGesture();
    q.setValueNotifyingHost(q.convertTo0to1((float)index));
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

static bool near(float a, float b) { return std::abs(a - b) < 1e-3f; }

static void a_drag_is_one_step()
{
    GRMGuitarProcessor p;
    check(!p.getHistory().canUndo(), "nothing to undo at the start");
    drag(p, "volume", {1.1f, 1.3f, 1.5f, 1.7f, 1.8f});
    check(near(value(p, "volume"), 1.8f), "the drag moved the volume");
    check(steps(p) == 1, "a drag of a knob is one step");
    p.getHistory().undo();
    check(near(value(p, "volume"), 1.0f), "undo: the volume is back where the drag started");
    check(p.getHistory().canRedo() && !p.getHistory().canUndo(), "...and nothing is left to undo");
    p.getHistory().redo();
    check(near(value(p, "volume"), 1.8f), "redo: where the drag ended");
}

static void the_controls_of_the_interface()
{
    GRMGuitarProcessor p;
    // a knob, by its real attachment and a real drag of the mouse
    juce::Slider slider(juce::Slider::LinearHorizontal, juce::Slider::NoTextBox);
    slider.setSize(300, 20);
    juce::AudioProcessorValueTreeState::SliderAttachment sliderAttachment(p.params, "volume", slider);
    test_support::Mouse mouse(slider);
    mouse.stroke({150.0f, 10.0f}, {250.0f, 10.0f});
    check(value(p, "volume") > 1.2f && steps(p) == 1, "a knob dragged with the mouse: one step");
    p.getHistory().undo();
    check(near(value(p, "volume"), 1.0f) && near((float)slider.getValue(), 1.0f), "undo: the parameter and the knob on screen are back");

    // a button
    juce::ToggleButton button;
    juce::AudioProcessorValueTreeState::ButtonAttachment buttonAttachment(p.params, "loop", button);
    const bool looping = value(p, "loop") > 0.5f;
    button.setToggleState(!looping, juce::sendNotificationSync);
    check((value(p, "loop") > 0.5f) == !looping, "the button changed the parameter");
    p.getHistory().undo();
    check((value(p, "loop") > 0.5f) == looping && button.getToggleState() == looping, "undo: a button is back, on screen too");

    // a menu
    juce::ComboBox menu;
    menu.addItem("Play notes", 1);
    menu.addItem("Play patterns", 2);
    juce::AudioProcessorValueTreeState::ComboBoxAttachment menuAttachment(p.params, "midi_mode", menu);
    menu.setSelectedItemIndex(1, juce::sendNotificationSync);
    check(value(p, "midi_mode") > 0.5f, "the menu changed the parameter");
    p.getHistory().undo();
    check(value(p, "midi_mode") < 0.5f && menu.getSelectedItemIndex() == 0, "undo: a menu is back, on screen too");
}

static void the_host_is_not_the_user()
{
    GRMGuitarProcessor p;
    auto &q = param(p, "volume");
    q.setValueNotifyingHost(q.convertTo0to1(1.6f)); // automation: no gesture of the interface
    q.setValueNotifyingHost(q.convertTo0to1(0.4f));
    check(near(value(p, "volume"), 0.4f), "the host moved the volume");
    check(!p.getHistory().canUndo(), "what the host automates is not in the history");
    drag(p, "volume", {0.9f});
    p.getHistory().undo();
    check(near(value(p, "volume"), 0.4f), "undo goes back to what the host had set, not to where the automation started");
}

// a parameter's listener, to see what the host hears of an undo
struct HostEar : juce::AudioProcessorParameter::Listener
{
    int values = 0, begins = 0, ends = 0;
    void parameterValueChanged(int, float) override { ++values; }
    void parameterGestureChanged(int, bool starting) override { ++(starting ? begins : ends); }
};

static void undo_tells_the_host_and_adds_nothing()
{
    GRMGuitarProcessor p;
    drag(p, "volume", {1.2f, 1.5f});
    drag(p, "tempo", {135.0f});
    HostEar ear;
    param(p, "tempo").addListener(&ear);
    p.getHistory().undo();
    check(ear.values >= 1 && ear.begins == 1 && ear.ends == 1, "undo is a gesture the host hears: it can record it");
    param(p, "tempo").removeListener(&ear);
    check(p.getHistory().canRedo(), "undo adds no step: it can be redone");
    p.getHistory().undo();
    check(!p.getHistory().canUndo() && near(value(p, "volume"), 1.0f) && near(value(p, "tempo"), 120.0f), "two undos: both back to the start, nothing more to undo");
    p.getHistory().redo();
    p.getHistory().redo();
    check(near(value(p, "volume"), 1.5f) && near(value(p, "tempo"), 135.0f) && !p.getHistory().canRedo(), "two redos: both as they were left");
}

static void roll_and_settings_in_one_line()
{
    GRMGuitarProcessor p;
    RollView roll(p);
    roll.setSize(1500, 600);
    p.guitar(0).setPatterns({Song()}, 0, grmg::Arrangement{{0}});
    roll.updateView();
    auto add = [&](int fret, double start)
    {
        roll.edit([&](Song &s)
                  {
            RollNote n;
            n.string = 2;
            n.fret = fret;
            n.start = start;
            n.length = 1.0;
            s.notes.push_back(n); });
    };
    add(3, 0.0);
    drag(p, "volume", {1.5f});
    add(5, 2.0);
    check(steps(p) == 3, "a note, a knob, a note: three steps");
    p.getHistory().undo();
    check(p.guitar(0).getPatterns()[0].notes.size() == 1 && near(value(p, "volume"), 1.5f), "undo: the second note goes, the knob stays");
    p.getHistory().undo();
    check(p.guitar(0).getPatterns()[0].notes.size() == 1 && near(value(p, "volume"), 1.0f), "undo: the knob goes, the first note stays");
    p.getHistory().undo();
    check(p.guitar(0).getPatterns()[0].notes.empty(), "undo: the first note goes");
}

static void a_group_is_one_step()
{
    GRMGuitarProcessor p;
    {
        EditHistory::Group group(p.getHistory());
        drag(p, "volume", {1.3f});
        drag(p, "tempo", {150.0f});
        drag(p, "volume", {1.7f});
    }
    check(near(value(p, "volume"), 1.7f) && near(value(p, "tempo"), 150.0f), "the group moved two parameters");
    check(steps(p) == 1, "what a group changes is one step");
    p.getHistory().undo();
    check(near(value(p, "volume"), 1.0f) && near(value(p, "tempo"), 120.0f), "undo: both back, the volume to where it was before the group");
}

static void a_preset_is_one_step()
{
    GRMGuitarProcessor p;
    drag(p, "brightness", {0.9f});
    const juce::String nameBefore = p.getPresetName(0);
    grmg::models::Preset preset;
    preset.name = "Undo test";
    preset.values["force"] = 3.5f;
    preset.values["pluck"] = 0.3f; // brightness is not in it: it goes back to its default
    const float forceBefore = value(p, "force"), pluckBefore = value(p, "pluck");
    p.applyPreset(0, preset);
    check(near(value(p, "force"), 3.5f) && near(value(p, "pluck"), 0.3f) && near(value(p, "brightness"), 0.6f) && p.getPresetName(0) == "Undo test",
          "the preset set the parameters (the others to their defaults) and the name");
    check(steps(p) == 2, "the knob, then the preset: two steps, not one per parameter");
    p.getHistory().undo();
    check(near(value(p, "force"), forceBefore) && near(value(p, "pluck"), pluckBefore) && near(value(p, "brightness"), 0.9f),
          "undo: every parameter the preset touched is back");
    check(p.getPresetName(0) == nameBefore, "undo: the preset's name is back");
    p.getHistory().redo();
    check(near(value(p, "force"), 3.5f) && p.getPresetName(0) == "Undo test", "redo: the preset again, with its name");
}

// going back to Custom must give back the notes it had: choosing Custom by hand copies the list's tuning over the six
// notes (GuitarTuning), and an undo is not a hand choosing it
static void back_to_custom_keeps_its_own_notes()
{
    GRMGuitarProcessor p;
    choose(p, "tuning", grmg::CUSTOM_TUNING); // the notes of the list's tuning are copied: one step with them
    choose(p, "open_note_0", 5);             // one string retuned by hand
    const auto custom = p.guitar(0).openNotes();
    choose(p, "tuning", 3); // a tuning of the list
    check(p.guitar(0).openNotes() != custom, "a tuning of the list replaced the custom notes on screen");
    p.getHistory().undo();
    check(p.guitar(0).openNotes() == custom, "undo to Custom: the notes it had, not the list's tuning copied over them");
    p.getHistory().redo();
    check(p.guitar(0).openNotes() != custom, "redo: the list's tuning again");
    p.getHistory().undo();
    p.getHistory().undo();
    p.getHistory().undo();
    check(!p.getHistory().canUndo(), "the choice of Custom, with the notes it copied, was one step: three steps in all");
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    a_drag_is_one_step();
    the_controls_of_the_interface();
    the_host_is_not_the_user();
    undo_tells_the_host_and_adds_nothing();
    roll_and_settings_in_one_line();
    a_group_is_one_step();
    a_preset_is_one_step();
    back_to_custom_keeps_its_own_notes();
    std::printf("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
