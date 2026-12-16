// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// The guitars of the plugin (Anthony, 02/12/2026: duplicate a guitar from a right click on its mixer strip): a
// duplicate is the same guitar (sound, patterns, mixer strip, preset) right after the original, selected, the guitars
// after it one slot further; it is its own (editing it leaves the original); a deleted guitar takes the ones after it
// down one slot; the strip's menu duplicates and deletes, never past the slots there are nor the last guitar. A
// guitar's arrangement (03/12/2026: the order its patterns play in, brought by a tablature, for the arrangement view)
// goes with its patterns: duplicated, moved, kept right when a pattern is inserted or deleted, saved with the session.
#include <cstdio>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../plugin/PluginProcessor.h"
#include "../plugin/views/MixerView.h"
#include "../core/playability.hpp"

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

static float plain(GRMGuitarProcessor &p, int g, const char *id)
{
    auto *param = p.params.getParameter(GuitarTrack::paramId(g, id));
    return param->convertFrom0to1(param->getValue());
}

static void set(GRMGuitarProcessor &p, int g, const char *id, float value)
{
    auto *param = p.params.getParameter(GuitarTrack::paramId(g, id));
    param->setValueNotifyingHost(param->convertTo0to1(value));
}

// a pattern of `bars` bars with one note on string 0 at fret `fret`
static grmg::Song pattern(int bars, int fret)
{
    grmg::Song s;
    s.bars = bars;
    grmg::models::RollNote n;
    n.string = 0;
    n.fret = fret;
    n.start = 0.0;
    n.length = 1.0;
    s.notes.push_back(n);
    return s;
}

// what a guitar holds, to tell two apart
static bool same_guitar(GRMGuitarProcessor &p, int a, int b)
{
    const auto pa = p.guitar(a).getPatterns(), pb = p.guitar(b).getPatterns();
    bool patterns = pa.size() == pb.size();
    for (size_t k = 0; patterns && k < pa.size(); ++k)
        patterns = pa[k].to_text() == pb[k].to_text();
    return patterns && p.guitar(a).getArrangement() == p.guitar(b).getArrangement() && plain(p, a, "force") == plain(p, b, "force") && plain(p, a, "mix_gain") == plain(p, b, "mix_gain") &&
           plain(p, a, "mix_pan") == plain(p, b, "mix_pan") && p.getPresetName(a) == p.getPresetName(b);
}

// the menu item named `text` in `menu`: run it (false when it is not there or not enabled)
static bool choose(const juce::PopupMenu &menu, const juce::String &text)
{
    for (juce::PopupMenu::MenuItemIterator it(menu); it.next();)
    {
        auto &item = it.getItem();
        if (item.text == text)
        {
            if (!item.isEnabled || !item.action)
                return false;
            item.action();
            return true;
        }
    }
    return false;
}

static bool enabled(const juce::PopupMenu &menu, const juce::String &text)
{
    for (juce::PopupMenu::MenuItemIterator it(menu); it.next();)
        if (it.getItem().text == text)
            return it.getItem().isEnabled;
    return false;
}

static bool intro(const juce::String &output)
{
    std::unique_ptr<juce::AudioProcessor> plugin(createPluginFilter());
    auto &p = dynamic_cast<GRMGuitarProcessor &>(*plugin);
    check(p.getGuitarCount() == 2 && plain(p, 0, "mix_pan") < 0 && plain(p, 1, "mix_pan") > 0,
          "opening duo has separate stereo positions");
    for (int i = 0; i < 2; ++i)
    {
        const auto song = p.guitar(i).getSong();
        const auto rig = p.guitar(i).readSettings();
        check(rig.string_set == grmg::INTRO_NYLON + i && rig.pick && rig.room_size == grmg::INTRO_CHURCH &&
              rig.room_material == grmg::INTRO_BRICK && std::abs(rig.room_distance - 0.3) < 1e-5,
              "picked nylon in a painted brick church");
        check(std::abs(rig.pluck - (i ? 0.11 : 0.09)) < 1e-5, "distinct near-bridge pluck points");
        auto issues = grmg::impossible_moments(song, rig.pick, true);
        for (const auto &issue : issues)
            std::printf("part %d beat %.3f: %s\\n", i, issue.beat, issue.why.c_str());
        check(issues.empty() && song.overlaps().empty(), "intro lies under the hands");
        grmg::Song copy;
        check(song.zones.all().size() == 3 * grmg::INTRO_BARS && copy.from_text(song.to_text()) &&
              copy.to_text() == song.to_text(), "intro gesture regions survive save and recall");
    }
    if (output.isEmpty()) return true;
    const auto file = juce::File::getCurrentWorkingDirectory().getChildFile(output);
    if (file.exists()) return false;
    p.setPlayConfigDetails(0, 2, 48000, 512);
    p.prepareToPlay(48000, 512);
    juce::AudioBuffer<float> block(2, 512);
    juce::MidiBuffer midi;
    block.clear();
    p.processBlock(block, midi);
    p.exportSong(file);
    while (p.isExporting()) juce::Thread::sleep(50);
    p.releaseResources();
    return file.getSize() > 0;
}

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (!intro(argc > 1 ? juce::String(argv[1]) : juce::String{})) return 1;
    GRMGuitarProcessor processor;
    const auto initial = processor.captureStructure();
    processor.loadIntro();
    check(processor.getHistory().undo() && processor.captureStructure() == initial &&
          std::abs(plain(processor, 0, "mix_pan")) < 1e-6f, "one undo restores the session before loading the duo");
    processor.addGuitar();
    processor.addGuitar(); // three guitars
    for (int g = 0; g < 3; ++g)
    {
        set(processor, g, "force", 1.0f + (float)g);
        set(processor, g, "mix_gain", -3.0f * (float)g);
        processor.guitar(g).setPatterns({pattern(2, g), pattern(4, 5 + g)}, 1, grmg::Arrangement{{0, 1, 1, g % 2}});
        processor.setPresetName(g, "preset " + juce::String(g));
    }
    set(processor, 0, "mix_pan", 0.4f);

    // ---- a duplicate right after the original, the guitars after it one slot further
    processor.duplicateGuitar(0);
    check(processor.getGuitarCount() == 4 && processor.getSelectedGuitar() == 1, "a duplicate: one guitar more, selected");
    check(same_guitar(processor, 0, 1), "a duplicate: its sound, patterns, mixer strip and preset are the original's");
    check(processor.guitar(1).getEditingPattern() == 1, "a duplicate: the pattern being edited too");
    check(std::abs(plain(processor, 2, "force") - 2.0f) < 1e-4f && std::abs(plain(processor, 3, "force") - 3.0f) < 1e-4f &&
              processor.guitar(2).getPatterns()[0].notes[0].fret == 1 && processor.getPresetName(3) == "preset 2",
          "a duplicate: the guitars after it moved one slot, with everything they had");

    // ---- it is its own
    set(processor, 1, "force", 5.0f);
    processor.guitar(1).setPatterns({pattern(1, 9)}, 0, grmg::Arrangement{{0, 1, 2}});
    check(std::abs(plain(processor, 0, "force") - 1.0f) < 1e-4f && processor.guitar(0).getPatterns().size() == 2 &&
              processor.guitar(0).getArrangement().order == std::vector<int>({0, 1, 1, 0}),
          "editing the duplicate leaves the original");
    check(processor.guitar(1).getArrangement().order == std::vector<int>({0}), "an arrangement keeps only the patterns there are");

    // ---- the arrangement follows its guitar's patterns, and is saved with the session
    processor.selectGuitar(0);
    processor.selectPattern(0);
    processor.addPattern(false); // a new pattern 1: the old pattern 1 is now 2
    check(processor.guitar(0).getArrangement().order == std::vector<int>({0, 2, 2, 0}), "a pattern inserted: the arrangement follows");
    processor.selectPattern(0);
    processor.deletePattern(); // pattern 0 leaves the song
    check(processor.guitar(0).getArrangement().order == std::vector<int>({1, 1}), "a pattern deleted: it leaves the arrangement");
    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    processor.guitar(0).setPatterns(processor.guitar(0).getPatterns(), 0, {});
    processor.setStateInformation(saved.getData(), (int)saved.getSize());
    check(processor.guitar(0).getArrangement().order == std::vector<int>({1, 1}) &&
              processor.guitar(2).getArrangement().order == std::vector<int>({0, 1, 1, 1}),
          "every guitar's arrangement saved with the session and read back");

    // ---- the strip's menu
    MixerView mixer(processor);
    mixer.setSize(1000, 400);
    check(choose(mixer.stripMenu(2), "Duplicate") && processor.getGuitarCount() == 5 && processor.getSelectedGuitar() == 3 &&
              same_guitar(processor, 2, 3),
          "the strip's menu duplicates its guitar");
    check(choose(mixer.stripMenu(3), "Delete") && processor.getGuitarCount() == 4 &&
              std::abs(plain(processor, 3, "force") - 3.0f) < 1e-4f && processor.getPresetName(3) == "preset 2",
          "the strip's menu deletes its guitar, the ones after it move down");
    while (processor.getGuitarCount() < GRMGuitarProcessor::MAX_GUITARS)
        processor.duplicateGuitar(0);
    check(!enabled(mixer.stripMenu(0), "Duplicate"), "no duplicate past the slots there are");
    processor.duplicateGuitar(0);
    check(processor.getGuitarCount() == GRMGuitarProcessor::MAX_GUITARS, "duplicateGuitar does nothing when every slot is taken");
    while (processor.getGuitarCount() > 1)
        processor.removeGuitar(processor.getGuitarCount() - 1);
    check(!enabled(mixer.stripMenu(0), "Delete") && enabled(mixer.stripMenu(0), "Duplicate"), "the last guitar is never deleted");

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
