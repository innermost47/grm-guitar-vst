// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#include "StepLane.h"

#include <algorithm>
#include <cmath>

#include "../../constants/core.hpp"
#include "TimeGrid.h"
#include "../../core/pick_stroke.hpp"

using namespace ui;

namespace
{
    constexpr float DRAG_PIXELS = 3.0f; // less is a click
    constexpr float BAR_REACH = 3.0f;   // a rectangle of selection touches a bar this close (a flat bar is 1 px)
}

StepLane::StepLane(juce::String laneName, juce::Colour laneColour, bool isSigned, int gutterWidth, Host laneHost)
    : name(std::move(laneName)), colour(laneColour), signedLane(isSigned), gutter(gutterWidth), host(std::move(laneHost))
{
    setWantsKeyboardFocus(true);
    setName(name);
    if (host.generate)
        setDescription("Click the lane name to generate a curve. Right-click for Pick or Fingers.");
}

ui::StepClip &StepLane::clipboard(bool isSigned)
{
    static ui::StepClip signedSteps, plainSteps;
    return isSigned ? signedSteps : plainSteps;
}

bool StepLane::selection(int &from, int &to) const
{
    if (selected.empty())
        return false;
    from = selected.first();
    to = selected.last() + 1;
    return true;
}

int StepLane::stepAt(float x) const { return (int)std::floor(host.xToBeat(x) / host.stepBeats()); }

float StepLane::yOf(double v) const
{
    const float top = 2.0f, bottom = (float)getHeight() - 2.0f;
    return signedLane ? (top + bottom) * 0.5f - (float)v * (bottom - top) * 0.5f : bottom - (float)v * (bottom - top);
}

double StepLane::notchSize() const { return (1.0 - lowest()) / grmg::FEEL_NOTCHES; }

double StepLane::notched(double v) const
{
    const double lo = lowest();
    return lo + std::round((juce::jlimit(lo, 1.0, v) - lo) / notchSize()) * notchSize();
}

// a value on the lane's notches (Shift: anywhere between them)
double StepLane::valueAt(float y, bool fine) const
{
    const float top = 2.0f, bottom = (float)getHeight() - 2.0f;
    const double v = signedLane ? ((top + bottom) * 0.5f - y) / ((bottom - top) * 0.5f) : (bottom - y) / (bottom - top);
    if (host.pickAngle && std::abs(y - yOf(0.0)) < 1.0f)
        return 0.0;
    return fine || host.pickAngle ? juce::jlimit(lowest(), 1.0, v) : notched(v);
}

juce::Rectangle<float> StepLane::barOf(int step, double value) const
{
    const float x0 = host.beatToX(host.stepBeats() * step) + 1.0f, x1 = host.beatToX(host.stepBeats() * (step + 1)) - 1.0f;
    const float y = yOf(value), base = yOf(0.0);
    return {x0, std::min(y, base), std::max(1.0f, x1 - x0), std::max(1.0f, std::abs(base - y))};
}

void StepLane::draw(int step, double value)
{
    if (step < 0 || step >= host.maxSteps())
        return;
    // from the last step drawn to this one, every step between gets its share (a fast drag leaves no hole)
    const int from = lastStep < 0 ? step : lastStep;
    const double v0 = lastStep < 0 ? value : lastValue;
    host.edit(
        [=](std::vector<double> &lane)
        {
            const int a = std::min(from, step), b = std::max(from, step);
            for (int s = a; s <= b && s < (int)lane.size(); ++s)
            {
                const double u = b == a ? 1.0 : (double)(s - from) / (double)(step - from);
                lane[(size_t)s] = v0 + u * (value - v0);
            }
        },
        std::max(from, step) + 1, !changed);
    changed = true;
    lastStep = step;
    lastValue = value;
}

void StepLane::lasso(juce::Point<float> to)
{
    lassoTo = to;
    const auto r = juce::Rectangle<float>(downAt, to);
    const auto &lane = host.values();
    selected = before;
    const int last = std::min({stepAt(r.getRight()), (int)lane.size() - 1, host.maxSteps() - 1});
    for (int s = std::max(0, stepAt(r.getX())); s <= last; ++s)
        if (barOf(s, lane[(size_t)s]).expanded(0.0f, BAR_REACH).intersects(r))
            selected.add(s);
}

void StepLane::move(int steps, int notches)
{
    if (before.empty())
        return;
    // the selection stays on the lane
    steps = juce::jlimit(-before.first(), host.maxSteps() - 1 - before.last(), steps);
    const double shift = notches * notchSize();
    touchedFrom = std::min({touchedFrom, before.first(), before.first() + steps});
    touchedTo = std::max({touchedTo, before.last() + 1, before.last() + steps + 1});
    // from the lane as it was: the bars leave their steps (neutral there), and land `steps` further, `notches` higher
    std::vector<std::pair<int, double>> writes;
    std::vector<double> lane(base.begin() + std::min((size_t)touchedFrom, base.size()),
                             base.begin() + std::min((size_t)touchedTo, base.size()));
    lane.resize((size_t)(touchedTo - touchedFrom), neutral());
    for (int s : before.all())
        lane[(size_t)(s - touchedFrom)] = neutral();
    for (int s : before.all())
    {
        const double v = s < (int)base.size() ? base[(size_t)s] : neutral();
        lane[(size_t)(s + steps - touchedFrom)] = notches == 0 ? v : notched(v + shift);
    }
    for (size_t k = 0; k < lane.size(); ++k)
        writes.emplace_back(touchedFrom + (int)k, lane[k]);
    host.edit(
        [writes](std::vector<double> &l)
        {
            for (const auto &[s, v] : writes)
                if (s < (int)l.size())
                    l[(size_t)s] = v;
        },
        touchedTo, !changed);
    changed = true;
    selected = before;
    selected.shift(steps);
}

void StepLane::write(const std::vector<std::pair<int, double>> &steps)
{
    if (steps.empty())
        return;
    int upto = 0;
    for (const auto &w : steps)
        upto = std::max(upto, w.first + 1);
    host.edit(
        [steps](std::vector<double> &l)
        {
            for (const auto &[s, v] : steps)
                if (s >= 0 && s < (int)l.size())
                    l[(size_t)s] = v;
        },
        upto, true);
}

void StepLane::writeSelected(const std::function<double(int)> &value)
{
    std::vector<std::pair<int, double>> steps;
    for (int s : selected.all())
        steps.emplace_back(s, value(s));
    write(steps);
}

void StepLane::paste(const ui::StepClip &clip, int at)
{
    std::vector<std::pair<int, double>> steps;
    StepSelection pasted;
    for (size_t k = 0; k < clip.values.size(); ++k)
        if (clip.taken[k] && at + (int)k < host.maxSteps())
        {
            steps.emplace_back(at + (int)k, clip.values[k]);
            pasted.add(at + (int)k);
        }
    write(steps);
    selected = pasted;
    repaint();
}

void StepLane::paint(juce::Graphics &g)
{
    g.fillAll(PANEL);
    // the lane's name, lit while the mouse is over it: the lane it draws in
    g.setColour(isMouseOver(true) ? colour : TEXT);
    g.setFont(font(11.0f));
    g.drawText(name, 8, 0, gutter - 10, getHeight(), juce::Justification::centredLeft);
    if (host.generate)
    {
        g.setColour(colour);
        const float y = (float)getHeight() - 6;
        juce::Path curve;
        curve.startNewSubPath(8, y);
        curve.cubicTo(16, y, 14, y - 5, 23, y - 5);
        curve.lineTo(30, y - 5);
        g.strokePath(curve, juce::PathStrokeType(1.3f));
    }
    if (host.pickAngle)
    {
        g.setFont(font(10.0f));
        g.setColour(PICK_DOWN);
        g.drawText("Down", 0, 0, gutter - 3, getHeight() / 3, juce::Justification::centredRight);
        g.setColour(TEXT);
        g.drawText("Auto", 0, 0, gutter - 3, getHeight(), juce::Justification::centredRight);
        g.setColour(PICK_UP);
        g.drawText("Up", 0, getHeight() * 2 / 3, gutter - 3, getHeight() / 3, juce::Justification::centredRight);
    }
    // the line between this lane and the one above, across the whole width
    g.setColour(LANE_DIVIDER);
    g.drawHorizontalLine(0, 0.0f, (float)getWidth());
    g.reduceClipRegion(gutter, 1, getWidth() - gutter, getHeight() - 1);
    // the roll's grid: a line every step, the beats and the bars brighter
    TimeGrid::paint(g, host.beatToX, host.xToBeat, host.stepBeats(), host.beatsPerBar(), (float)gutter, (float)getWidth(), 0.0f,
                    (float)getHeight());
    // the middle line (or the floor), and a faint line every quarter of the lane
    g.setColour(GRID);
    for (double v : signedLane ? std::initializer_list<double>{-0.5, 0.0, 0.5} : std::initializer_list<double>{0.25, 0.5, 0.75})
        g.drawHorizontalLine((int)yOf(v), (float)gutter, (float)getWidth());
    const auto &lane = host.values();
    const int first = std::max(0, stepAt((float)gutter)), last = std::min((int)lane.size() - 1, stepAt((float)getWidth()));
    for (int s = first; s <= last; ++s)
    {
        const auto bar = barOf(s, lane[(size_t)s]);
        const bool isSelected = selected.contains(s);
        if (isSelected)
        {
            g.setColour(colour.withAlpha(0.12f));
            g.fillRect(bar.getX() - 1.0f, 0.0f, bar.getWidth() + 2.0f, (float)getHeight());
        }
        if (host.pickAngle && host.picked && !host.picked(s))
        {
            g.setColour(TEXT.withAlpha(0.35f));
            g.drawHorizontalLine(getHeight() / 2, bar.getX(), bar.getRight());
            continue;
        }
        auto ink = host.pickAngle && lane[(size_t)s] < 0.0 ? PICK_UP : colour;
        g.setColour(isSelected ? ink.brighter(0.4f) : ink.withAlpha(0.85f));
        g.fillRect(bar);
    }
    if (host.pickAngle && host.picked)
        for (int s = first; s <= last;)
        {
            if (host.picked(s)) { ++s; continue; }
            const int start = s++;
            while (s <= last && !host.picked(s)) ++s;
            const int x = std::max(gutter, juce::roundToInt(host.beatToX(start * host.stepBeats())));
            const int width = juce::roundToInt(host.beatToX(s * host.stepBeats())) - x;
            if (width < 46) continue;
            g.setColour(TEXT);
            g.drawText("Fingers", x + 3, 1, width - 6, getHeight() / 2, juce::Justification::centredLeft);
        }
    if (host.zones)
        for (const auto &zone : host.zones())
        {
            if (zone.recipe.lane != host.laneIndex)
                continue;
            const int rate = host.storageRate();
            const auto x = host.beatToX((double)zone.first / rate);
            const auto end = host.beatToX((double)zone.end() / rate);
            if (end < gutter || x > getWidth())
                continue;
            g.setColour(colour.withAlpha(0.65f));
            g.fillRect(x + 1, 1.0f, std::max(1.0f, end - x - 3), 1.5f);
            g.fillRect(x + 1, 1.0f, 1.5f, 5.0f);
            for (size_t j = 0; j < zone.points.size(); ++j)
                if (zone.points[j].edit <= 1)
                {
                    g.setColour(BRIGHT);
                    g.fillRect(host.beatToX((zone.first + j + 0.5) / rate) - 1, 3.0f, 2.0f, 2.0f);
                }
        }
    if (host.pickAngle && lastStep >= first && lastStep <= last)
    {
        const auto text = lastValue == 0.0 ? juce::String("Auto")
            : juce::String(lastValue < 0 ? "Up " : "Down ") + juce::String(juce::roundToInt(host.pickAngle(lastValue))) + juce::String::charToString(0xb0);
        const auto x = (int)host.beatToX(lastStep * host.stepBeats());
        const auto box = juce::Rectangle<int>(std::min(x, getWidth() - gutter), lastValue < 0 ? 1 : getHeight() / 2, gutter, getHeight() / 2);
        g.setColour(BG);
        g.fillRect(box);
        g.setColour(BRIGHT);
        g.drawText(text, box, juce::Justification::centred);
    }
    // past the pattern's end: what would play there, still open to writing
    TimeGrid::paintPastEnd(g, host.beatToX(host.stepBeats() * host.patternSteps()), (float)getWidth(), 1.0f, (float)getHeight());
    if (gesture == Gesture::lasso && dragged)
        TimeGrid::paintLasso(g, juce::Rectangle<float>(downAt, lassoTo));
    // where Ctrl+V pastes in this lane: the step last clicked, while the lane has the keyboard
    if (hasKeyboardFocus(false))
        TimeGrid::paintPasteMarker(g, host.beatToX(host.stepBeats() * pasteAt), 1.0f, (float)getHeight());
}

void StepLane::showMenu(const juce::MouseEvent &e)
{
    juce::PopupMenu menu;
    enum { automatic = 1, allDown, allUp, inherit, pick, fingers, alternate };
    int initial = 0;
    int first = 0, end = host.patternSteps();
    if (host.setTechnique)
    {
        juce::String scope = "Pattern";
        if (selection(first, end) || (host.noteRange && host.noteRange(first, end)))
            scope = "Selection";
        else if (e.position.x >= gutter)
        {
            const int bar = juce::roundToInt(host.beatsPerBar() / host.stepBeats());
            const int index = juce::jlimit(0, host.maxSteps() - 1, stepAt(e.position.x)) / bar;
            first = index * bar;
            end = first + bar;
            scope = "Bar " + juce::String(index + 1);
        }
        menu.addSectionHeader("Attack / " + scope);
        int mode = host.technique(first);
        for (int i = first + 1; i < end && mode != 2; ++i)
            if (host.technique(i) != mode) mode = 2;
        initial = mode == 0 ? inherit : mode == 1 ? pick : mode == -1 ? fingers : 0;
        menu.addItem(inherit, "Guitar setting", true, initial == inherit);
        menu.addItem(pick, "Pick", true, initial == pick);
        menu.addItem(fingers, "Fingers", true, initial == fingers);
    }
    if (host.pickAngle && isEnabled())
    {
        menu.addSectionHeader(selected.empty() ? "Angle / Pattern" : "Angle / Selection");
        menu.addItem(automatic, "Arm (automatic)");
        menu.addItem(alternate, "Alternate");
        menu.addItem(allDown, "All down");
        menu.addItem(allUp, "All up");
    }
    host.popup(menu, juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea({e.getScreenX(), e.getScreenY(), 1, 1})
                        .withInitiallySelectedItem(initial),
        [safe = juce::Component::SafePointer<StepLane>(this), first, end](int id)
        {
            if (!safe || id == 0) return;
            if (id == inherit || id == pick || id == fingers)
            {
                safe->host.setTechnique(first, end, id == inherit ? 0 : id == pick ? 1 : -1);
                return;
            }
            if (!safe->isEnabled()) return;
            const auto &current = safe->host.values();
            int stroke = 0;
            auto value = [&](int step)
            {
                if (step < 0 || step >= (int)current.size()) return 0.0;
                if (safe->host.picked && !safe->host.picked(step))
                    return current[(size_t)step];
                if (id == alternate) return grmg::PickStroke::alternate(stroke++);
                return id == automatic ? 0.0 : grmg::PickStroke::directed(id == allUp);
            };
            if (!safe->selected.empty())
                safe->writeSelected(value);
            else
            {
                const int count = safe->host.patternSteps();
                safe->host.edit([&](auto &lane)
                {
                    for (int i = 0; i < std::min((int)lane.size(), count); ++i)
                        lane[(size_t)i] = value(i);
                }, count, true);
            }
        });
}

void StepLane::enablementChanged()
{
    setAlpha(isEnabled() ? 1.0f : ui::theme::Opacity{}.alpha04);
    if (!isEnabled())
    {
        pending = -1;
        gesture = Gesture::none;
        lastStep = -1;
        selected.clear();
    }
}

// Wait for JUCE's double-click interval only over editable regions. A drag starts
// immediately. Opening a region must not leave a stray pencil stroke in history.
void StepLane::flushClick(bool force)
{
    if (pending < 0 || (!force && juce::Time::getMillisecondCounterHiRes() < deadline))
        return;
    const int step = std::exchange(pending, -1);
    if (isEnabled())
    {
        draw(step, pendingValue);
        lastStep = -1;
        changed = false;
    }
}

void StepLane::mouseDown(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu() && (host.setTechnique || host.pickAngle))
    {
        flushClick(true);
        gesture = Gesture::none;
        showMenu(e);
        return;
    }
    if (!isEnabled())
        return;
    grabKeyboardFocus();
    const int tick = host.zones ? (int)std::floor(host.xToBeat(e.position.x) * host.storageRate()) : -1;
    const bool region = host.zones && e.position.x >= gutter &&
        std::any_of(host.zones().begin(), host.zones().end(), [&](const auto &z)
        { return z.recipe.lane == host.laneIndex && tick >= z.first && tick < z.end(); });
    if (region && e.getNumberOfClicks() == 2 && !e.mods.isCommandDown())
    {
        pending = -1;
        gesture = Gesture::none;
        host.reopen(tick);
        return;
    }
    flushClick(true);
    if (host.generate && e.position.x < gutter && !e.mods.isPopupMenu())
    {
        host.generate();
        return;
    }
    downStep = stepAt(e.position.x);
    if (host.pickAngle && e.position.x < gutter)
    {
        showMenu(e);
        return;
    }
    if (host.pickAngle && host.picked && !host.picked(downStep) && !e.mods.isCommandDown())
        return;
    downAt = lassoTo = e.position;
    pasteAt = juce::jlimit(0, host.maxSteps() - 1, downStep);
    changed = dragged = false;
    lastStep = -1;
    before = selected;
    if (e.mods.isCommandDown())
    {
        gesture = selected.contains(downStep) ? Gesture::move : Gesture::lasso;
        base = host.values();
        touchedFrom = before.empty() ? 0 : before.first();
        touchedTo = before.empty() ? 0 : before.last() + 1;
        repaint();
        return;
    }
    gesture = Gesture::draw;
    selected.clear();
    if (region && !e.mods.isShiftDown())
    {
        pending = downStep;
        pendingValue = valueAt(e.position.y, false);
        deadline = juce::Time::getMillisecondCounterHiRes() + juce::MouseEvent::getDoubleClickTimeout();
    }
    else
        draw(downStep, valueAt(e.position.y, e.mods.isShiftDown()));
    repaint(); // the paste marker moves
}

void StepLane::mouseDrag(const juce::MouseEvent &e)
{
    dragged |= e.position.getDistanceFrom(downAt) >= DRAG_PIXELS;
    switch (gesture)
    {
    case Gesture::draw:
        if (!dragged) return;
        flushClick(true);
        draw(stepAt(e.position.x), valueAt(e.position.y, e.mods.isShiftDown()));
        break;
    case Gesture::lasso:
        if (!dragged)
            return;
        if (!e.mods.isShiftDown())
            before.clear(); // Ctrl alone: a new selection; Ctrl+Shift: added to it
        lasso(e.position);
        break;
    case Gesture::move:
        if (!dragged)
            return;
        move(stepAt(e.position.x) - downStep,
             (int)std::round((valueAt(e.position.y, true) - valueAt(downAt.y, true)) / notchSize()));
        break;
    case Gesture::none:
        return;
    }
    repaint();
}

void StepLane::mouseUp(const juce::MouseEvent &)
{
    if (!dragged && gesture == Gesture::lasso && downStep >= 0 && downStep < host.maxSteps())
        selected.add(downStep); // Ctrl+click: one bar more
    else if (!dragged && gesture == Gesture::move)
        selected.remove(downStep); // Ctrl+click on a selected bar: one bar less
    gesture = Gesture::none;
    changed = dragged = false;
    lastStep = -1;
    repaint();
}

bool StepLane::keyPressed(const juce::KeyPress &key)
{
    if (!isEnabled())
        return false;
    flushClick(true);
    const auto mods = key.getModifiers();
    const bool ctrl = mods.isCommandDown();
    const int code = key.getKeyCode();
    auto is = [&](char c)
    { return code == c || code == c + ('a' - 'A'); };
    if (ctrl && is('Z'))
    {
        mods.isShiftDown() ? host.redo() : host.undo();
        return true;
    }
    if (ctrl && is('Y'))
    {
        host.redo();
        return true;
    }
    if (ctrl && is('A'))
    {
        selected.setRange(0, host.patternSteps());
        repaint();
        return true;
    }
    if (code == juce::KeyPress::escapeKey)
    {
        selected.clear();
        repaint();
        return true;
    }
    if (ctrl && is('V'))
    {
        paste(clipboard(signedLane), pasteAt);
        return true;
    }
    if (selected.empty())
        return false;
    if (ctrl && (is('C') || is('X')))
    {
        clipboard(signedLane) = selected.take(host.values());
        if (is('X'))
            writeSelected([this](int) { return neutral(); });
        return true;
    }
    if (ctrl && is('D'))
    {
        paste(selected.take(host.values()), selected.last() + 1);
        return true;
    }
    if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey)
    {
        writeSelected([this](int) { return neutral(); });
        return true;
    }
    return false;
}
