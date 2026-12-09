// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// A note's performance does not depend on notes elsewhere (issue of a user, 09/12/2026, GRM Guitar 0.7.0: adding or
// removing a Slide changed the attack, volume and timbre of the notes before it, with Human Feel on). The human
// player draws at random (timing, force, the player's own signature); each draw belongs to its own note or stroke,
// not to a sequence the other notes shift: the same seed plays the same notes the same way wherever others are
// written, and the notes before an added one cannot change at all.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "../core/performance.hpp"
#include "support/rigs.hpp"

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

static RollNote note(int string, int fret, double start, double length, int attack = RollNote::picked)
{
    RollNote n;
    n.string = string;
    n.fret = fret;
    n.start = start;
    n.length = length;
    n.attack = attack;
    return n;
}

// two strings, power chords on every beat (a note on each of the low strings)
static Song power_chords(int bars = 2)
{
    Song s;
    s.bars = bars;
    s.tempo = 120.0;
    for (int beat = 0; beat < 4 * bars; ++beat)
    {
        s.notes.push_back(note(0, 5, beat, 0.5));
        s.notes.push_back(note(1, 7, beat, 0.5));
    }
    s.sort();
    return s;
}

static std::unique_ptr<Performance> compile(const Song &song, const std::shared_ptr<const Model> &model, unsigned seed = 7)
{
    Compiler c;
    CompileOptions o;
    o.tempo = song.tempo;
    o.seed = seed;
    return c.compile(song, model, o);
}

// how the events of `string` (every string: -1) before `until` beats were played: when, how hard, how fast, where on
// the string, how long
static std::vector<double> before(const Performance &p, double until, int string = -1)
{
    std::vector<double> out;
    for (const auto &e : p.events)
        if (e.beat < until - 1e-9 && (string < 0 || e.string == string))
        {
            out.insert(out.end(), {e.beat, (double)e.string, (double)e.type, e.pluck.gain, e.pluck.tau, e.pluck.pluck, e.pluck.press,
                                   e.pluck.up ? 1.0 : 0.0, e.extra, e.cents, e.seconds});
        }
    return out;
}

static constexpr size_t COLUMNS = 11; // what before() writes for one event

// same, or the first event that differs (to see what moved)
static bool same(const std::vector<double> &a, const std::vector<double> &b, bool say = true)
{
    if (a.size() != b.size())
    {
        if (say)
            std::printf("      %zu events against %zu\n", a.size() / COLUMNS, b.size() / COLUMNS);
        return false;
    }
    for (size_t k = 0; k < a.size(); ++k)
        if (a[k] != b[k])
        {
            const size_t row = k / COLUMNS * COLUMNS;
            if (say)
                std::printf("      event %zu differs (column %zu): beat %.4f string %.0f type %.0f\n", k / COLUMNS, k - row, a[row], a[row + 1], a[row + 2]);
            return false;
        }
    return true;
}

// the dice: a draw belongs to its seed, purpose, beat and string, whatever was drawn before
static void dice_behave()
{
    const Dice a(7), b(8);
    using P = Dice::Purpose;
    check(a.normal(P::squeeze, 960, 2) == a.normal(P::squeeze, 960, 2), "dice: the same key gives the same draw, asked again");
    const double first = a.normal(P::squeeze, 960, 2);
    for (int k = 0; k < 100; ++k)
        (void)a.normal(P::pinch_delay, k, k % 6);
    check(a.normal(P::squeeze, 960, 2) == first, "dice: draws made in between change nothing");
    check(a.normal(P::squeeze, 960, 2) != a.normal(P::squeeze, 960, 3) && a.normal(P::squeeze, 960, 2) != a.normal(P::squeeze, 1920, 2) &&
              a.normal(P::squeeze, 960, 2) != a.normal(P::pinch_force, 960, 2) && a.normal(P::squeeze, 960, 2) != b.normal(P::squeeze, 960, 2),
          "dice: another string, beat, purpose or seed gives another draw");

    double sum = 0.0, sum2 = 0.0, low = 1.0, high = 0.0;
    const int count = 20000;
    for (int k = 0; k < count; ++k)
    {
        const double g = a.normal(P::land_time, k * 120L, k % 6);
        sum += g;
        sum2 += g * g;
        const double u = a.uniform(P::miss, k * 120L, k % 6);
        low = std::min(low, u);
        high = std::max(high, u);
    }
    const double mean = sum / count, sd = std::sqrt(sum2 / count - mean * mean);
    check(std::abs(mean) < 0.03 && std::abs(sd - 1.0) < 0.03, "dice: the normal draws have mean 0 and deviation 1");
    check(low >= 0.0 && high < 1.0 && low < 0.01 && high > 0.99, "dice: the uniform draws fill [0, 1)");
    std::size_t picked[3] = {0, 0, 0};
    for (int k = 0; k < 3000; ++k)
        ++picked[a.pick(P::choke_pick, k, 0, 3)];
    check(picked[0] > 800 && picked[1] > 800 && picked[2] > 800, "dice: a pick reaches every choice");
}

int main()
{
    dice_behave();

    auto settings = rigs::named("pickup");
    settings.human = true;
    settings.human_amount = 1.0;
    auto model = std::make_shared<Model>();
    model->solve(settings, 48000.0, nullptr, true);

    const Song plain = power_chords();
    const auto base = compile(plain, model);
    check(!before(*base, 6.5).empty(), "the power chords play");
    check(same(before(*base, 6.5), before(*compile(plain, model), 6.5)), "the same song, the same seed: the same performance");
    check(!same(before(*base, 6.5), before(*compile(plain, model, 8), 6.5), false), "another seed: another player (Human Feel is on)");

    // a slide added on the low string, over the note one beat before it: the other string plays as it did, and so does
    // that string before the note the slide takes over (that note's own stroke is ahead of the slide's first fret)
    for (double at : {1.5, 3.5, 6.5})
    {
        Song with = plain;
        with.notes.push_back(note(0, 9, at, 0.25, RollNote::slide));
        with.sort();
        const auto slid = compile(with, model);
        char text[160];
        std::snprintf(text, sizeof text, "a slide added at beat %.1f: the other string is as it was", at);
        check(same(before(*base, at, 1), before(*slid, at, 1)), text);
        std::snprintf(text, sizeof text, "a slide added at beat %.1f: the notes before the one it takes over are as they were", at);
        check(same(before(*base, at - 0.6, 0), before(*slid, at - 0.6, 0)), text);
        if (at + 1.5 > 7.0) // no stroke left after it
            continue;
        std::snprintf(text, sizeof text, "a slide added at beat %.1f: the strokes of the notes after it keep their force", at);
        std::vector<double> a, b;
        for (const auto &e : base->events)
            if (e.type == EventType::pluck && e.beat >= at + 1.5 && e.string == 1)
                a.push_back(e.pluck.gain);
        for (const auto &e : slid->events)
            if (e.type == EventType::pluck && e.beat >= at + 1.5 && e.string == 1)
                b.push_back(e.pluck.gain);
        check(!a.empty() && same(a, b), text);
    }

    // a note added to a chord (no new stroke of the arm), or taken from one: the strokes before it are as they were
    {
        Song with = plain;
        with.notes.push_back(note(3, 5, 6.0, 0.5));
        with.sort();
        check(same(before(*base, 5.9), before(*compile(with, model), 5.9)), "a note added to the chord at beat 6: the strokes before it are as they were");
        Song without = plain;
        without.notes.erase(without.notes.begin() + 15);
        check(same(before(*base, 6.9), before(*compile(without, model), 6.9)), "a note taken from the chord at beat 7: the strokes before it are as they were");
    }

    // a stroke added far on: the arm's network solves the strokes in windows of 32, the first window plays as it did
    {
        const Song long_song = power_chords(12);
        const auto far_base = compile(long_song, model);
        Song with = long_song;
        with.notes.push_back(note(3, 5, 47.5, 0.25));
        with.sort();
        check(same(before(*far_base, 28.0), before(*compile(with, model), 28.0)), "a note added at beat 47.5: the strokes of beats 0 to 28 are as they were");
    }

    std::printf("%d / %d checks passed\n", checks - failures, checks);
    return failures == 0 ? 0 : 1;
}
