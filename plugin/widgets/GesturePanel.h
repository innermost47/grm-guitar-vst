// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#pragma once
#include "RollView.h"
#include "../../core/gesture_generator.hpp"

class GesturePanel final : public juce::Component
{
public:
    GesturePanel(GRMGuitarProcessor &, RollView &, int lane, const juce::File &library = {});
    ~GesturePanel() override { stop(); }
    void resized() override;
    void paint(juce::Graphics &) override;
    void apply();
    std::function<void(bool)> validity;
    void stop();

private:
    GRMGuitarProcessor &processor;
    RollView &roll;
    const int lane, track, pattern, version;
    int rate;
    const grmg::Song original;
    const juce::File storage;
    grmg::Song result;
    juce::ComboBox shape, range, source, mode, saved;
    juce::TextEditor name;
    juce::TextButton preview{"Preview"}, save{"Save"}, next{"Next phrase"};
    juce::Label status;
    juce::ToggleButton reset{"Reset manual edits"}, bake{"Bake"};
    bool recalled = false, valid = true;
    void recall(const grmg::models::Gesture &);
    void changed() { recalled = false; update(); }
    std::array<juce::Slider, 7> knobs;
    juce::Rectangle<int> plot;
    int first = 0, count = 0, selectionStart = 0, selectionEnd = 0;
    double phase = 0;
    bool started = false, listening = false;
    juce::Array<juce::File> files;
    juce::File folder() const;
    void refreshFiles();
    void saveShape();
    void loadShape();
    void update();
    bool current() const;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GesturePanel)
};
