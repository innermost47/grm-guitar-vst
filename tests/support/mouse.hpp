// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// A mouse for the interface tests: a gesture (down, drags, up) sent straight to a component, with its modifiers.
#pragma once

#include <JuceHeader.h>

namespace test_support
{
    class Mouse
    {
    public:
        explicit Mouse(juce::Component &target) : target(target) {}

        void down(juce::Point<float> at, juce::ModifierKeys mods = {})
        {
            from = at;
            held = mods.withFlags(juce::ModifierKeys::leftButtonModifier);
            dragged = false;
            target.mouseDown(event(at));
        }
        void drag(juce::Point<float> to)
        {
            dragged = true;
            target.mouseDrag(event(to));
        }
        void up(juce::Point<float> at)
        {
            target.mouseUp(event(at));
        }
        void click(juce::Point<float> at, juce::ModifierKeys mods = {})
        {
            down(at, mods);
            up(at);
        }
        void doubleClick(juce::Point<float> at)
        {
            click(at);
            target.mouseDown(event(at, 2));
            target.mouseUp(event(at, 2));
        }
        // a drag from `a` to `b` in a few moves
        void stroke(juce::Point<float> a, juce::Point<float> b, juce::ModifierKeys mods = {})
        {
            down(a, mods);
            for (int k = 1; k <= 4; ++k)
                drag(a + (b - a) * (k / 4.0f));
            up(b);
        }

    private:
        juce::Component &target;
        juce::Point<float> from;
        juce::ModifierKeys held;
        bool dragged = false;

        juce::MouseEvent event(juce::Point<float> at, int clicks = 1) const
        {
            const auto now = juce::Time::getCurrentTime();
            return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), at, held, 1.0f, 0.0f, 0.0f, 0.0f,
                                    0.0f, &target, &target, now, from, now, clicks, dragged);
        }
    };
}
