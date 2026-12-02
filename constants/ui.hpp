// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#pragma once
#include <array>
#include <JuceHeader.h>
#include "theme.hpp"
#include "fonts.hpp"
#include "sizes.hpp"
#include "../models/ui.hpp"

namespace ui
{
    // Phosphor icons (fill style, MIT license) and the glyphs drawn for GRM Guitar (strum, arpeggio, the Feel steps', the loop and the full screen)
    inline constexpr std::array<IconFile, ICON_COUNT> ICON_FILES = {{
        {IconId::play, "play.svg"},
        {IconId::stop, "stop.svg"},
        {IconId::arrowsClockwise, "arrows-clockwise.svg"},
        {IconId::exportFile, "export.svg"},
        {IconId::strum, "strum.svg"},
        {IconId::arpeggio, "arpeggio.svg"},
        {IconId::eraser, "eraser.svg"},
        {IconId::arrowCounterClockwise, "arrow-counter-clockwise.svg"},
        {IconId::arrowClockwise, "arrow-clockwise.svg"},
        {IconId::musicNotes, "music-notes.svg"},
        {IconId::filePlus, "file-plus.svg"},
        {IconId::copySimple, "copy-simple.svg"},
        {IconId::copy, "copy.svg"},
        {IconId::clipboard, "clipboard.svg"},
        {IconId::trash, "trash.svg"},
        {IconId::plus, "plus.svg"},
        {IconId::minus, "minus.svg"},
        {IconId::ghost, "ghost.svg"},
        {IconId::crosshair, "crosshair.svg"},
        {IconId::speakerSlash, "speaker-slash.svg"},
        {IconId::headphones, "headphones.svg"},
        {IconId::caretUp, "caret-up.svg"},
        {IconId::caretDown, "caret-down.svg"},
        {IconId::caretLeft, "caret-left.svg"},
        {IconId::caretRight, "caret-right.svg"},
        {IconId::floppyDisk, "floppy-disk.svg"},
        {IconId::stepsClone, "steps-clone.svg"},
        {IconId::stepsVary, "steps-vary.svg"},
        {IconId::stepsDice, "steps-dice.svg"},
        {IconId::loop, "loop.svg"},
        {IconId::cornersOut, "corners-out.svg"},
    }};

    // ---- the plugin on the net: its releases, the GRM it shows off
    inline constexpr const char *RELEASES_API = "https://api.github.com/repos/innermost47/grm-guitar-vst/releases/latest";
    inline constexpr const char *RELEASES_PAGE = "https://github.com/innermost47/grm-guitar-vst/releases/latest";
    inline constexpr const char *GRM_CORE_PAGE = "https://github.com/innermost47/grm-core";
    inline constexpr const char *HTTP_USER_AGENT = "GRM-Guitar";
    inline constexpr int UPDATE_TIMEOUT_MS = 5000;
    // the plugin's own settings, shared by every project (a file in the user's application data)
    inline constexpr const char *SETTINGS_NAME = "GRM Guitar";
    inline constexpr const char *SKIPPED_VERSION_KEY = "skipped_version";

    // ---- presets: a guitar's sound, kept for every project (the user's in the plugin's folder, the factory's embedded)
    inline constexpr const char *PRESET_EXTENSION = ".grmpreset";
    inline constexpr const char *PRESET_FOLDER = "Presets";
    inline constexpr const char *PRESET_TAG = "GRMGuitarPreset";
    inline constexpr const char *PRESET_CUSTOM_CATEGORY = "Custom"; // the user's own presets
    inline constexpr const char *PRESET_CATEGORIES[] = {"Acoustic", "Electric", PRESET_CUSTOM_CATEGORY}; // the menu's order
    inline constexpr int PRESET_NAME_MAX = 48;
    inline constexpr const char *PRESET_NEW_NAME = "Custom"; // a new preset's name, until the user types another

    // ---- the dialogs: the equations a GRM network brought up, discreet on their left
    inline constexpr const char *EQUATIONS_FILE = "grm-equations.svg";
    inline constexpr float EQUATIONS_ALPHA = 0.3f;
    inline constexpr float MODAL_LINK_ALPHA = 0.55f;
    inline constexpr float MODAL_DIM_ALPHA = 0.6f; // the darkening of the window behind a dialog

    inline const juce::Colour ACCENT{juce::Colour(theme::defaultPalette.gold)};
    inline const juce::Colour BG{juce::Colour(theme::defaultPalette.obsidian)};
    inline const juce::Colour BRIGHT{juce::Colour(theme::defaultPalette.warmWhite)};
    inline const juce::Colour GRID{juce::Colour(theme::defaultPalette.charcoalLight)};
    inline const juce::Colour PANEL{juce::Colour(theme::defaultPalette.charcoalDark)};
    inline const juce::Colour TEXT{juce::Colour(theme::defaultPalette.mediumGrey)};
    inline const juce::Colour WAVE{juce::Colour(theme::defaultPalette.cyan)};
    inline const juce::Colour WARNING{juce::Colour(theme::defaultPalette.terracottaLight)}; // something to look at
    // the Feel lanes under the roll (StepLane): force, timing, palm
    inline const juce::Colour FEEL_FORCE{juce::Colour(theme::defaultPalette.gold)};
    inline const juce::Colour FEEL_TIMING{juce::Colour(theme::defaultPalette.cyan)};
    inline const juce::Colour FEEL_PALM{juce::Colour(theme::defaultPalette.mauve)};
    // the time grid of the roll and its lanes (TimeGrid): a bar, a beat, a step; the line between two lanes
    inline const juce::Colour GRID_BAR{TEXT.withAlpha(0.6f)};
    inline const juce::Colour GRID_BEAT{GRID.brighter(0.25f)};
    inline const juce::Colour LANE_DIVIDER{TEXT.withAlpha(0.45f)};
    inline const juce::Colour PASTE_MARKER{BRIGHT.withAlpha(0.8f)}; // where Ctrl+V pastes
    constexpr float PASTE_MARKER_SIZE = 7.0f;                        // the width of its triangle
    inline const juce::Colour PAST_END_VEIL{juce::Colours::black.withAlpha(0.35f)}; // past the pattern's end
    inline const juce::Colour LASSO_FILL{WAVE.withAlpha(0.12f)};                    // a rectangle of selection
    inline const juce::Colour LASSO_EDGE{WAVE.withAlpha(0.8f)};
    // the master strip's name plate, and the ticks along a mixer fader
    inline const juce::Colour MASTER_PLATE{juce::Colour(theme::defaultPalette.terracotta)};
    constexpr int FADER_TICKS = 11;
    // the level meters (VuMeter): their segments' colours, the peak held, the case they sit in
    inline const juce::Colour VU_GREEN{juce::Colour(theme::defaultPalette.sageGreen)};
    inline const juce::Colour VU_ORANGE{juce::Colour(theme::defaultPalette.amber)};
    inline const juce::Colour VU_RED{juce::Colour(theme::defaultPalette.terracotta)};
    inline const juce::Colour VU_PEAK{juce::Colour(theme::defaultPalette.warmWhite)};
    inline const juce::Colour VU_CASE{juce::Colour(theme::defaultPalette.obsidian)};
    namespace vu
    {
        constexpr int SEGMENTS = 20;
        constexpr float FLOOR_DB = -60.0f;                   // the bottom of the scale
        constexpr float ORANGE_FROM = 0.67f, RED_FROM = 0.90f; // of the scale
        constexpr float CLIP_FROM = 0.95f;
        constexpr float RELEASE = 0.92f;                      // the level falls by this per frame (it rises at once)
        constexpr int PEAK_HOLD_FRAMES = 45;                  // the peak stays this many frames, then falls
        constexpr float PEAK_FALL = 0.9f;
        constexpr float UNLIT_ALPHA = 0.1f; // a segment not reached
    }

    inline const juce::Colour STRING_COLOURS[6] = {
        juce::Colour(theme::defaultPalette.gold),
        juce::Colour(theme::defaultPalette.terracottaLight),
        juce::Colour(theme::defaultPalette.terracotta),
        juce::Colour(theme::defaultPalette.sageGreen),
        juce::Colour(theme::defaultPalette.slateBlue),
        juce::Colour(theme::defaultPalette.mauve)};

    inline const juce::Colour GUITAR_COLOURS[8] = {
        juce::Colour(theme::defaultPalette.cyan),
        juce::Colour(theme::defaultPalette.rose),
        juce::Colour(theme::defaultPalette.lime),
        juce::Colour(theme::defaultPalette.amber),
        juce::Colour(theme::defaultPalette.mauve),
        juce::Colour(theme::defaultPalette.teal),
        juce::Colour(theme::defaultPalette.amberWarm),
        juce::Colour(theme::defaultPalette.warmWhite)};

    inline juce::Font font(float size, bool bold = false)
    {
        return juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain));
    }

    // the names of a table of the engine (tunings, woods, rooms...), as the choices of a parameter
    template <class Table>
    juce::StringArray namesOf(const Table &table)
    {
        juce::StringArray names;
        for (const auto &entry : table)
            names.add(entry.name);
        return names;
    }

    inline juce::Colour soften(juce::Colour colour)
    {
        return colour.interpolatedWith(juce::Colours::black, 0.25f);
    }
}