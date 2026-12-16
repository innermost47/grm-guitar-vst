// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#include "GesturePanel.h"
#include "PresetLibrary.h"

using namespace grmg;

namespace
{
    constexpr const char *names[] = {"Start", "End", "Curve", "Amount", "Variation", "Smoothness", "Link"};
    const juce::Colour colours[] = {ui::FEEL_FORCE, ui::FEEL_TIMING, ui::FEEL_PALM, ui::PICK_DOWN};
}

GesturePanel::GesturePanel(GRMGuitarProcessor &p, RollView &r, int target, const juce::File &library)
    : processor(p), roll(r), lane(target), track(p.getSelectedGuitar()), pattern(p.getEditingPattern()),
      version(p.getSongVersion()), rate(r.gridRate()), original(r.getSong()), storage(library == juce::File{} ? PresetLibrary::defaultFolder().getSiblingFile("Feel") : library)
{
    // Let clicks on the plot or empty space move keyboard focus out of the name field.
    setWantsKeyboardFocus(true);
    if (lane < 0)
        for (auto *label : GESTURE_PROFILES)
            shape.addItem(label, shape.getNumItems() + 1);
    else
        for (auto *label : GESTURE_SHAPES[lane])
            shape.addItem(label, shape.getNumItems() + 1);
    const auto *zone = original.zones.find(lane, roll.openedStep);
    bool selected = roll.feelSelection(selectionStart, selectionEnd, lane);
    juce::String label = "Selection";
    if (zone && roll.openedStep >= 0)
    {
        const int stride = original.feel_rate / zone->rate;
        rate = zone->first % stride || zone->end() % stride ? original.feel_rate : zone->rate;
        selectionStart = zone->first * rate / original.feel_rate;
        selectionEnd = zone->end() * rate / original.feel_rate;
        label = "Curve region";
        selected = true;
    }
    else if (!selected && roll.noteSteps(selectionStart, selectionEnd))
    {
        label = "Selected notes / strums";
        selected = true;
    }
    if (selected && roll.openedStep < 0)
        zone = original.zones.find(lane, selectionStart * original.feel_rate / rate);
    range.addItemList({label, "Current bar", "2 bars", "4 bars", "8 bars", "Pattern"}, 1);
    range.setItemEnabled(1, selected);
    mode.addItemList({"Replace", "Blend 50%", "Add"}, 1);
    source.addItem(lane < 0 ? "Profile links" : "Independent", 1);
    for (int k = 0; k < FEEL_LANES; ++k)
        if (k != lane && (k != PICK_LANE || original.has_pick(p.readSettings().pick)))
            source.addItem(juce::String("Follow ") + GESTURE_LANES[k], k + 2);
    source.setEnabled(lane >= 0);
    source.setTooltip("Follow a source continuously. Bake freezes the displayed values on Apply.");
    mode.setTooltip("Replace the range, blend with the current values, or add to them");
    range.setTooltip("Choose the selected steps, bars from the current bar, or the whole pattern");
    next.setTooltip("Advance the continuous gesture by one bar");
    preview.setTooltip("Listen without changing the saved pattern. In a plug-in, start the host transport.");
    save.setTooltip("Save the generator settings as a reusable curve");
    for (auto *box : {&shape, &source, &mode, &range})
    {
        addAndMakeVisible(box);
        box->setSelectedId(1, juce::dontSendNotification);
        box->onChange = [this] { changed(); };
    }
    range.setSelectedId(selected ? 1 : 6, juce::dontSendNotification);
    const double defaults[] = {10, 90, 0, 100, 22, 50, -75};
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto &slider = knobs[i];
        slider.setName(names[i]);
        slider.setRange(i == 2 || i == 6 ? -100 : 0, 100, 0.1);
        slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 53, 22);
        slider.setTextValueSuffix("%");
        slider.setValue(defaults[i], juce::dontSendNotification);
        slider.setDoubleClickReturnValue(true, defaults[i]);
        slider.onValueChange = [this] { changed(); };
        addAndMakeVisible(slider);
    }
    knobs[6].setTooltip("Negative follows the inverse curve. Positive follows the source.");
    knobs[4].setTooltip("Continuous movement along the phrase and through repeated passes");
    addAndMakeVisible(saved);
    saved.setTextWhenNothingSelected("Saved curves");
    saved.onChange = [this] { loadShape(); };
    refreshFiles();
    addAndMakeVisible(name);
    name.setTextToShowWhenEmpty("Curve name", ui::TEXT);
    name.setInputRestrictions(42);
    for (auto *button : {&save, &preview, &next})
        addAndMakeVisible(button);
    addAndMakeVisible(reset);
    addAndMakeVisible(bake);
    reset.onClick = [this] { update(); };
    bake.onClick = [this] { update(); };
    bake.setTooltip("Freeze the displayed steps and detach the selected region from its generator on Apply");
    addAndMakeVisible(status);
    status.setFont(ui::font(12));
    save.onClick = [this] { saveShape(); };
    preview.onClick = [this]
    {
        if (listening)
            stop();
        else if (current())
        {
            listening = true;
            update();
            started = processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone && !processor.isInternalPlaying();
            if (started)
                processor.setInternalPlaying(true);
        }
        preview.setButtonText(listening ? "End preview" : "Preview");
    };
    next.onClick = [this] { phase += original.beats_per_bar; changed(); };
    if (zone)
    {
        recall(lane < 0 ? zone->group : zone->recipe);
        recalled = true;
    }
    update();
}

void GesturePanel::recall(const models::Gesture &g)
{
    shape.setSelectedId(1 + (lane < 0 ? g.profile : g.shape), juce::dontSendNotification);
    mode.setSelectedId(g.mode + 1, juce::dontSendNotification);
    if (source.indexOfItemId(g.source + 2) >= 0)
        source.setSelectedId(g.source + 2, juce::dontSendNotification);
    phase = g.phase;
    const double values[] = {g.start, g.end, g.bend, g.amount, g.variation, g.smooth, g.link};
    for (size_t i = 0; i < knobs.size(); ++i)
        knobs[i].setValue(values[i] * 100, juce::dontSendNotification);
}

bool GesturePanel::current() const
{
    return processor.getSelectedGuitar() == track && processor.getEditingPattern() == pattern &&
           processor.getSongVersion() == version;
}

void GesturePanel::update()
{
    const int bar = original.beats_per_bar * rate;
    const int length = original.bars * bar;
    const int region = std::clamp(range.getSelectedId(), 1, 6);
    first = region == 1 ? selectionStart : region == 6 ? 0 : std::clamp(roll.currentBar, 0, original.bars - 1) * bar;
    count = region == 1 ? selectionEnd - first : region == 6 ? length : std::min(length - first, bar << (region - 2));
    models::Gesture g;
    g.lane = lane;
    g.shape = shape.getSelectedId() - 1;
    g.profile = lane < 0 ? g.shape : -1;
    g.source = source.getSelectedId() - 2;
    g.mode = mode.getSelectedId() - 1;
    g.phase = phase;
    auto value = [this](size_t k) { return knobs[k].getValue() / 100.0; };
    g.start = value(0);
    g.end = value(1);
    g.bend = value(2);
    g.amount = value(3);
    g.variation = value(4);
    g.smooth = value(5);
    g.link = value(6);
    const bool ramp = (lane == 0 && g.shape <= 2) || (lane == 1 && g.shape >= 10) ||
                      (lane == 2 && (g.shape <= 2 || g.shape == 9)) || (lane == 3 && (g.shape == 7 || g.shape == 8));
    knobs[0].setEnabled(ramp);
    knobs[1].setEnabled(ramp);
    knobs[2].setEnabled(ramp || (lane == 0 && g.shape == 8) || (lane == 1 && (g.shape == 5 || g.shape == 6 || g.shape == 9)) ||
                        (lane == 3 && g.shape == 10));
    knobs[6].setEnabled(g.source >= 0);
    result = original;
    result.tempo = processor.getTempo();
    valid = recalled || GestureGenerator::apply(result, rate, first, count, g, original.has_pick(processor.readSettings().pick), reset.getToggleState());
    if (valid && (bake.getToggleState() || (recalled && reset.getToggleState())))
    {
        const int stride = FeelGenerator::refine(result, rate);
        const int from = first * stride, to = (first + count) * stride;
        if (reset.getToggleState())
            result.zones.resetEdits(result.feel, lane, from, to);
        if (bake.getToggleState())
            result.zones.remove(lane, from, to);
    }
    if (validity) validity(valid);
    preview.setEnabled(valid);
    if (!valid)
    {
        stop();
        preview.setButtonText("Preview");
        status.setText("Circular link — change Source", juce::dontSendNotification);
        repaint();
        return;
    }
    result.tempo = original.tempo;
    if (listening && current())
        processor.previewGesture(track, pattern, &result);
    status.setText(juce::String(count) + " steps   /   " + (rate == 3 || rate == 6 ?
        "1/" + juce::String(rate * 8 / 3) + " triplet" : "1/" + juce::String(rate * 4)) +
        (listening ? "   /   Preview" : ""), juce::dontSendNotification);
    repaint();
}

void GesturePanel::stop()
{
    if (listening)
        processor.previewGesture(track, pattern, nullptr);
    if (started)
        processor.setInternalPlaying(false);
    started = listening = false;
}

void GesturePanel::apply()
{
    stop();
    if (valid && current() && result.to_text() != original.to_text())
        roll.edit([this](Song &s) { s = result; }, false);
}

juce::File GesturePanel::folder() const
{
    return storage.getChildFile(lane < 0 ? "Performance" : GESTURE_LANES[lane]);
}

void GesturePanel::refreshFiles()
{
    files = folder().findChildFiles(juce::File::findFiles, false, "*.grmfeel");
    files.sort();
    saved.clear(juce::dontSendNotification);
    for (const auto &file : files)
        saved.addItem(file.getFileNameWithoutExtension(), saved.getNumItems() + 1);
}

void GesturePanel::saveShape()
{
    const auto title = juce::File::createLegalFileName(name.getText().trim());
    if (title.isEmpty())
    {
        status.setText("Enter a curve name", juce::dontSendNotification);
        return;
    }
    juce::XmlElement xml("Gesture");
    xml.setAttribute("shape", shape.getSelectedId());
    xml.setAttribute("source", source.getSelectedId());
    xml.setAttribute("mode", mode.getSelectedId());
    xml.setAttribute("phase", phase);
    for (auto &slider : knobs)
        xml.setAttribute(slider.getName(), slider.getValue());
    const auto file = folder().getNonexistentChildFile(title, ".grmfeel", true);
    if (folder().createDirectory().failed() || !xml.writeTo(file))
    {
        status.setText("Could not save curve", juce::dontSendNotification);
        return;
    }
    refreshFiles();
    saved.setSelectedItemIndex(files.indexOf(file), juce::dontSendNotification);
    status.setText("Curve saved", juce::dontSendNotification);
}

void GesturePanel::loadShape()
{
    const int index = saved.getSelectedItemIndex();
    if (index < 0 || index >= files.size())
        return;
    const auto xml = juce::XmlDocument::parse(files[index]);
    if (!xml || !xml->hasTagName("Gesture"))
        return;
    auto select = [&](juce::ComboBox &box, const char *key)
    {
        const int id = xml->getIntAttribute(key, 1);
        box.setSelectedId(box.indexOfItemId(id) < 0 ? 1 : id, juce::dontSendNotification);
    };
    select(shape, "shape");
    select(source, "source");
    select(mode, "mode");
    phase = xml->getDoubleAttribute("phase");
    if (!std::isfinite(phase))
        phase = 0;
    for (auto &slider : knobs)
        slider.setValue(xml->getDoubleAttribute(slider.getName()), juce::dontSendNotification);
    name.setText(saved.getText(), false);
    changed();
}

void GesturePanel::resized()
{
    auto area = getLocalBounds();
    auto row = [&] { return area.removeFromTop(36).reduced(0, 4); };
    auto top = row();
    shape.setBounds(top.removeFromLeft(246));
    range.setBounds(top.removeFromRight(150));
    mode.setBounds(top.reduced(8, 0));
    plot = area.removeFromTop(112).reduced(0, 6);
    for (int i = 0; i < 4; ++i)
    {
        auto line = row();
        auto left = line.removeFromLeft(line.getWidth() / 2);
        knobs[(size_t)i].setBounds(left.withTrimmedLeft(62).withTrimmedRight(10));
        if (i < 3)
            knobs[(size_t)i + 4].setBounds(line.withTrimmedLeft(90));
        else
            source.setBounds(line.withTrimmedLeft(90));
    }
    auto library = row();
    saved.setBounds(library.removeFromLeft(222));
    save.setBounds(library.removeFromRight(84));
    name.setBounds(library.reduced(8, 0));
    auto options = area.removeFromBottom(30);
    reset.setBounds(options.removeFromLeft(175));
    bake.setBounds(options.removeFromLeft(86));
    auto bottom = options;
    preview.setBounds(bottom.removeFromRight(120));
    next.setBounds(bottom.removeFromRight(132).reduced(8, 0));
    status.setBounds(area.removeFromBottom(24));
}

void GesturePanel::paint(juce::Graphics &g)
{
    g.setFont(ui::font(12));
    auto caption = [&](juce::Component &control, const char *label, int width)
    {
        g.setColour(control.isEnabled() ? ui::BRIGHT : ui::TEXT.withAlpha(0.55f));
        g.drawText(label, control.getX() - width, control.getY(), width, control.getHeight(), juce::Justification::centredLeft);
    };
    for (size_t i = 0; i < knobs.size(); ++i)
        caption(knobs[i], names[i], i < 4 ? 62 : 82);
    caption(source, "Source", 82);
    g.setColour(ui::TEXT);
    const juce::String hint = !valid ? "This source already follows the destination in this range." :
        bake.getToggleState() ? "Bake will keep these values and remove the generator from this range." :
        source.getSelectedId() > 1 ? "Linked   /   Source edits update this curve. Negative Link inverts the source." :
        recalled ? "Current curve   /   Pencil edits stay in place when the curve changes." :
        lane < 0 ? "Profiles shape the active lanes together. Apply keeps pencil edits." :
        "Choose a source to link curves. Apply keeps pencil edits.";
    g.drawText(hint, 0, save.getBottom() + 2, getWidth(), 20, juce::Justification::centredLeft);
    g.setColour(ui::BG);
    g.fillRoundedRectangle(plot.toFloat(), 4);
    if (count < 1 || !valid)
        return;
    for (int k = 0; k < FEEL_LANES; ++k)
    {
        if (lane >= 0 && k != lane)
            continue;
        auto a = plot.toFloat();
        if (lane < 0)
        {
            a.setHeight(a.getHeight() / FEEL_LANES);
            a.translate(0, k * a.getHeight());
        }
        a = a.reduced(6, 2);
        g.setColour(colours[k]);
        g.drawText(GESTURE_LANES[k], a.removeFromLeft(50), juce::Justification::centredLeft);
        const auto &v = FeelGenerator::lane(result.feel, k);
        const float base = k == 2 ? a.getBottom() : a.getCentreY();
        const float dy = base - a.getY();
        g.setColour(ui::GRID_BEAT);
        g.drawHorizontalLine((int)base, a.getX(), a.getRight());
        const float dx = a.getWidth() / count;
        for (int i = 0; i < count; ++i)
        {
            const size_t j = (size_t)(first + i) * result.feel_rate / rate;
            if (j >= v.size())
                break;
            const float y = base - (float)v[j] * dy;
            g.setColour(k == PICK_LANE && v[j] < 0 ? ui::PICK_UP : colours[k]);
            g.fillRect(a.getX() + i * dx, std::min(base, y), std::max(1.0f, dx - 1), std::max(1.0f, std::abs(y - base)));
        }
    }
}
