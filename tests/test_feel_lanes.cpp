// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// The Feel lanes of a pattern (force, timing, palm): written in notches, played as a smooth curve through them; a
// pattern without lanes plays its Feel preset (Natural: the bar's accents as before the lanes); the lanes move the
// strokes' force and time and lay a light palm where no note asks a palm mute, less where the bar hits harder (Palm
// coupling); they are saved with the pattern and follow it when it is cut into sections; the meter's groups set the
// accents of odd bars.
#include <cmath>
#include <cstdio>
#include <random>

#include "../core/gesture_generator.hpp"
#include "../core/performance.hpp"

using namespace grmg;
using namespace grmg::models;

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

static void curve()
{
    // through every step, never past its neighbours between them (no overshoot), smooth
    std::mt19937 rng(5);
    std::uniform_real_distribution<double> u(-1.0, 1.0);
    FeelLanes l;
    for (int k = 0; k < 64; ++k)
    {
        l.force.push_back(std::round(u(rng) * 8.0) / 8.0);
        l.timing.push_back(0.0);
        l.palm.push_back(0.0);
    }
    const FeelCurve c(l, FEEL_NATURAL, Meter(4), 64);
    bool through = true, bounded = true;
    for (int k = 0; k < 64; ++k)
    {
        through &= std::abs(c.force(0.25 * k) - l.force[(size_t)k]) < 1e-12;
        const double lo = std::min(l.force[(size_t)k], l.force[(size_t)((k + 1) % 64)]);
        const double hi = std::max(l.force[(size_t)k], l.force[(size_t)((k + 1) % 64)]);
        for (double f : {0.1, 0.3, 0.5, 0.7, 0.9})
        {
            const double v = c.force(0.25 * (k + f));
            bounded &= v >= lo - 1e-9 && v <= hi + 1e-9;
        }
    }
    check(through, "the curve goes through every step of the lane");
    check(bounded, "between two steps the curve stays between them (no overshoot)");
    // no lanes: the preset's; Natural gives the downbeat the strongest step, Flat none
    const FeelCurve natural({}, FEEL_NATURAL, Meter(4), 16), flat({}, FEEL_FLAT, Meter(4), 16), back({}, FEEL_BACKBEAT, Meter(4), 16);
    check(natural.force(0.0) > natural.force(1.0) && natural.force(1.0) > natural.force(0.25), "Natural: the downbeat, the beats, the sixteenths");
    check(std::abs(flat.force(0.0)) < 1e-12 && std::abs(flat.force(1.25)) < 1e-12, "Flat: every place alike");
    check(back.force(1.0) > back.force(0.0) && back.force(3.0) > back.force(2.0), "Backbeat: 2 and 4 hit hardest");
    // the meter's groups: 7 = 2 + 2 + 3, or 3 + 4 when written so
    const Meter seven(7), written(7, {3, 4});
    check(seven.level(8) == 1 && seven.level(16) == 1 && seven.level(12) == 2, "7/4: the groups start on beats 3 and 5");
    check(written.level(12) == 1 && written.level(8) == 2, "7/4 written 3 + 4: the group starts on beat 4");
}

// a pattern of quarter-note D5 power chords (strums), 2 bars
static Song quarters()
{
    Song song;
    song.bars = 2;
    for (int k = 0; k < 8; ++k)
    {
        RollStrum st;
        st.start = k;
        st.length = 0.9;
        st.frets = {{0, 0, 0, -1, -1, -1}};
        song.strums.push_back(st);
    }
    return song;
}

// the strikes of a compiled song: beat, force, palm network or not
struct Heard
{
    double beat, gain;
    bool palm;
};
static std::vector<Heard> strikes(const Song &song, const Settings &s)
{
    auto m = std::make_shared<Model>();
    m->solve(s, 48000.0, nullptr, true);
    Compiler c;
    CompileOptions o;
    o.tempo = 120.0;
    const auto perf = c.compile(song, m, o);
    std::vector<Heard> out;
    for (const auto &e : perf->events)
        if (e.type == EventType::pluck && e.pluck.kind == Kind::strike && e.string == 0)
            out.push_back({e.beat, e.pluck.gain, e.pluck.palm != nullptr});
    return out;
}

static void lanes_play()
{
    Settings exact;
    exact.human = false;
    // written lanes: the third beat hits hardest, the second comes late, the fourth under a light palm
    Song song = quarters();
    song.feel = FeelCurve::preset_lanes(FEEL_FLAT, song.meter(), song.steps());
    song.feel.force[8] = 1.0;
    song.feel.timing[4] = 1.0;
    song.feel.palm[12] = 1.0;
    const auto st = strikes(song, exact);
    std::printf("  lanes: forces %.3f %.3f %.3f %.3f; beat 2 at %.4f; palms %d %d %d %d\n", st[0].gain, st[1].gain, st[2].gain, st[3].gain,
                st[1].beat, st[0].palm, st[1].palm, st[2].palm, st[3].palm);
    check(st[2].gain > 1.2 * st[0].gain && std::abs(st[3].gain / st[0].gain - 1.0) < 0.05, "a force step: that stroke hits harder");
    const double late_ms = (st[1].beat - st[5].beat + 4.0) * 500.0; // against the same beat of the next bar (no lane)
    std::printf("  the timing step: %.1f ms behind\n", late_ms);
    check(std::abs(late_ms - 1000.0 * FEEL_LANE_TIMING_S) < 3.0, "a timing step of 1: the stroke comes FEEL_LANE_TIMING_S late");
    check(st[3].palm && !st[0].palm && !st[2].palm, "a palm step: a light palm on that stroke, none elsewhere");
    auto muted = quarters();
    for (auto &st : muted.strums)
        st.palm = true;
    Gesture release;
    release.lane = 2;
    release.shape = 11;
    GestureGenerator::apply(muted, 3, 0, 3, release);
    const auto opened = strikes(muted, exact);
    check(!opened[0].palm && opened[1].palm, "generated Palm opens muted strums only in the selected range");
    // Palm coupling: no palm written, the softer places get a light palm, the downbeat none
    Song natural = quarters();
    auto coupled = exact;
    coupled.palm_coupling = 1.0;
    const auto nc = strikes(natural, coupled);
    check(!nc[0].palm && nc[1].palm, "Palm coupling: the harder the bar hits, the less palm");
    // the note's Palm mute stays its own (the full palm), whatever the lane
    Song legacy = song;
    legacy.strums[3].palm = true;
    check(strikes(legacy, exact)[3].palm, "a note's Palm mute is kept under the lanes");
}

static void saved()
{
    Song song = quarters();
    song.beats_per_bar = 7;
    song.grouping = {3, 4};
    song.feel_preset = FEEL_GALLOP;
    song.feel = FeelCurve::preset_lanes(FEEL_GALLOP, song.meter(), song.steps());
    song.feel.timing[3] = -0.5;
    song.feel.palm[5] = 0.75;
    Song back;
    check(back.from_text(song.to_text()), "a pattern with lanes reads back");
    check(back.grouping == song.grouping && back.feel_preset == FEEL_GALLOP && back.feel.timing == song.feel.timing &&
              back.feel.palm == song.feel.palm && back.feel.force.size() == song.feel.force.size(),
          "its groups, Feel preset and lanes are kept");
    Song old;
    check(old.from_text("grm-guitar-roll 1\nbars 4 4 90\n") && old.feel.empty() && old.feel_preset == FEEL_NATURAL,
          "an older pattern: no lanes, the Natural preset");
    // a section keeps its own part of the lanes
    Song four = quarters();
    four.bars = 4;
    four.feel = FeelCurve::preset_lanes(FEEL_FLAT, four.meter(), four.steps());
    four.feel.force[16 + 2] = 0.875;
    const Song part = four.section(4.0, 8.0);
    check(part.steps() == 16 && std::abs(part.feel.force[2] - 0.875) < 1e-12, "a section keeps the lanes of its bars");
}

static void generators()
{
    Song song = quarters();
    song.bars = 8;
    // clone: the first bar over all the others
    FeelGenerator::ensure_lanes(song);
    song.feel.force[1] = 0.5;
    song.feel.palm[6] = 0.25;
    FeelGenerator::clone(song, 0, 16);
    bool cloned = true;
    for (int bar = 1; bar < 8; ++bar)
        cloned &= song.feel.force[(size_t)(bar * 16 + 1)] == 0.5 && song.feel.palm[(size_t)(bar * 16 + 6)] == 0.25;
    check(cloned, "clone: a bar copied over the bars after it");
    // vary: the strong places kept, some weak ones moved, all on notches
    const auto before = song.feel;
    FeelGenerator::vary(song, 16, 16, 9);
    const Meter meter = song.meter();
    bool strong_kept = true, on_notches = true;
    int moved = 0;
    for (int s = 16; s < 32; ++s)
    {
        if (meter.level(s) <= 1 && s < 28)
            strong_kept &= song.feel.force[(size_t)s] == before.force[(size_t)s];
        moved += song.feel.force[(size_t)s] != before.force[(size_t)s];
        const double v = song.feel.force[(size_t)s];
        on_notches &= std::abs(v - FeelGenerator::notch(v)) < 1e-12;
    }
    check(strong_kept && moved >= 3 && on_notches, "vary: the downbeat and the groups' starts kept, weak places moved, on notches");
    // Same phase, same musical gesture.
    Song a = quarters(), b = quarters(), c = quarters();
    a.bars = b.bars = c.bars = 8;
    FeelGenerator::groove(a, 0, a.steps(), 21);
    FeelGenerator::groove(b, 0, b.steps(), 21);
    FeelGenerator::groove(c, 0, c.steps(), 22);
    check(a.feel.force == b.feel.force && a.feel.palm == b.feel.palm && (a.feel.force != c.feel.force || a.feel.palm != c.feel.palm),
          "groove: identical for a given phase, a different phrase after advancing");
    bool downbeats = true;
    for (int bar = 0; bar < 8; bar += 2)
        for (int s = 1; s < 16; ++s)
            downbeats &= a.feel.force[(size_t)(bar * 16)] >= a.feel.force[(size_t)(bar * 16 + s)];
    check(downbeats, "groove: the downbeat stays the strongest place of its bar");
}

// another preset keeps what the user wrote in the Timing and Palm lanes (Anthony, 25/11/2026: choosing a new Feel
// erased them) and draws the Force lane from the preset
static void preset_change()
{
    Song song = quarters();
    FeelGenerator::ensure_lanes(song);
    song.feel.timing[3] = 0.5;
    song.feel.palm[5] = 0.75;
    song.feel.force[2] = 1.0;
    FeelGenerator::apply_preset(song, FEEL_BACKBEAT);
    check(song.feel_preset == FEEL_BACKBEAT, "another preset: chosen");
    const bool kept = song.feel.timing.size() > 5 && song.feel.palm.size() > 5;
    check(kept && song.feel.timing[3] == 0.5 && song.feel.palm[5] == 0.75, "another preset: the Timing and Palm lanes kept");
    const auto backbeat = FeelCurve::preset_lanes(FEEL_BACKBEAT, song.meter(), song.steps());
    bool drawn = song.feel.force.size() == backbeat.force.size();
    for (size_t s = 0; drawn && s < song.feel.force.size(); ++s)
        drawn &= song.feel.force[s] == FeelGenerator::notch(backbeat.force[s]);
    check(drawn, "another preset: the Force lane drawn from it, on notches");
    // a pattern with no lanes written keeps following the preset itself
    Song fresh = quarters();
    FeelGenerator::apply_preset(fresh, FEEL_GALLOP);
    check(fresh.feel.empty() && fresh.feel_preset == FEEL_GALLOP, "another preset: unwritten lanes follow it");
}

// the lanes are written past the pattern's end as notes are (Anthony, 25/11/2026: nothing pasted past the loop):
// kept there, not played until the pattern reaches them
static void past_the_end()
{
    Song song = quarters(); // 2 bars of 4/4: 32 steps
    FeelGenerator::ensure_lanes(song);
    const int end = song.steps();
    FeelGenerator::reach(song, end + 8);
    song.feel.force[(size_t)end + 4] = 0.875;
    song.feel.palm[(size_t)end + 4] = 0.5;
    check((int)song.feel.force.size() == end + 8 && (int)song.feel.palm.size() == end + 8,
          "past the end: the lanes reach the step written");
    FeelGenerator::ensure_lanes(song);
    check((int)song.feel.force.size() == end + 8 && song.feel.force[(size_t)end + 4] == 0.875,
          "past the end: what is written there is kept");
    const auto curve = song.feel_curve();
    check(std::abs(curve.force(0.25 * (end + 4)) - song.feel.force[4]) < 1e-12,
          "past the end: the pattern still repeats every bar it has");
    song.bars = 3;
    FeelGenerator::ensure_lanes(song);
    check(std::abs(song.feel_curve().force(0.25 * (end + 4)) - 0.875) < 1e-12,
          "the pattern grown: it plays what was written there");
    FeelGenerator::apply_preset(song, FEEL_FLAT);
    check(song.feel.palm[(size_t)end + 4] == 0.5, "a preset past the end: the Palm lane kept");
}

// the lanes go with the notes copied above them, and show past the pattern's end what plays there (Anthony,
// 02/12/2026: notes pasted past the loop, their Feel only showed once the loop flags moved)
static void copied_with_notes()
{
    Song song = quarters(); // 32 steps
    FeelGenerator::ensure_lanes(song);
    const int end = song.steps();
    const auto shown = FeelGenerator::shown(song, end + 16);
    check((int)shown.force.size() == end + 16 && shown.force[(size_t)end + 3] == song.feel.force[3] &&
              (int)song.feel.force.size() == end,
          "shown past the end: the pattern's feel carried on, nothing written");
    song.feel.force[2] = 0.875;
    song.feel.palm[3] = 0.5;
    const auto part = FeelGenerator::span(song, 0, 4);
    check(part.force.size() == 4 && part.force[2] == 0.875 && part.palm[3] == 0.5, "a span: the steps as they play");
    const auto beyond = FeelGenerator::span(song, end + 2, 4);
    check(beyond.force.size() == 4 && beyond.force[0] == 0.875, "a span past the end: the feel carried on");
    FeelGenerator::write(song, end + 8, part);
    check((int)song.feel.force.size() == end + 12 && song.feel.force[(size_t)end + 10] == 0.875 &&
              song.feel.palm[(size_t)end + 11] == 0.5,
          "written past the end: the lanes reach it and hold it");
    Song back;
    check(back.from_text(song.to_text()) && back.feel.force.size() == song.feel.force.size(), "and it is saved");
}

static void pick_lane()
{
    Song old;
    check(old.from_text("grm-guitar-roll 1\nbars 1 4 120\nstrum 0 1 1 0.8 0 0 2 2 -1 -1 -1 E5\nstrum 1.25 1 0 0.8 0 0 2 2 -1 -1 -1 E5\n"),
          "old strum pattern loads");
    check(old.pick_at(0.0) == -PICK_NOMINAL && old.pick_at(1.25) == PICK_NOMINAL, "old strums keep their direction and angle");
    check(old.up_at(0.25) && !old.up_at(0.5), "unwritten steps follow the arm");
    old.set_pick(0.0, 0.0);
    old.set_pick(1.25, -0.72);
    Song back;
    check(back.from_text(old.to_text()) && back.pick_at(0.0) == 0.0 && back.pick_at(1.25) == -0.72,
          "automatic and continuous steps survive saving");
    check(PickStroke::angle(40.0, 0.0) == 40.0 && PickStroke::angle(40.0, PICK_NOMINAL) == 40.0 &&
          PickStroke::angle(40.0, 0.25) == 20.0 && PickStroke::angle(40.0, 0.75) == 65.0,
          "the instrument angle anchors both halves of the range");
    FeelGenerator::clone(back, 0, 6);
    check(back.pick_at(2.75) == -0.72 && back.section(1.0, 3.0).pick_at(0.25) == -0.72, "Pick follows clones and sections");
    Settings settings;
    settings.human = false;
    settings.pick = true;
    auto m = std::make_shared<Model>();
    m->solve(settings, 48000.0, nullptr, true);
    Compiler compiler;
    RollNote note;
    note.string = 3;
    note.start = 2.0;
    note.length = 0.5;
    back.notes.push_back(note);
    back.set_pick(2.0, -0.35);
    const auto perf = compiler.compile(back, m, CompileOptions{});
    bool single = false, chord = false;
    for (const auto &event : perf->events)
        if (event.type == EventType::pluck && event.pluck.kind == Kind::strike && event.pluck.up)
        {
            single |= event.string == 3 && event.pluck.pick_depth == 0.35;
            chord |= event.string == 2 && event.pluck.pick_depth == 0.72;
        }
    check(single && chord, "Pick reaches both individual notes and strummed strings");
    FeelGenerator::technique(back, 3, 3, 6, -1);
    FeelGenerator::technique(back, 3, 6, 7, 1);
    Song mixed;
    check(mixed.from_text(back.to_text()) && !mixed.uses_pick(1.25, true) && mixed.uses_pick(2, false) &&
          !mixed.uses_pick(7.0 / 3, false) && mixed.has_pick(false), "local attack survives triplet storage and recall");
    const auto performance = compiler.compile(mixed, m, CompileOptions{});
    bool fingers = false, picked = false;
    for (const auto &e : performance->events)
        if (e.type == EventType::pluck && e.pluck.kind == Kind::strike)
        {
            fingers |= e.string == 2 && !e.pluck.pick && !e.pluck.up && e.pluck.pick_depth == 0;
            picked |= e.string == 3 && e.pluck.pick && e.pluck.up && e.pluck.pick_depth == 0.35;
        }
    check(fingers && picked, "a finger strum and picked note use separate releases in one phrase");
    FeelGenerator::technique(mixed, 3, 3, 7, 0);
    check(mixed.feel.technique.empty() && mixed.pick_at(1.25) == -0.72, "inherit restores stored angles");
}

static void intentions()
{
    auto song = Song::blank(1);
    song.set_pick(0.25, -0.75);
    FeelGenerator::refine(song, 3);
    song.set_pick(1.0 / 3, 0.55);
    FeelGenerator::refine(song, 8);
    song.set_pick(0.375, -0.35);
    const auto text = song.to_text();
    Song restored;
    check(restored.from_text(text) && restored.feel_rate == 24 && restored.pick_at(0.25) == -0.75 &&
          restored.pick_at(1.0 / 3) == 0.55 && restored.pick_at(0.375) == -0.35, "mixed snap knots survive reload");
    bool aligned = true;
    for (int rate : {1, 2, 3, 4, 6, 8})
    {
        auto view = FeelGenerator::display(song, rate);
        aligned &= (int)view.pick.size() == rate * (int)song.max_beats() && song.to_text() == text;
    }
    check(aligned, "all snap grids leave the source intact");
    Gesture g;
    g.variation = 0;
    g.start = 0;
    g.end = 1;
    GestureGenerator::apply(song, 6, 0, 6, g);
    g.lane = 2;
    g.source = 0;
    g.link = -1;
    GestureGenerator::apply(song, 6, 0, 6, g);
    const auto c = song.feel_curve();
    check(c.palm(0) == 1 && c.palm(5.0 / 6) == 0 && c.palm(1) == 0 &&
          song.feel.pressure[24] == 0, "inverse link is bounded by the selection");
    bool bounded = true;
    for (int lane = 0; lane < FEEL_LANES; ++lane)
        for (int shape = 0; shape < (int)std::size(GESTURE_SHAPES[0]); ++shape)
        {
            Gesture a;
            a.lane = lane;
            a.shape = shape;
            auto generated = song;
            GestureGenerator::apply(generated, 6, 0, 24, a);
            for (double v : FeelGenerator::lane(generated.feel, lane))
                bounded &= std::isfinite(v) && v >= (lane == 2 ? 0 : -1) && v <= 1;
        }
    check(bounded, "every generated shape stays in range");
    bool consistent = true;
    for (int profile = 0; profile < (int)std::size(GESTURE_PROFILES); ++profile)
    {
        Gesture a;
        a.profile = profile;
        auto first = song, second = song;
        GestureGenerator::apply(first, 3, 0, 12, a, false);
        GestureGenerator::apply(second, 3, 0, 12, a, false);
        consistent &= first.to_text() == second.to_text() && first.feel.pick == song.feel.pick;
    }
    check(consistent, "profiles are reproducible and respect fingerstyle");
    check(FeelGenerator::movement(4) != FeelGenerator::movement(8) &&
          std::abs(FeelGenerator::movement(4) - FeelGenerator::movement(4.0001)) < 0.001,
          "continuous motion evolves through loop boundaries");
}

static void editable_regions()
{
    auto s = Song::blank(2);
    Gesture force;
    force.variation = 0;
    Gesture palm;
    palm.lane = 2;
    palm.source = 0;
    palm.link = -1;
    GestureGenerator::apply(s, 4, 0, 16, force);
    GestureGenerator::apply(s, 4, 0, 16, palm);
    auto timing = palm;
    timing.lane = 1;
    timing.source = 2;
    GestureGenerator::apply(s, 4, 0, 16, timing);
    s.feel.force[1] = 1;
    s.feel.palm[2] = 0.63;
    s.zones.resolve(s.feel, true);
    check(s.feel.palm[1] == 0 && s.feel.timing[1] == 1, "two successive inverse links follow a pencil edit");
    Song recalled;
    check(recalled.from_text(s.to_text()) && recalled.zones.find(2, 1) &&
          recalled.zones.find(2, 1)->recipe.link == -1, "recall includes source and region settings");
    palm.shape = 8;
    GestureGenerator::apply(recalled, 4, 0, 16, palm);
    check(recalled.feel.palm[2] == 0.63, "manual edits survive regeneration and serialization");
    recalled.zones.resetEdits(recalled.feel, 2, 2, 3);
    check(recalled.feel.palm[2] != 0.63 && recalled.feel.force[1] == 1, "reset touches only the selected overlay");
    force.source = 1;
    const auto text = recalled.to_text();
    check(!GestureGenerator::apply(recalled, 4, 4, 2, force) && recalled.to_text() == text,
          "a circular dependency is rejected atomically");
    check(GestureGenerator::apply(recalled, 4, 16, 16, force), "opposite links at separate times are legal");
    recalled.zones.remove(2, 1, 4);
    recalled.feel.force[1] = -1;
    recalled.zones.resolve(recalled.feel, true);
    check(recalled.feel.palm[1] == 0 && !recalled.zones.find(2, 1) && recalled.zones.find(2, 0) &&
          recalled.zones.find(2, 4), "baking a subrange preserves the two editable neighbours");
    FeelGenerator::refine(recalled, 3);
    check(recalled.zones.find(2, 12) && !recalled.zones.find(2, 9), "refinement keeps boundaries at the same beats");
    auto blend = Song::blank();
    force.source = -1;
    force.mode = 2;
    GestureGenerator::apply(blend, 4, 0, 8, force);
    const auto curve = blend.feel.force;
    GestureGenerator::apply(blend, 4, 0, 8, force);
    check(curve == blend.feel.force, "recalling Add does not add twice");
}

int main()
{
    editable_regions();
    intentions();
    pick_lane();
    curve();
    lanes_play();
    saved();
    generators();
    preset_change();
    past_the_end();
    copied_with_notes();
    std::printf("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
