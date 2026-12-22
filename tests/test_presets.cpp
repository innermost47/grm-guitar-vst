// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// The presets: the factory's are embedded, sorted, and name only real settings of a guitar within their ranges; one
// of the user's is written, found again (by another library: another instance, another project), replaced, deleted;
// a guitar's sound goes into a preset and comes back from it, its mixer strip stays, a setting the preset does not
// name goes to its default; the guitar's preset is in the session; the menu shows them and applies the one chosen.
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../plugin/PluginProcessor.h"
#include "../plugin/services/PresetLibrary.h"
#include "../plugin/widgets/PresetBar.h"

using namespace grmg;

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

static float plain(GRMGuitarProcessor &p, const char *id)
{
    auto *param = p.params.getParameter(id);
    return param->convertFrom0to1(param->getValue());
}

static void set(GRMGuitarProcessor &p, const char *id, float value)
{
    auto *param = p.params.getParameter(id);
    param->setValueNotifyingHost(param->convertTo0to1(value));
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("grm-guitar-presets-test");
    folder.deleteRecursively();

    // ---- every setting a guitar has is one a preset, a duplicate and a deleted neighbour carry (the second guitar's
    // parameters, "g2_...", are the list as the plugin really builds it)
    {
        GRMGuitarProcessor processor;
        std::set<std::string> visited, missing;
        for_each_guitar_param([&](const std::string &id)
                              { visited.insert(id); });
        for (auto *p : processor.getParameters())
            if (auto *ranged = dynamic_cast<juce::RangedAudioParameter *>(p))
            {
                const auto id = ranged->paramID.toStdString();
                if (id.rfind("g2_", 0) == 0 && !visited.count(id.substr(3)))
                    missing.insert(id.substr(3));
            }
        for (const auto &id : missing)
            std::printf("     not carried: %s\n", id.c_str());
        check(missing.empty(), "every setting of a guitar is carried by its presets and copies");

        // a guitar tuned to G# by hand, on its own strings and scale, played its own way
        set(processor, "tuning", (float)CUSTOM_TUNING);
        const int gsharp[NUM_STRINGS] = {32, 37, 42, 47, 51, 56}; // G#1 C#2 F#2 B2 D#3 G#3
        for (int i = 0; i < NUM_STRINGS; ++i)
            set(processor, OPEN_NOTE_PARAMS[i], (float)(gsharp[i] - OPEN_NOTE_LOWEST));
        set(processor, "string_set", 3.0f);
        set(processor, "scale_mm", 686.0f);
        set(processor, "imperfection", 0.6f);
        set(processor, "feel_depth", 1.5f);
        set(processor, "palm_coupling", -0.5f);
        const auto preset = processor.capturePreset(0, "Baritone");
        GRMGuitarProcessor other;
        other.applyPreset(0, preset);
        bool tuned = (int)plain(other, "tuning") == CUSTOM_TUNING;
        for (int i = 0; i < NUM_STRINGS; ++i)
            tuned = tuned && (int)std::lround(plain(other, OPEN_NOTE_PARAMS[i])) + OPEN_NOTE_LOWEST == gsharp[i];
        check(tuned, "a preset brings its tuning back, Custom notes included");
        check((int)plain(other, "string_set") == 3 && std::abs(plain(other, "scale_mm") - 686.0f) < 0.5f,
              "a preset brings its strings and its scale back");
        check(std::abs(plain(other, "imperfection") - 0.6f) < 1e-3f && std::abs(plain(other, "feel_depth") - 1.5f) < 1e-3f &&
                  std::abs(plain(other, "palm_coupling") + 0.5f) < 1e-3f,
              "a preset brings its player back");
    }

    // ---- the factory's
    PresetLibrary library(folder);
    const auto all = library.list();
    int acoustic = 0, electric = 0;
    for (const auto &p : all)
    {
        acoustic += p.factory && p.category == "Acoustic";
        electric += p.factory && p.category == "Electric";
    }
    check(acoustic >= 5 && electric >= 5, "the factory has acoustic and electric presets");
    check(!all.empty() && all.front().category == "Acoustic" && all.back().category == "Electric", "the menu goes by category");

    GRMGuitarProcessor processor;
    bool real = true, inRange = true, noMixer = true;
    for (const auto &p : all)
        for (const auto &[id, value] : p.values)
        {
            auto *param = processor.params.getParameter(id);
            real &= param != nullptr;
            noMixer &= !grmg::is_mixer_param(id);
            if (param != nullptr)
            {
                const auto range = param->getNormalisableRange();
                inRange &= value >= range.start - 1e-4f && value <= range.end + 1e-4f;
            }
            if (param == nullptr)
                std::printf("      unknown setting %s in %s\n", id.c_str(), p.name.c_str());
        }
    check(real, "the factory presets name only real settings");
    check(inRange, "the factory presets stay within the settings' ranges");
    check(noMixer, "the factory presets leave the mixer strip");

    bool clean = true;
    for (const auto &preset : all)
    {
        processor.applyPreset(0, preset);
        if (processor.presetDirtyCheck(0, preset)())
        {
            std::printf("Unexpected dirty mark on %s\n", preset.name.c_str());
            clean = false;
        }
    }
    check(clean, "all factory sounds start clean, including implicit defaults");

    // ---- a guitar's sound into a preset and back; its mixer strip stays
    set(processor, "force", 4.0f);
    set(processor, "room_distance", 3.0f);
    set(processor, "mix_gain", 6.0f);
    const auto mine = processor.capturePreset(0, "Mine");
    check(mine.values.count("force") && !mine.values.count("mix_gain"), "a preset holds the sound, not the mixer strip");
    check(library.save(mine), "a preset of one's own is written");
    PresetLibrary other(folder); // another instance, another project
    const auto found = other.find("Mine", false);
    check(found && std::abs(found->values.at("force") - 4.0f) < 1e-4f && found->category == ui::PRESET_CUSTOM_CATEGORY,
          "another library finds it, as it was");
    check(!other.list().empty() && other.list().back().name == "Mine", "the user's come after the factory's");

    set(processor, "force", 1.0f);
    set(processor, "mix_gain", -3.0f);
    processor.applyPreset(0, *found);
    check(std::abs(plain(processor, "force") - 4.0f) < 1e-3f && std::abs(plain(processor, "room_distance") - 3.0f) < 1e-3f,
          "the preset gives the guitar its sound back");
    check(std::abs(plain(processor, "mix_gain") + 3.0f) < 1e-3f, "the mixer strip stays as it is");
    check(processor.getPresetName(0) == "Mine", "the guitar knows its preset");

    const auto piezo = library.find("Piezo on stage", true);
    check(piezo.has_value(), "a factory preset is found by its name");
    if (piezo)
    {
        processor.applyPreset(0, *piezo);
        auto *force = processor.params.getParameter("force");
        check((int)plain(processor, "sensor") == 2 && plain(processor, "room_on") < 0.5f, "a factory preset sets what it names");
        check(std::abs(force->getValue() - force->getDefaultValue()) < 1e-6f, "a setting it does not name is at its default");
    }

    // ---- replaced, then deleted
    auto louder = mine;
    louder.values["force"] = 5.0f;
    check(library.save(louder) && library.list().size() == all.size() + 1, "saving the same name replaces it");
    check(std::abs(library.find("Mine", false)->values.at("force") - 5.0f) < 1e-4f, "with its new sound");
    check(library.remove("Mine") && !library.userHas("Mine") && library.list().size() == all.size(), "a preset of one's own is deleted");
    check(!library.remove("Piezo on stage"), "a factory preset cannot be deleted");

    auto shadow = mine;
    shadow.name = "PIEZO ON STAGE";
    check(piezo && !library.save(shadow) && !library.save(*piezo) && !library.rename(piezo->name, "Other"),
          "factory presets cannot be shadowed, saved over or renamed");
    check(library.save(mine) && !library.rename("Mine", "Piezo on stage") && library.userHas("Mine"),
          "a factory name cannot be a rename destination");
    const bool renamed = library.rename("Mine", "Solo");
    const auto solo = other.find("Solo", false);
    check(renamed && !library.userHas("Mine") && solo && found && solo->values == found->values, "rename preserves the stored sound");
    check(library.save(louder) && !library.rename("Solo", "Mine") && library.userHas("Solo"),
          "rename cannot overwrite another custom preset");

    // ---- the guitar's preset is in the session
    {
        juce::MemoryBlock state;
        processor.getStateInformation(state);
        GRMGuitarProcessor restored;
        restored.setStateInformation(state.getData(), (int)state.getSize());
        check(restored.getPresetName(0) == "Piezo on stage", "the guitar's preset comes back with the session");
    }

    // ---- the menu
    {
        PresetBar bar(&library);
        juce::String applied;
        bar.apply = [&](const grmg::models::Preset &p)
        {
            applied = juce::String(p.name);
            processor.applyPreset(0, p);
        };
        bar.currentName = [&]
        { return processor.getPresetName(0); };
        bar.dirtyCheck = [&](const auto &preset) { return processor.presetDirtyCheck(0, preset); };
        bar.changeName = [&](const auto &, const auto &name) { processor.setPresetName(0, name); };
        bar.refresh();
        const auto &shown = bar.getShown();
        int crunch = -1;
        for (size_t k = 0; k < shown.size(); ++k)
            if (shown[k].name == "British crunch")
                crunch = (int)k;
        check(crunch >= 0, "the menu shows the factory presets");
        bar.choose(crunch);
        check(applied == "British crunch" && bar.getMenu().getText() == "British crunch" && (int)plain(processor, "amp_lead_model") == 1,
              "choosing one in the menu gives it to the guitar");

        const auto initial = plain(processor, "force");
        set(processor, "mix_gain", 1.0f);
        bar.follow();
        check(bar.getMenu().getText() == "British crunch", "a mixer change leaves the preset clean");
        set(processor, "force", initial > 2 ? 1 : 4);
        bar.follow();
        check(bar.getMenu().getText() == "British crunch *", "a sound change marks the factory preset");
        set(processor, "force", initial);
        bar.follow();
        check(bar.getMenu().getText() == "British crunch", "restoring the value clears the mark");

        auto *force = processor.params.getParameter("force");
        force->beginChangeGesture();
        set(processor, "force", initial > 2 ? 1 : 4);
        force->endChangeGesture();
        processor.getHistory().undo();
        bar.follow();
        check(bar.getMenu().getText() == "British crunch", "undo clears the mark");
        processor.getHistory().redo();
        bar.follow();
        check(bar.getMenu().getText() == "British crunch *", "redo restores the mark");
        processor.getHistory().undo();
        bar.follow();

        // Ctrl+Z / Ctrl+Y give the guitar another preset name without the menu being asked: the menu follows it (the
        // editor does it at every frame), without reading the presets' folder again
        const juce::String before = processor.getPresetName(0) == "British crunch" ? juce::String("Piezo on stage") : processor.getPresetName(0);
        processor.getHistory().undo();
        bar.follow();
        check(processor.getPresetName(0) == before && bar.getMenu().getText() == before, "undo of a preset: the menu shows the preset it went back to");
        processor.getHistory().redo();
        bar.follow();
        check(processor.getPresetName(0) == "British crunch" && bar.getMenu().getText() == "British crunch", "redo: the menu shows the preset again");

        // saved from the dialog without a key typed (Bitwig, 02/12/2026: the host kept the keyboard, the name stayed
        // empty and nothing was saved): a free name is ready, Save writes it, the menu shows it under Custom, chosen
        std::unique_ptr<Modal> dialog;
        bar.showDialog = [&](std::unique_ptr<Modal> d) { dialog = std::move(d); };
        bar.capture = [&](const std::string &name) { return processor.capturePreset(0, name); };
        const auto expected = bar.getLibrary().freeName(ui::PRESET_NEW_NAME);
        juce::Button *saveButton = nullptr;
        for (auto *c : bar.getChildren())
            if (auto *b = dynamic_cast<juce::Button *>(c); b != nullptr && saveButton == nullptr)
                saveButton = b; // the first button of the bar: save
        if (saveButton != nullptr)
            saveButton->onClick();
        juce::TextButton *ok = nullptr;
        if (dialog != nullptr)
            for (auto *c : dialog->getChildren())
                if (auto *b = dynamic_cast<juce::TextButton *>(c); b != nullptr && b->getButtonText() == "Save")
                    ok = b;
        check(ok != nullptr && ok->isEnabled(), "the save dialog: Save ready before anything is typed");
        if (ok != nullptr && ok->isEnabled()) // a click on a greyed button does nothing
            ok->onClick();
        const grmg::models::Preset *saved = nullptr;
        for (const auto &p : bar.getShown())
            if (p.name == expected && !p.factory)
                saved = &p;
        check(saved != nullptr && saved->category == "Custom" && bar.getMenu().getText() == juce::String(expected),
              "saved with its ready name, in the menu under Custom, chosen");
        set(processor, "force", initial > 2 ? 1 : 4);
        bar.follow();
        const auto replacement = bar.getLibrary().freeName("GRM rename test");
        saveButton->onClick();
        juce::TextButton *rename = nullptr;
        for (auto *child : dialog->getChildren())
            if (auto *field = dynamic_cast<juce::TextEditor *>(child))
            {
                field->setText(juce::String(replacement), false);
                field->onTextChange();
            }
        for (auto *child : dialog->getChildren())
        {
            if (auto *button = dynamic_cast<juce::TextButton *>(child); button && button->getButtonText() == "Rename")
                rename = button;
        }
        if (rename)
            rename->onClick();
        check(rename && bar.getMenu().getText() == juce::String(replacement) + " *" &&
              !bar.getLibrary().userHas(expected), "rename keeps pending changes separate from the stored sound");
        check(bar.save(juce::String(replacement)) && bar.getMenu().getText() == juce::String(replacement),
              "saving the edited sound clears the mark");
        saveButton->onClick();
        const auto renamedAgain = library.freeName("Keyboard rename");
        juce::TextEditor *nameField = nullptr;
        for (auto *child : dialog->getChildren())
            if (auto *field = dynamic_cast<juce::TextEditor *>(child))
                nameField = field;
        if (nameField)
        {
            nameField->setText(juce::String(renamedAgain));
            nameField->onReturnKey();
        }
        check(!other.userHas(replacement) && other.userHas(renamedAgain) &&
              !library.getFolder().getChildFile(juce::String(replacement) + ui::PRESET_EXTENSION).exists() &&
              std::none_of(bar.getShown().begin(), bar.getShown().end(), [&](const auto &p) { return p.name == replacement; }),
              "Enter renames a custom preset without leaving the old file or menu item");
        saveButton->onClick();
        const auto copyName = library.freeName("Explicit copy");
        juce::TextButton *copy = nullptr;
        for (auto *child : dialog->getChildren())
        {
            if (auto *field = dynamic_cast<juce::TextEditor *>(child))
            {
                field->setText(juce::String(copyName), false);
                field->onTextChange();
            }
            if (auto *button = dynamic_cast<juce::TextButton *>(child); button && button->getButtonText() == "Save copy")
                copy = button;
        }
        if (copy && copy->isEnabled())
            copy->onClick();
        check(other.userHas(renamedAgain) && other.userHas(copyName), "Save copy explicitly keeps both names");
        const auto stored = bar.getLibrary().find(copyName, false);
        check(stored && bar.remove(*stored) && processor.getPresetName(0).isEmpty(), "delete detaches the sound");
        if (!rename)
            bar.getLibrary().remove(expected);
    }

    folder.deleteRecursively();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
