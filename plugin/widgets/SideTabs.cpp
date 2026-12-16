// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#include "SideTabs.h"

using namespace ui;

void SideTabs::addTab(IconId icon, const juce::String &name, std::unique_ptr<juce::Component> page)
{
    const int index = getNumTabs();
    auto button = std::make_unique<IconButton>(icon, name);
    button->setColour(juce::TextButton::buttonOnColourId, WAVE.darker(0.4f));
    button->onClick = [this, index] { setCurrentTabIndex(index); };
    addAndMakeVisible(*button);
    addChildComponent(*page);
    buttons.push_back(std::move(button));
    pages.push_back(std::move(page));
    if (current < 0)
        setCurrentTabIndex(0);
    resized();
}

void SideTabs::clearTabs()
{
    buttons.clear();
    pages.clear();
    current = -1;
}

void SideTabs::setCurrentTabIndex(int index)
{
    if (pages.empty())
        return;
    current = juce::jlimit(0, getNumTabs() - 1, index);
    for (int k = 0; k < getNumTabs(); ++k)
    {
        buttons[(size_t)k]->setToggleState(k == current, juce::dontSendNotification);
        pages[(size_t)k]->setVisible(k == current);
    }
    repaint();
}

void SideTabs::paint(juce::Graphics &g)
{
    g.fillAll(PANEL);
    if (current < 0)
        return;
    auto header = getLocalBounds().withTrimmedTop(appTheme.dimensions.sideTabHeight + appTheme.spacing.base);
    g.setColour(BRIGHT);
    g.setFont(brandFont(appTheme.typography.small));
    g.drawText(buttons[(size_t)current]->getTooltip().toUpperCase(), header.removeFromTop(appTheme.dimensions.modalRowHeight),
               juce::Justification::centredLeft);
}

void SideTabs::resized()
{
    auto area = getLocalBounds();
    auto row = area.removeFromTop(appTheme.dimensions.sideTabHeight);
    area.removeFromTop(appTheme.spacing.base + appTheme.dimensions.modalRowHeight);
    const int gap = appTheme.spacing.base;
    for (int k = 0; k < getNumTabs(); ++k)
    {
        const int right = (k + 1) * (getWidth() + gap) / getNumTabs() - gap;
        buttons[(size_t)k]->setBounds(row.removeFromLeft(right - row.getX()));
        row.removeFromLeft(gap);
        pages[(size_t)k]->setBounds(area);
    }
}
