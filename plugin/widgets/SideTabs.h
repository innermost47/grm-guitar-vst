// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// SideTabs.h
//
// The selected settings page below a row of icon tabs.
#pragma once

#include <memory>
#include <vector>

#include <JuceHeader.h>

#include "IconButton.h"

class SideTabs : public juce::Component
{
public:
    SideTabs() = default;
    void addTab(ui::IconId icon, const juce::String &name, std::unique_ptr<juce::Component> page);
    void clearTabs();
    int getCurrentTabIndex() const { return current; }
    void setCurrentTabIndex(int index);
    int getNumTabs() const { return (int)pages.size(); }

    void paint(juce::Graphics &) override;
    void resized() override;

private:
    std::vector<std::unique_ptr<IconButton>> buttons;
    std::vector<std::unique_ptr<juce::Component>> pages;
    int current = -1;
    const ui::theme::AppTheme appTheme = ui::theme::AppTheme::fromScale(1.0f);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SideTabs)
};
