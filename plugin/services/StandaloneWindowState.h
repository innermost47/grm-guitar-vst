// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#pragma once

#include "AppSettings.h"

// Standalone-only preferences. The outer rectangle includes JUCE's title bar.
// The editor can be detached before it is destroyed, so track the window while attached.
class StandaloneWindowState final : private juce::ComponentListener
{
public:
    using Rect = juce::Rectangle<int>;

    StandaloneWindowState(juce::DocumentWindow &owner, juce::ComponentBoundsConstrainer &limits,
                          double aspect, int minimumWidth,
                          const juce::File &file = ui::appSettings(ui::WINDOW_SUFFIX).getDefaultFile())
        : window(owner), constrainer(limits), ratio(aspect), minWidth(minimumWidth),
          settings(file, ui::appSettings(ui::WINDOW_SUFFIX))
    {
        normal = Rect::fromString(settings.getValue("normalBounds"));
        if (normal.isEmpty())
            normal = window.getBounds();
        else
            maximized = settings.getBoolValue("maximized");

        apply(workArea(normal));
        window.addComponentListener(this);
    }

    ~StandaloneWindowState() override
    {
        window.removeComponentListener(this);
        if (!normal.isEmpty())
        {
            settings.setValue("normalBounds", normal.toString());
            settings.setValue("maximized", maximized);
            settings.saveIfNeeded();
        }
    }

    void toggle()
    {
        maximized = !maximized;
        apply(workArea(window.getBounds()));
    }

    void refresh()
    {
        if (window.isMinimised())
            return;
        const auto area = workArea(window.getBounds());
        if (area != lastArea)
            apply(area);
    }

    static Rect workArea(Rect bounds)
    {
        const auto &displays = juce::Desktop::getInstance().getDisplays();
        auto *display = displays.getDisplayForRect(bounds);
        if (display == nullptr || !display->logicalBounds.toNearestInt().intersects(bounds))
            display = displays.getPrimaryDisplay();
        return display != nullptr ? display->userBounds.toNearestInt() : Rect{};
    }

private:
    void apply(Rect area)
    {
        if (area.isEmpty())
            return;
        const juce::ScopedValueSetter<bool> guard(applying, true);
        lastArea = area;
        const auto border = window.getContentComponentBorder();
        const auto inner = border.subtractedFrom(area);
        const int maxWidth = std::min(inner.getWidth(), juce::roundToInt(inner.getHeight() * ratio));
        if (maxWidth <= 0)
            return;
        const int lower = std::min(minWidth, maxWidth);
        const int width = juce::jlimit(lower, maxWidth, normal.getWidth() - border.getLeftAndRight());
        const auto height = [this](int w) { return juce::roundToInt(w / ratio); };
        normal = normal.withSize(width + border.getLeftAndRight(), height(width) + border.getTopAndBottom());
        if (!normal.intersects(area))
            normal = normal.withCentre(area.getCentre());
        normal = normal.constrainedWithin(area);

        constrainer.setFixedAspectRatio(maximized ? 0.0 : ratio);
        constrainer.setSizeLimits(lower, height(lower), maximized ? inner.getWidth() : maxWidth,
                                  maximized ? inner.getHeight() : height(maxWidth));
        window.setBounds(maximized ? area : normal);
    }

    void componentMovedOrResized(juce::Component &, bool, bool resized) override
    {
        if (applying || window.isMinimised() || window.getBounds().isEmpty())
            return;

        if (maximized && resized && (window.getWidth() != lastArea.getWidth() || window.getHeight() != lastArea.getHeight())
            && workArea(window.getBounds()) == lastArea)
        {
            // A manual resize leaves full screen. Reapply the normal aspect
            // on the next frame, outside the native resize callback.
            maximized = false;
            lastArea = {};
        }
        if (!maximized)
            normal = window.getBounds();
    }

    juce::DocumentWindow &window;
    juce::ComponentBoundsConstrainer &constrainer;
    const double ratio;
    const int minWidth;
    juce::PropertiesFile settings;
    Rect normal, lastArea;
    bool maximized = false, applying = false;
};
