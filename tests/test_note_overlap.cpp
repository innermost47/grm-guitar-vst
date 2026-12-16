// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// Notes never overlap on a string (Anthony, 09/12/2026): drawing, moving, resizing, pasting, copying to another guitar
// and the generators (fill arpeggio, tablature import) all keep the notes of a string one after the other.
// In the roll a drag goes to the nearest place that is free, a paste that would overlap is refused (and undone).
#include <chrono>
#include <cstdio>
#include <thread>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../core/song.hpp"
#include "../plugin/PluginProcessor.h"
#include "../plugin/views/RollView.h"
#include "support/mouse.hpp"
#include "support/roll_pixels.hpp"

using grmg::Song;
using grmg::models::RollNote;

static int failures = 0, checks = 0;

static void check(bool ok, const char *what)
{
    ++checks;
    if (!ok)
    {
        ++failures;
        std::printf("FAIL  %s\n", what);
    }
}

static bool near(double a, double b) { return std::abs(a - b) < 1e-9; }

static RollNote note(int string, int fret, double start, double length, bool selected = false)
{
    RollNote n;
    n.string = string;
    n.fret = fret;
    n.start = start;
    n.length = length;
    n.selected = selected;
    return n;
}

static const RollNote *with_fret(const Song &s, int fret)
{
    for (const auto &n : s.notes)
        if (n.fret == fret)
            return &n;
    return nullptr;
}

// ---- the rule itself, in the song
static void song_rule()
{
    Song s;
    s.notes = {note(3, 1, 0.0, 1.0), note(3, 2, 1.0, 1.0), note(4, 3, 0.5, 4.0)};
    check(s.overlaps().empty(), "a note that ends where the next starts does not overlap it; another string is free");
    s.notes.push_back(note(3, 4, 1.5, 1.0));
    check(s.overlaps().size() == 1 && near(s.overlaps()[0].beat, 1.5), "a note starting inside the one before overlaps it");
    s.notes.back() = note(3, 4, 1.0, 0.5);
    check(s.overlaps().size() == 1, "two notes starting together on a string overlap");

    Song t;
    t.notes = {note(2, 1, 0.0, 1.0), note(2, 2, 2.0, 1.0)};
    check(t.string_free(2, 1.0, 1.0) && t.string_free(2, 3.0, 5.0) && t.string_free(1, 0.0, 9.0), "room on the string: between the notes, after them, on another string");
    check(!t.string_free(2, 0.5, 1.0) && !t.string_free(2, 1.5, 1.0) && !t.string_free(2, 2.5, 0.1), "no room: over the end of a note, over the start of one, inside one");

    Song u;
    u.notes = {note(2, 1, 0.0, 4.0), note(2, 2, 1.0, 4.0), note(2, 3, 3.0, 1.0), note(1, 4, 0.0, 9.0)};
    u.trim_overlaps();
    check(u.overlaps().empty() && near(u.notes[0].length, 1.0) && near(u.notes[1].length, 2.0) && near(u.notes[2].length, 1.0) && near(u.notes[3].length, 9.0),
          "trimmed: each note stops where its string plays again, the last one and the other strings stay");
}

// ---- what the generators write
static void generators()
{
    for (int pattern = 0; pattern < grmg::NUM_ARPEGGIO_PATTERNS; ++pattern)
    {
        Song s;
        s.bars = 4;
        s.fill_arpeggio(0, 4, pattern, 0, 2.0);
        Song r;
        r.bars = 4;
        r.fill_arpeggio_range(0.0, 16.0, pattern, {{-1, 3, 2, 0, 1, 0}}, 2.0);
        check(s.overlaps().empty() && r.overlaps().empty() && !s.notes.empty() && !r.notes.empty(), "fill arpeggio: no notes over notes, whatever the pattern");
    }
}

// ---- in the roll
using test_support::xOfBeat;
static float x_of(double beat) { return xOfBeat(beat); }
static float y_of(const RollView &roll, int string) { return test_support::yOfString(roll, string); }

static void set_notes(RollView &roll, std::vector<RollNote> notes)
{
    roll.edit([&](Song &s)
              {
                  s.notes = notes;
                  s.strums.clear();
                  s.bars = 4;
              });
}

static void gestures()
{
    GRMGuitarProcessor processor;
    RollView roll(processor);
    roll.setSize(1500, 600);
    roll.snap = 0.25;
    roll.newLength = 1.0;
    test_support::Mouse mouse(roll);

    // drawing: dragged well past the next note, the new note stops where it starts
    set_notes(roll, {note(3, 5, 4.0, 1.0)});
    mouse.stroke({x_of(3.0) + 2.0f, y_of(roll, 3)}, {x_of(7.0), y_of(roll, 3)});
    check(roll.getSong().notes.size() == 2 && roll.getSong().overlaps().empty(), "draw: a note dragged over the next one does not overlap it");
    const auto *drawn = roll.getSong().notes.empty() ? nullptr : &roll.getSong().notes.front();
    check(drawn && near(drawn->start, 3.0) && near(drawn->length, 1.0), "draw: it ends where the next note starts");

    // drawing with no room at all: nothing is written
    set_notes(roll, {note(3, 5, 4.0, 1.0)});
    mouse.click({x_of(3.9) + 1.0f, y_of(roll, 3)}); // snapped down to 3.75: a quarter of a beat before the note: room for it
    check(roll.getSong().notes.size() == 2 && roll.getSong().overlaps().empty() && near(roll.getSong().notes.front().length, 0.25),
          "draw: a note takes the room there is");

    // moving: a note dragged onto another stops against it
    set_notes(roll, {note(3, 3, 0.0, 1.0), note(3, 5, 2.0, 1.0)});
    mouse.stroke({x_of(0.5), y_of(roll, 3)}, {x_of(2.5), y_of(roll, 3)});
    const auto *moved = with_fret(roll.getSong(), 3);
    check(roll.getSong().overlaps().empty() && moved && near(moved->start, 1.0), "move: onto another note, it stops against it");

    // moving to another string where it would overlap: it stays on its own
    set_notes(roll, {note(3, 3, 0.0, 1.0), note(2, 5, 0.0, 1.0)});
    mouse.stroke({x_of(0.5), y_of(roll, 3)}, {x_of(0.5), y_of(roll, 2)});
    const auto *kept = with_fret(roll.getSong(), 3);
    check(roll.getSong().overlaps().empty() && kept && kept->string == 3, "move: to a string where that place is taken, it stays on its string");

    // resizing: the right edge dragged past the next note stops at it
    set_notes(roll, {note(3, 3, 0.0, 1.0), note(3, 5, 2.0, 1.0)});
    mouse.stroke({x_of(1.0) - 3.0f, y_of(roll, 3)}, {x_of(4.0), y_of(roll, 3)});
    const auto *grown = with_fret(roll.getSong(), 3);
    check(roll.getSong().overlaps().empty() && grown && near(grown->length, 2.0), "resize: a note lengthened stops where the next one starts");

    // resizing from the left edge, over the note before
    set_notes(roll, {note(3, 3, 0.0, 1.0), note(3, 5, 2.0, 1.0)});
    mouse.stroke({x_of(2.0) + 2.0f, y_of(roll, 3)}, {x_of(0.25), y_of(roll, 3)});
    const auto *pulled = with_fret(roll.getSong(), 5);
    check(roll.getSong().overlaps().empty() && pulled && near(pulled->start + pulled->length, 3.0) && pulled->start >= 1.0 - 1e-9,
          "resize: a note's start pulled over the note before it stops at its end");

    // Ctrl+drag: a copy dragged over its original, or any note, is not left on top of it
    set_notes(roll, {note(3, 3, 0.0, 1.0)});
    const auto ctrl = juce::ModifierKeys(juce::ModifierKeys::commandModifier);
    mouse.stroke({x_of(0.5), y_of(roll, 3)}, {x_of(0.75), y_of(roll, 3)}, ctrl);
    check(roll.getSong().overlaps().empty(), "Ctrl+drag: a copy that would stay over its original is refused");
}

static grmg::models::RollStrum strum(double start, double length)
{
    grmg::models::RollStrum s;
    s.start = start;
    s.length = length;
    s.frets = {{0, 2, 2, 1, 0, 0}};
    s.chord = "E";
    return s;
}

static juce::Point<float> strum_point(const RollView &roll, double beat)
{
    return {x_of(beat), roll.stringRows().getEnd() - 18.0f};
}

static void strum_audition()
{
    GRMGuitarProcessor processor;
    constexpr int block = 128;
    processor.setPlayConfigDetails(0, 2, 48000.0, block);
    processor.prepareToPlay(48000.0, block);
    RollView roll(processor);
    roll.setSize(1500, 600);
    set_notes(roll, {});
    roll.chordRoot = 2; // open D, two muted strings
    const auto chord = roll.currentChord();
    test_support::Mouse mouse(roll);
    juce::AudioBuffer<float> audio(2, block);
    juce::MidiBuffer midi;
    auto render = [&]()
    {
        audio.clear();
        processor.processBlock(audio, midi);
        return audio.getMagnitude(0, block);
    };
    auto &engine = processor.current().engine;
    for (int k = 0; k < 1000 && !engine.model(); ++k)
    {
        render();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    check(engine.model() != nullptr, "audition: guitar is ready");
    for (auto &fret : engine.shown_fret)
        fret.store(-1);
    auto *audition = processor.params.getParameter("audition");
    audition->setValueNotifyingHost(0.0f);
    mouse.click(strum_point(roll, 1.02));
    for (int k = 0; k < 40; ++k)
        render();
    check(roll.getSong().strums.size() == 1 && std::all_of(engine.shown_fret.begin(), engine.shown_fret.end(),
          [](const auto &f) { return f.load() == -1; }), "disabled audition writes the chord silently");
    audition->setValueNotifyingHost(1.0f);
    mouse.click(strum_point(roll, 4.02));
    float peak = render();
    check(processor.getShownFret(2) == 0 && processor.getShownFret(5) == -1, "a downstroke starts on the lowest played string");
    for (int k = 0; k < 40; ++k)
        peak = std::max(peak, render());
    check(peak > 1e-6f, "placing a strum produces audio with the transport stopped");
    for (int i = 0; i < grmg::NUM_STRINGS; ++i)
        check(processor.getShownFret(i) == chord.frets[(size_t)i], "audition respects the chord shape including muted strings");
    roll.edit([](Song &s) { s.set_pick(6.0, -0.75); });
    for (auto &fret : engine.shown_fret)
        fret.store(-1);
    mouse.click(strum_point(roll, 6.02));
    render();
    check(processor.getShownFret(2) == -1 && processor.getShownFret(5) == 2, "Pick reverses the preview on an upstroke");
    mouse.click({x_of(7.02), y_of(roll, 0)});
    render();
    check(processor.getShownFret(0) == 0, "a single note still sounds immediately on its own string");
    roll.snap = 0.25;
    roll.edit([](Song &s) { s.strums = {strum(1.05, 1.0)}; });
    for (auto &fret : engine.shown_fret)
        fret.store(-1);
    mouse.click(strum_point(roll, 1.02));
    render();
    check(roll.getSong().strums.size() == 1 && processor.getShownFret(2) == -1, "a rejected strum stays silent");
    processor.releaseResources();
}

static void strum_gestures()
{
    Song song;
    song.strums = {strum(2.0, 1.0), strum(1.75, 1.0)};
    check(song.overlaps().size() == 1, "unsorted overlapping strums are detected");
    song.strums = {strum(0.0, 2.0), strum(2.25, 1.0)};
    song.fill_strums_range(1.0, 2.25, 0, {}, "Open", 2.0);
    check(song.overlaps().empty() && near(song.strums.front().length, 1.0) && near(song.strums.back().start, 2.25),
          "generated strums respect both boundaries of the filled range");
    GRMGuitarProcessor processor;
    RollView roll(processor);
    roll.setSize(1500, 600);
    roll.snap = 0.25;
    test_support::Mouse mouse(roll);
    auto point = [&](double beat) { return strum_point(roll, beat); };
    auto reset = [&](double next)
    {
        roll.edit([&](Song &s)
                  {
                      s = Song{};
                      s.bars = 4;
                      s.strums = {strum(0.0, 1.0), strum(next, 1.0)};
                  });
        roll.newLength = 1.0;
    };
    const auto &hits = roll.getSong().strums;
    reset(2.0);
    const auto key = roll.getSong().key;
    mouse.click(point(0.5));
    check(roll.currentChord().name == "E", "clicking a strum sets the next chord");
    roll.transposeSelected(1);
    mouse.click(point(4.02));
    check(hits.size() == 3 && hits.back().chord == "F" && hits.back().frets == hits.front().frets,
          "the next strum follows the edited chord");
    mouse.click(point(2.5));
    mouse.click(point(6.02));
    check(hits.size() == 4 && hits.back().chord == "E" && hits.back().frets == hits[1].frets && roll.getSong().key == key,
          "the most recently clicked chord wins without changing the pattern key");
    reset(2.0);
    mouse.click(point(1.8));
    check(hits.size() == 3 && near(hits[1].start, 1.75) && near(hits[1].length, 0.25) &&
          near(hits[2].start, 2.0) && near(hits[2].length, 1.0), "strum takes only the remaining space");
    reset(1.05);
    mouse.click(point(1.02));
    check(hits.size() == 2, "no strum when even the minimum length cannot fit");
    reset(2.0);
    mouse.stroke(point(0.5), point(2.5));
    check(hits.size() == 2 && near(hits.front().start, 1.0), "moving a strum stops against the next strum");
    reset(2.0);
    mouse.stroke(point(0.96), point(3.96));
    check(hits.size() == 2 && near(hits.front().length, 2.0), "right resize stops at the next strum");
    reset(2.0);
    mouse.stroke(point(2.03), point(0.28));
    check(hits.size() == 2 && near(hits.back().start, 1.0) && near(hits.back().length, 2.0),
          "left resize preserves the end and stops at the previous strum");
    reset(2.0);
    mouse.stroke(point(1.03), point(4.0));
    check(hits.size() == 3 && near(hits[1].length, 1.0), "drawing a strum fits exactly between neighbours");
}

static void paste_and_copy()
{
    GRMGuitarProcessor processor;
    RollView roll(processor);
    roll.setSize(1500, 600);
    const auto ctrl = juce::ModifierKeys(juce::ModifierKeys::commandModifier);

    // duplicate: the copy goes right after the selection; over a note it is refused, the song stays as it was
    set_notes(roll, {note(3, 3, 0.0, 3.0, true), note(3, 5, 3.5, 1.0)});
    roll.keyPressed(juce::KeyPress('d', ctrl, 0));
    check(roll.getSong().notes.size() == 2 && roll.getSong().overlaps().empty(), "duplicate over a note: refused, nothing written");
    set_notes(roll, {note(3, 3, 0.0, 3.0, true), note(3, 5, 8.0, 1.0)}); // the copy goes to the next bar: 4 to 7
    roll.keyPressed(juce::KeyPress('d', ctrl, 0));
    check(roll.getSong().notes.size() == 3 && roll.getSong().overlaps().empty(), "duplicate where there is room: written");

    // copied to another guitar: the notes already there stay, a second copy adds nothing
    processor.addGuitar();
    Song items;
    items.notes = {note(2, 7, 0.0, 1.0), note(2, 9, 1.0, 1.0)};
    items.strums = {strum(3.0, 1.0)};
    processor.addToGuitar(1, items);
    const auto once = processor.guitar(1).getSong();
    processor.addToGuitar(1, items);
    const auto twice = processor.guitar(1).getSong();
    check(!once.strums.empty() && twice.strums.size() == once.strums.size(), "copy to a guitar cannot stack strums");
    check(twice.notes.size() == once.notes.size() && twice.overlaps().empty(), "copy to a guitar: the notes already on its strings are not written over");
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    song_rule();
    generators();
    gestures();
    strum_gestures();
    strum_audition();
    paste_and_copy();
    std::printf("%d / %d checks passed\n", checks - failures, checks);
    return failures == 0 ? 0 : 1;
}
