// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// The icons of the interface: every icon has its file, the file is embedded and holds a shape that fits its
// canvas, drawing it puts ink on the canvas, and every icon button of the editor tells what it does (tooltip)
// at the size of the design system.
#include <array>
#include <cstdio>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../plugin/PluginProcessor.h"
#include "../plugin/PluginEditor.h"
#include "../plugin/style/IconLibrary.h"
#include "../plugin/views/MixerView.h"
#include "../plugin/widgets/StepLane.h"

using ui::IconId;

static int failures = 0;

static void check(bool ok, const juce::String &what)
{
    if (!ok)
    {
        ++failures;
        std::printf("FAIL  %s\n", what.toRawUTF8());
    }
}

static void everyIconHasOneFile()
{
    std::array<int, ui::ICON_COUNT> seen{};
    for (const auto &entry : ui::ICON_FILES)
        ++seen[static_cast<std::size_t>(entry.id)];
    for (std::size_t k = 0; k < seen.size(); ++k)
        check(seen[k] == 1, "icon " + juce::String((int)k) + " is listed " + juce::String(seen[k]) + " times in ICON_FILES");
}

static void everyIconLoadsAndDraws()
{
    const auto &library = IconLibrary::getInstance();
    for (const auto &entry : ui::ICON_FILES)
    {
        const juce::String name(entry.file);
        check(library.isLoaded(entry.id), name + " is missing from the binary data or holds no shape");

        juce::Image image(juce::Image::ARGB, 32, 32, true);
        {
            juce::Graphics g(image);
            library.draw(g, entry.id, {0.0f, 0.0f, 32.0f, 32.0f}, juce::Colours::white);
        }
        int inked = 0;
        for (int y = 0; y < image.getHeight(); ++y)
            for (int x = 0; x < image.getWidth(); ++x)
                inked += image.getPixelAt(x, y).getAlpha() > 0 ? 1 : 0;
        check(inked > 8, name + " draws nothing");
        check(inked < 32 * 32, name + " fills its whole square (canvas not read)");
    }
}

static void collectIconButtons(juce::Component &parent, std::vector<IconButton *> &found)
{
    for (auto *child : parent.getChildren())
    {
        if (auto *button = dynamic_cast<IconButton *>(child))
            found.push_back(button);
        collectIconButtons(*child, found);
    }
}

// every icon button inside `root` tells what it does and, once laid out, has the size of the design system. The mute
// and solo of a mixer strip are as wide as an icon button but lower (Anthony, 09/12/2026: on purpose, the strip is
// narrower).
static void checkIconButtons(juce::Component &root, std::size_t expected, const juce::String &where)
{
    std::vector<IconButton *> buttons;
    collectIconButtons(root, buttons);
    check(buttons.size() == expected,
          where + ": " + juce::String((int)buttons.size()) + " icon buttons, " + juce::String((int)expected) + " expected");

    const auto &dimensions = ui::theme::AppTheme::fromScale(1.0f).dimensions;
    const int size = dimensions.iconButton;
    for (auto *button : buttons)
    {
        check(button->getTooltip().isNotEmpty(), where + ": an icon button has no tooltip");
        const bool inMixer = button->findParentComponentOfClass<MixerView>() != nullptr || dynamic_cast<MixerView *>(&root) != nullptr;
        if (auto *tabs = button->findParentComponentOfClass<SideTabs>())
        {
            check(button->getHeight() == dimensions.sideTabHeight && button->getWidth() > button->getHeight(),
                  "settings tabs are low and wide");
            check(button->getShownIcon() != IconId::play, "playback has its own icon");
            check(tabs->getNumTabs() == 8, "eight settings tabs");
            continue;
        }
        const int height = inMixer ? dimensions.mixerToggleHeight : size;
        if (button->isVisible() && button->getWidth() > 0)
            check(button->getWidth() == size && button->getHeight() == height,
                  where + ": \"" + button->getTooltip() + "\" is " + juce::String(button->getWidth()) + "x" +
                      juce::String(button->getHeight()));
    }
}

static void interfaceIconButtonsAreDescribedAndSquare()
{
    std::unique_ptr<juce::AudioProcessor> plugin(createPluginFilter());
    plugin->setPlayConfigDetails(0, 2, 48000.0, 512);
    plugin->prepareToPlay(48000.0, 512);
    auto &processor = dynamic_cast<GRMGuitarProcessor &>(*plugin);
    check(processor.getGuitarCount() == 1, "an empty session opens with one guitar");
    processor.loadIntro();
    {
        // Include hidden transport actions, the eight settings tabs and the audition toggle.
        std::unique_ptr<juce::AudioProcessorEditor> editor(plugin->createEditorIfNeeded());
        check(!editor->keyPressed(juce::KeyPress(juce::KeyPress::spaceKey)) && !processor.isInternalPlaying(),
              "host keeps Space");
        const auto theme = ui::theme::AppTheme::fromScale(1.0f);
        editor->setSize(theme.dimensions.editorMinWidth, theme.dimensions.editorMinHeight);
        checkIconButtons(*editor, 47, "editor");
        std::vector<IconButton *> buttons;
        collectIconButtons(*editor, buttons);
        auto bounds = [&](IconId id)
        {
            for (auto *button : buttons)
                if (button->getShownIcon() == id)
                    return button->getBounds();
            return juce::Rectangle<int>();
        };
        auto aligned = [&](IconId a, IconId b)
        {
            auto upper = bounds(a), lower = bounds(b);
            check(!upper.isEmpty() && upper.getX() == lower.getX() && upper.getBottom() < lower.getY(),
                  "toolbar actions share a grid column");
        };
        aligned(IconId::stepsClone, IconId::eraser);
        aligned(IconId::stepsVary, IconId::musicNotes);
        aligned(IconId::stepsGesture, IconId::ghost);
        check(bounds(IconId::tabStrings).getX() == 0 &&
              bounds(IconId::tabPlayback).getRight() == theme.dimensions.editorWidth * theme.dimensions.sidebarPercent / 100 - 1 - 2 * theme.spacing.lg,
              "tabs span the sidebar");

        for (auto *button : buttons)
            if (button->getShownIcon() == IconId::arrowClockwise || button->getShownIcon() == IconId::arrowCounterClockwise)
                check(button->findParentComponentOfClass<TransportBar>() != nullptr, "history buttons belong to the transport");
        editor->setSize(theme.dimensions.editorWidth * 2, theme.dimensions.editorHeight * 2);
        checkIconButtons(*editor, 47, "scaled editor");
        aligned(IconId::stepsGesture, IconId::ghost);

        // mute and solo on each guitar's strip
        MixerView mixer(processor);
        mixer.setSize(400, 300);
        checkIconButtons(mixer, 2 * (std::size_t)processor.getGuitarCount(), "mixer");

        mixer.setSize(400, 180);
        for (auto *child : mixer.getChildren())
            if (auto *slider = dynamic_cast<juce::Slider *>(child); slider && slider->isRotary())
                check(slider->getHeight() >= theme.dimensions.mixerChannelKnob,
                      "compact mixer knob height: " + juce::String(slider->getHeight()));

        // the mixer follows the guitars (Anthony, 25/11/2026: a guitar added, the mixer kept its size): as wide as its
        // strips, in the container that scrolls through them
        const int strip = theme.dimensions.mixerStripWidth;
        processor.addGuitar();
        processor.addGuitar();
        mixer.refresh();
        check(mixer.getWidth() == 4 * strip, "mixer: four guitars, four strips wide");
        processor.removeGuitar(0);
        mixer.refresh();
        check(mixer.getWidth() == 3 * strip, "mixer: a guitar removed, a strip narrower");
    }
    plugin->releaseResources();
    plugin.reset();
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    plugin.reset(createPluginFilter());
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    auto &standalone = dynamic_cast<GRMGuitarProcessor &>(*plugin);
    std::unique_ptr<juce::AudioProcessorEditor> window(plugin->createEditorIfNeeded());
    const juce::KeyPress space(juce::KeyPress::spaceKey);
    check(window->keyPressed(space) && standalone.isInternalPlaying(), "Space starts standalone outside the roll");
    check(window->keyPressed(space) && !standalone.isInternalPlaying(), "Space stops standalone");
    auto &view = dynamic_cast<GRMGuitarEditor &>(*window);
    auto chooseSong = [&](const juce::String &title, const juce::String &answer, bool demosOnly = false)
    {
        const auto menu = view.songMenu(demosOnly);
        for (juce::PopupMenu::MenuItemIterator it(menu); it.next();)
        {
            auto &item = it.getItem();
            if (!item.text.startsWith(title) || !item.action)
                continue;
            const auto before = standalone.captureStructure();
            item.action();
            check(standalone.captureStructure() == before, "the song waits for confirmation");
            for (auto *root : view.getChildren())
                for (auto *child : root->getChildren())
                    if (auto *modal = dynamic_cast<Modal *>(child); modal && modal->isVisible())
                        for (auto *control : modal->getChildren())
                            if (auto *button = dynamic_cast<juce::TextButton *>(control); button && button->getButtonText() == answer)
                            {
                                button->onClick();
                                return true;
                            }
        }
        return false;
    };
    check(chooseSong("Patio de luz", "Load demo", true) && standalone.getGuitarCount() == 2, "welcome demo menu loads the duo");
    const auto demo = standalone.captureStructure();
    check(chooseSong("Reset All Patterns", "Cancel") && standalone.captureStructure() == demo &&
          standalone.params.getRawParameterValue("tempo")->load() == grmg::INTRO_TEMPO, "cancel leaves the demo intact");
    check(chooseSong("Reset All Patterns", "Reset") && standalone.getGuitarCount() == 2 &&
          standalone.getSong().notes.empty() && standalone.getSong().beats_per_bar == 4 &&
          standalone.params.getRawParameterValue("tempo")->load() == grmg::NEW_SONG_TEMPO, "reset keeps both guitars and restores tempo");
    check(chooseSong("New Song", "New Song") && standalone.getGuitarCount() == 1, "new song restores one guitar");
}

// a Feel lane shows the roll's grid (Anthony, 25/11/2026: no step, beat or bar lines under the roll) and a line
// between it and the lane above (which lane the mouse is in)
static void feelLanesShowTheGrid()
{
    const int gutter = 60, perBeat = 40;
    const std::vector<double> steps(64, 0.0);
    StepLane::Host host;
    host.values = [&]() -> const std::vector<double> & { return steps; };
    host.beatToX = [=](double b) { return (float)(gutter + b * perBeat); };
    host.xToBeat = [=](float x) { return (double)(x - gutter) / perBeat; };
    host.beatsPerBar = [] { return 4; };
    host.edit = [](const std::function<void(std::vector<double> &)> &, int, bool) {};
    host.maxSteps = [] { return 1024; };
    host.patternSteps = [] { return 1024; }; // no veil over the grid measured
    host.undo = host.redo = [] {};
    StepLane lane("Palm", ui::FEEL_PALM, false, gutter, host);
    lane.setSize(gutter + 8 * perBeat, 40);
    const auto image = lane.createComponentSnapshot(lane.getLocalBounds(), false);

    const int y = 16; // clear of the lane's horizontal lines and of its steps
    auto at = [&](double beat) { return image.getPixelAt((int)host.beatToX(beat), y).getBrightness(); };
    const float bar = at(4.0), beat = at(5.0), step = at(5.25), none = at(5.125);
    check(bar > beat && beat > step && step > none,
          "feel lane: the bar, beat and step lines (" + juce::String(bar) + ", " + juce::String(beat) + ", " +
              juce::String(step) + " over " + juce::String(none) + ")");
    check(image.getPixelAt(gutter / 2, 0).getBrightness() > image.getPixelAt(gutter / 2, 2).getBrightness(),
          "feel lane: a line between it and the lane above, across the name too");
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    everyIconHasOneFile();
    everyIconLoadsAndDraws();
    interfaceIconButtonsAreDescribedAndSquare();
    feelLanesShowTheGrid();
    if (failures == 0)
        std::printf("icons: all checks passed\n");
    return failures == 0 ? 0 : 1;
}
