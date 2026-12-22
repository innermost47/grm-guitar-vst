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
        {IconId::tabStrings, "preview-strings.svg"},
        {IconId::tabAttack, "preview-attack.svg"},
        {IconId::tabBody, "preview-body.svg"},
        {IconId::tabSensor, "preview-sensor.svg"},
        {IconId::tabAmp, "preview-amp.svg"},
        {IconId::tabRoom, "preview-room.svg"},
        {IconId::tabPlayer, "preview-player.svg"},
        {IconId::tabPlayback, "preview-playback.svg"},
        {IconId::tabSpeaker, "preview-speaker.svg"},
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
        {IconId::stepsGesture, "steps-gesture.svg"},
        {IconId::loop, "loop.svg"},
        {IconId::cornersOut, "corners-out.svg"},
        {IconId::pick, "pick.svg"},
        {IconId::legato, "legato.svg"},
        {IconId::tap, "tap.svg"},
        {IconId::slide, "slide.svg"},
        {IconId::bend, "bend.svg"},
        {IconId::vibrato, "vibrato.svg"},
        {IconId::harmonic, "harmonic.svg"},
        {IconId::pinchHarmonic, "pinch-harmonic.svg"},
        {IconId::tablature, "tablature.svg"},
    }};

    // ---- the roll's articulation palette, in the order of ArticulationTool::Tool. A click on a tool that is off
    // switches it on (on the selected notes, or when none is for the notes written next); on a tool that is on, its
    // menu of amounts
    inline constexpr std::array<ToolSpec, 8> ARTICULATION_TOOLS = {{
        {IconId::pick, "Pick: the note is struck"},
        {IconId::legato, "Legato: hammer on or pull off from a ringing string within reach"},
        {IconId::slide, "Slide: the finger slides from the note before, fret by fret"},
        {IconId::bend, "Bend: the finger pushes the string up (click again for how far and how)"},
        {IconId::vibrato, "Vibrato: the finger rocks the note (click again for how wide)"},
        {IconId::harmonic, "Harmonic: a finger lightly on a node as the note is struck (click again for which)"},
        {IconId::tap, "Tap: strike a fretted note directly, even on a silent string or after another tap"},
        {IconId::pinchHarmonic, "Pinched harmonic: the thumb touches the string just after the pick, the note screams (click again for which)"},
    }};
    inline constexpr int TOOL_PALETTE_WIDTH = 32; // the palette's column, left of the roll
    inline constexpr const char *BEND_SHAPES[] = {"Bend up", "Bend and release", "Pre-bend and release"};
    inline constexpr AmountChoice BEND_AMOUNTS[] = {{"Half a tone", 1.0}, {"A tone", 2.0}, {"A tone and a half", 3.0}, {"Two tones", 4.0}};
    inline constexpr AmountChoice VIBRATO_AMOUNTS[] = {{"Light", 0.25}, {"Wide", 0.5}, {"Very wide", 1.0}};
    inline constexpr AmountChoice TOUCHED_HARMONICS[] = {{"The octave: 12 frets above the note", 2.0},
                                                         {"An octave and a fifth: 7 frets above", 3.0},
                                                         {"Two octaves: 5 frets above", 4.0},
                                                         {"Two octaves and a third: 4 frets above", 5.0}};
    inline constexpr AmountChoice PINCHED_HARMONICS[] = {{"Where the pick falls", 0.0},
                                                         {"An octave and a fifth (3rd harmonic)", 3.0},
                                                         {"Two octaves (4th harmonic)", 4.0},
                                                         {"Two octaves and a third (5th harmonic)", 5.0},
                                                         {"Two octaves and a fifth (6th harmonic)", 6.0}};

    // ---- the plugin on the net: its releases, the GRM it shows off
    inline constexpr const char *RELEASES_API = "https://api.github.com/repos/innermost47/grm-guitar-vst/releases/latest";
    inline constexpr const char *RELEASES_PAGE = "https://github.com/innermost47/grm-guitar-vst/releases/latest";
    inline constexpr const char *GRM_CORE_PAGE = "https://github.com/innermost47/grm-core";
    inline constexpr const char *HTTP_USER_AGENT = "GRM-Guitar";
    inline constexpr int UPDATE_TIMEOUT_MS = 5000;
    // the plugin's own settings, shared by every project (a file in the user's application data)
    inline constexpr const char *SETTINGS_NAME = "GRM Guitar";
    inline constexpr const char *WINDOW_SUFFIX = ".window";
    inline constexpr const char *SKIPPED_VERSION_KEY = "skipped_version";

    // ---- presets: a guitar's sound, kept for every project (the user's in the plugin's folder, the factory's embedded)
    inline constexpr const char *PRESET_EXTENSION = ".grmpreset";
    inline constexpr const char *PRESET_FOLDER = "Presets";
    inline constexpr const char *PRESET_TAG = "GRMGuitarPreset";
    inline constexpr const char *PRESET_CUSTOM_CATEGORY = "Custom";                                      // the user's own presets
    inline constexpr const char *PRESET_CATEGORIES[] = {"Acoustic", "Electric", PRESET_CUSTOM_CATEGORY}; // the menu's order
    inline constexpr int PRESET_NAME_MAX = 48;
    inline constexpr const char *PRESET_NEW_NAME = "Custom"; // a new preset's name, until the user types another

    // ---- the history (Ctrl+Z / Ctrl+Y): it keeps this much text (a unit is a kilobyte), and always the last steps
    inline constexpr int HISTORY_MAX_KILOBYTES = 65536;
    inline constexpr int HISTORY_MIN_STEPS = 200;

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
    inline const juce::Colour PICK_DOWN{juce::Colour(theme::defaultPalette.sageGreen)};
    inline const juce::Colour PICK_UP{juce::Colour(theme::defaultPalette.terracottaPale)};
    inline const juce::Colour FEEL_PALM{juce::Colour(theme::defaultPalette.mauve)};
    // the time grid of the roll and its lanes (TimeGrid): a bar, a beat, a step; the line between two lanes
    inline const juce::Colour GRID_BAR{TEXT.withAlpha(0.6f)};
    inline const juce::Colour GRID_BEAT{GRID.brighter(0.25f)};
    inline const juce::Colour LANE_DIVIDER{TEXT.withAlpha(0.45f)};
    inline const juce::Colour PASTE_MARKER{BRIGHT.withAlpha(0.8f)};                 // where Ctrl+V pastes
    constexpr float PASTE_MARKER_SIZE = 7.0f;                                       // the width of its triangle
    inline const juce::Colour PAST_END_VEIL{juce::Colours::black.withAlpha(0.35f)}; // past the pattern's end
    inline const juce::Colour LASSO_FILL{WAVE.withAlpha(0.12f)};                    // a rectangle of selection
    inline const juce::Colour LASSO_EDGE{WAVE.withAlpha(0.8f)};
    // the tablature's marks of a note's articulation (ArticulationMarks)
    namespace marks
    {
        inline const juce::Colour BETWEEN{BRIGHT.withAlpha(0.85f)};              // a slur or a slash, between two notes
        inline const juce::Colour ON_NOTE{juce::Colours::black.withAlpha(0.7f)}; // a bend or a vibrato, like the fret
        constexpr float STROKE = 1.5f;
        constexpr float JOIN_REACH = 14.0f; // how far a slur or a slash goes on each side of the note's start
        constexpr float BEND_WIDTH = 16.0f; // the bend's arrow
        constexpr float WAVE_PERIOD = 7.0f; // the vibrato's wave
        constexpr float WAVE_HEIGHT = 2.0f;
        constexpr float LABEL_SIZE = 10.0f; // h, p, t and the bend's amount
    }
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
        constexpr float FLOOR_DB = -60.0f;                     // the bottom of the scale
        constexpr float ORANGE_FROM = 0.67f, RED_FROM = 0.90f; // of the scale
        constexpr float CLIP_FROM = 0.95f;
        constexpr float RELEASE = 0.92f;     // the level falls by this per frame (it rises at once)
        constexpr int PEAK_HOLD_FRAMES = 45; // the peak stays this many frames, then falls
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

    // the plugin's name, in its own typeface (Michroma)
    inline juce::Font brandFont(float size)
    {
        return juce::Font(juce::FontOptions(theme::FontFamily::shared().michroma).withHeight(size));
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