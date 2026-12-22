// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#include <cstdio>
#include "../plugin/services/StandaloneWindowState.h"

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::TemporaryFile preferences(".window");
    const auto file = preferences.getFile();
    using Rect = juce::Rectangle<int>;
    const auto area = StandaloneWindowState::workArea({});
    if (area.isEmpty())
        return 1;
    const auto check = [](bool ok, const char *description)
    {
        if (!ok)
            std::printf("FAIL %s\n", description);
        return ok ? 0 : 1;
    };
    int failures = 0;
    juce::ComponentBoundsConstrainer limits;
    const auto start = area.withSizeKeepingCentre(area.getWidth() / 2, area.getHeight() / 2);
    Rect normal;
    {
        juce::DocumentWindow window("First launch", juce::Colours::black, 0, false);
        window.setBounds(start);
        StandaloneWindowState state(window, limits, 2.0, 320, file);
        failures += check(window.getBounds() != area, "first launch stays windowed");
        window.setTopLeftPosition(area.getX() + 10, area.getY() + 10);
        normal = window.getBounds();
        state.toggle();
        failures += check(window.getBounds() == area, "fill only the usable area");
    }
    {
        juce::DocumentWindow window("Second launch", juce::Colours::black, 0, false);
        window.setBounds(start);
        StandaloneWindowState state(window, limits, 2.0, 320, file);
        failures += check(window.getBounds() == area && limits.getFixedAspectRatio() == 0, "reopen maximized");
        state.toggle();
        failures += check(window.getBounds() == normal && limits.getFixedAspectRatio() == 2, "restore normal geometry");
    }
    {
        juce::DocumentWindow window("Third launch", juce::Colours::black, 0, false);
        window.setBounds(start);
        StandaloneWindowState state(window, limits, 2.0, 320, file);
        failures += check(window.getBounds() == normal, "reopen windowed");
        window.setBounds(100000, 100000, 8000, 4000);
    }
    {
        juce::DocumentWindow window("Display removed", juce::Colours::black, 0, false);
        window.setBounds(start);
        StandaloneWindowState state(window, limits, 2.0, 320, file);
        failures += check(area.contains(window.getBounds()), "recover on the primary display");
        state.toggle();
        state.toggle();
        failures += check(area.contains(window.getBounds()), "restored bounds stay reachable");
        state.toggle();
        window.setBounds(normal);
        state.refresh();
        failures += check(window.getBounds() == normal && limits.getFixedAspectRatio() == 2, "manual resize leaves full screen");
    }
    std::printf("8 checks, %d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
