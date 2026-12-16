// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// StepLane.h
//
// One lane of steps under the roll (a Feel lane: force, timing, palm or pick):
// a bar per snap interval, drawn in notches (FEEL_NOTCHES across the lane; Shift: freely), on the roll's own time axis,
// shown as far as notes can be written (past the pattern's end, under a veil: what would play there).
// Its bars are edited as the roll's notes are:
//   - drag across it: draw (Shift: between the notches);
//   - Ctrl+drag: a rectangle of selection, the bars it touches (Ctrl+Shift: added to the selection); Ctrl+click adds
//     a bar to the selection, or removes a selected one;
//   - Ctrl+drag a selected bar: the selection moves, along the lane (steps) and up or down (notches);
//   - Ctrl+A / C / X / V / D, Del, Esc on the selection as in the roll; Ctrl+Z / Ctrl+Y (Ctrl+Shift+Z) undo through the
//     roll, one undo per gesture.
// It reads and writes through its owner (the roll): its values, its time axis, its changes.
#pragma once

#include <functional>
#include <vector>

#include <JuceHeader.h>

#include "../../constants/ui.hpp"
#include "../../constants/core.hpp"
#include "StepSelection.h"

class StepLane : public juce::Component
{
public:
    struct Host
    {
        std::function<const std::vector<double> &()> values; // one per snap interval from the pattern's start, as shown
        std::function<float(double)> beatToX;
        std::function<double(float)> xToBeat;
        std::function<int()> beatsPerBar;  // the roll's bar, for the grid's bar lines
        std::function<int()> patternSteps; // the pattern's end: the veil starts there
        // a change of the lane, which first reaches step `upto` (it may be written past the pattern's end); `gesture`
        // true for the first change of a gesture (the roll keeps one undo for it)
        std::function<void(const std::function<void(std::vector<double> &)> &, int upto, bool gesture)> edit;
        std::function<int()> maxSteps; // as far as a lane can be written
        std::function<void()> undo, redo;
        std::function<double(double)> pickAngle;
        std::function<double()> stepBeats = [] { return grmg::FEEL_STEP_BEATS; };
        std::function<void()> generate;
        std::function<const std::vector<grmg::models::GestureZone> &()> zones;
        std::function<int()> storageRate;
        std::function<void(int)> reopen;
        std::function<bool(int &, int &)> noteRange;
        std::function<int(int)> technique;
        std::function<bool(int)> picked;
        std::function<void(int, int, int)> setTechnique;
        std::function<void(juce::PopupMenu &, const juce::PopupMenu::Options &, std::function<void(int)>)> popup =
            [](auto &menu, const auto &options, auto result) { menu.showMenuAsync(options, std::move(result)); };
        int laneIndex = -1;
    };

    // signedLane: -1 .. 1 around a middle line (force, timing); else 0 .. 1 from the bottom (palm)
    StepLane(juce::String name, juce::Colour colour, bool signedLane, int gutter, Host host);

    // the selected stretch: from the first selected step to the last (steps [from, to)); false: none
    bool selection(int &from, int &to) const;
    const StepSelection &getSelection() const { return selected; }
    const std::vector<double> &shownValues() const { return host.values(); }

    void flushClick(bool force = false);
    void resetGrid() { pending = -1; selected.clear(); pasteAt = 0; lastStep = -1; gesture = Gesture::none; }
    void enablementChanged() override;
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseEnter(const juce::MouseEvent &) override { repaint(); }
    void mouseExit(const juce::MouseEvent &) override { repaint(); }
    void focusGained(FocusChangeType) override { repaint(); } // the paste marker shows
    void focusLost(FocusChangeType) override { repaint(); }
    bool keyPressed(const juce::KeyPress &) override;

private:
    int pending = -1;
    double pendingValue = 0, deadline = 0;
    void showMenu(const juce::MouseEvent &);
    enum class Gesture
    {
        none,
        draw,  // drawing bars
        lasso, // Ctrl: a rectangle of selection (a click: one bar added)
        move   // Ctrl on a selected bar: the selection moves (a click: that bar removed)
    };

    juce::String name;
    juce::Colour colour;
    bool signedLane;
    int gutter;
    Host host;

    StepSelection selected, before; // the selection, and as it was when the gesture started
    Gesture gesture = Gesture::none;
    bool changed = false;         // the gesture has changed the lane (its first change opens an undo)
    bool dragged = false;         // the mouse has moved enough to be a drag, not a click
    int downStep = 0;             // where the gesture started
    juce::Point<float> downAt, lassoTo;
    std::vector<double> base;     // the lane when a move started
    int touchedFrom = 0, touchedTo = 0; // the steps a move has written so far, [from, to)
    int pasteAt = 0;              // the last step clicked: where Ctrl+V pastes
    int lastStep = -1;            // the last step drawn in this gesture
    double lastValue = 0.0;

    int stepAt(float x) const;
    double lowest() const { return signedLane ? -1.0 : 0.0; }
    double notchSize() const;
    double notched(double v) const; // on the lane's notches, within its range
    double valueAt(float y, bool fine) const;
    float yOf(double v) const;
    juce::Rectangle<float> barOf(int step, double value) const;
    double neutral() const { return 0.0; }

    void draw(int step, double value);
    void lasso(juce::Point<float> to);
    void move(int steps, int notches);
    // one undoable change: these steps get these values
    void write(const std::vector<std::pair<int, double>> &steps);
    void writeSelected(const std::function<double(int)> &value);
    void paste(const ui::StepClip &clip, int at);

    // what Ctrl+C took, for any lane of the same kind
    static ui::StepClip &clipboard(bool signedLane);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StepLane)
};
