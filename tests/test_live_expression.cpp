// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// Playing live with expression (03/12/2026, user stories: "a hammer-on effect triggered by velocity and pitch
// bend/slide effects during live play", "key switches for different play styles"). A soft key over one held note
// is a hammer-on or a pull-off on its string (a chord stays a chord); releasing it lifts the finger back (a trill);
// the Slide keyswitch slides fret by fret; the pitch wheel only raises the notes held, as far as the finger reaches;
// the modulation wheel rocks them; the Dead and Palm keyswitches damp what is struck.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <set>
#include <vector>

#include "../core/engine.hpp"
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

static const double SR = 48000.0;

// the engine plays `seconds`; `each` runs every 32 samples (what the hand shows)
template <class Each>
static std::vector<double> play(Engine &e, double seconds, Each each)
{
    std::vector<float> block(32);
    std::vector<double> out;
    const Transport idle;
    for (size_t t = 0; t < (size_t)(seconds * SR); t += 32)
    {
        e.render(block.data(), 32, idle);
        out.insert(out.end(), block.begin(), block.end());
        each();
    }
    return out;
}
static std::vector<double> play(Engine &e, double seconds)
{
    return play(e, seconds, [] {});
}

static double rms(const std::vector<double> &y, double a, double b)
{
    double s = 0.0;
    const size_t i0 = (size_t)(a * SR), i1 = std::min(y.size(), (size_t)(b * SR));
    for (size_t i = i0; i < i1; ++i)
        s += y[i] * y[i];
    return std::sqrt(s / (double)std::max<size_t>(1, i1 - i0));
}

static std::unique_ptr<Engine> engine_for(const Model &m)
{
    auto e = std::make_unique<Engine>(); // on the heap: an engine is too large for a stack
    e->prepare(SR);
    e->set_model(&m);
    return e;
}

int main()
{
    Model m;
    m.solve(rigs::named("lead"), SR, nullptr, true);
    const int E = m.open_midi(0), LOW = 6; // the low E, and its channel when each channel is a string

    // ---- keyswitches: below any guitar, they choose a style and play nothing
    {
        auto e = engine_for(m);
        e->note_on(KEYSWITCH_FIRST + 3, 0.8);
        check(e->live_style() == LiveHand::Style::legato, "C#-1 + 2 (D#-1): the Legato style");
        const auto y = play(*e, 0.1);
        check(rms(y, 0.0, 0.1) == 0.0, "a keyswitch plays no note");
        e->note_on(KEYSWITCH_FIRST, 0.8);
        check(e->live_style() == LiveHand::Style::sustain, "C-1: back to Sustain");
    }

    // ---- a soft key over one held note: a hammer-on on its string; released, the finger lifts back (a trill). The
    // low E's first four frets are nowhere else on the neck
    {
        auto e = engine_for(m);
        e->note_on(E + 1, 0.8);
        play(*e, 0.2);
        e->note_on(E + 3, 0.2);
        play(*e, 0.05);
        int others = 0;
        for (int i = 1; i < NUM_STRINGS; ++i)
            others += e->shown_level[(size_t)i].load() > 1e-3f;
        check(e->shown_fret[0].load() == 3 && others == 0, "a soft key over a held note: hammered on its string");
        check(e->holds_midi_note(1, E + 1) && e->holds_midi_note(1, E + 3), "both keys are held");
        e->note_off(E + 3, 1);
        play(*e, 0.05);
        const auto y = play(*e, 0.2);
        check(e->shown_fret[0].load() == 1 && rms(y, 0.0, 0.2) > 0.0, "released, the finger lifts back: a pull-off to the held note");
        e->note_off(E + 1, 1);
        const auto after = play(*e, 0.6);
        check(rms(after, 0.4, 0.6) < 0.1 * rms(y, 0.0, 0.2), "the last key released: the note ends");
    }

    // ---- played hard, a key over a held note is struck on its own string; a soft chord stays a chord (E + 7 is the
    // A string's 2nd fret)
    {
        auto e = engine_for(m);
        e->note_on(E + 1, 0.8);
        play(*e, 0.2);
        e->note_on(E + 7, 0.8);
        play(*e, 0.02);
        check(e->shown_fret[0].load() == 1 && e->shown_fret[1].load() == 2, "a hard key over a held note is struck on its own string");
        auto c = engine_for(m);
        c->note_on(E + 1, 0.2);
        play(*c, 0.005);
        c->note_on(E + 7, 0.2);
        play(*c, 0.02);
        check(c->shown_fret[0].load() == 1 && c->shown_fret[1].load() == 2, "a soft chord: each note on its own string");
    }

    // ---- the Slide style: the finger slides fret by fret, up to the note (Channel = string: channel 6, the low E)
    {
        auto e = engine_for(m);
        e->midi_strings = Engine::MidiStrings::channel_per_string;
        e->note_on(KEYSWITCH_FIRST + 4, 0.8, LOW);
        e->note_on(E + 5, 0.8, LOW);
        play(*e, 0.2);
        e->note_on(E + 9, 0.8, LOW);
        std::set<int> passed;
        play(*e, 0.3, [&]
             { passed.insert(e->shown_fret[0].load()); });
        check(passed == std::set<int>({5, 6, 7, 8, 9}), "a live slide from the 5th to the 9th fret passes every fret");
        check(e->shown_fret[0].load() == 9, "it ends on the key's note");
    }

    // ---- the pitch wheel: up to its range, never down, as far as the finger reaches
    {
        auto e = engine_for(m);
        e->midi_strings = Engine::MidiStrings::channel_per_string;
        e->bend_range = 2.0;
        e->note_on(E + 7, 0.8, LOW);
        play(*e, 0.1);
        e->pitch_wheel(LOW, 1.0);
        play(*e, 0.1);
        check(std::abs(e->string_cents(0) - 200.0) < 0.5, "the wheel at its top: up a tone");
        e->pitch_wheel(LOW, -1.0);
        play(*e, 0.1);
        check(std::abs(e->string_cents(0)) < 0.5, "the wheel down: a finger cannot lower the note");
        e->bend_range = 4.0;
        e->pitch_wheel(1, 1.0);
        e->note_on(m.open_midi(5) + 1, 0.8, 1); // the high E at the first fret: the finger's force is the limit
        play(*e, 0.1);
        check(std::abs(e->string_cents(5) - 100.0 * m.bend_reach[5][1]) < 0.5 && m.bend_reach[5][1] < 4.0,
              "a note struck with the wheel up starts bent, as far as the finger reaches");
        e->pitch_wheel(4, 1.0);
        e->note_on(m.open_midi(2), 0.8, 4); // the D string open
        play(*e, 0.1);
        check(e->string_cents(2) == 0.0, "an open string cannot be bent");
    }

    // ---- the modulation wheel: the finger rocks the note above it
    {
        auto e = engine_for(m);
        e->midi_strings = Engine::MidiStrings::channel_per_string;
        e->note_on(E + 7, 0.8, LOW);
        e->mod_wheel(LOW, 1.0);
        double lo = 1e9, hi = -1e9;
        play(*e, 0.4);
        play(*e, 0.6, [&]
             { lo = std::min(lo, e->string_cents(0)); hi = std::max(hi, e->string_cents(0)); });
        std::printf("mod wheel: %.1f .. %.1f cents\n", lo, hi);
        check(lo > -0.5 && std::abs(hi - lo - 100.0 * LIVE_VIBRATO_SEMITONES) < 5.0, "the modulation wheel at its top: a vibrato of a semitone above the note");
        e->mod_wheel(LOW, 0.0);
        play(*e, 0.6);
        check(std::abs(e->string_cents(0)) < 0.5, "the wheel back: the vibrato settles");
    }

    // ---- Dead and Palm: what is struck is damped at once, or under the palm
    {
        auto sustain = engine_for(m), dead = engine_for(m), palm = engine_for(m);
        dead->note_on(KEYSWITCH_FIRST + 2, 0.8);
        palm->note_on(KEYSWITCH_FIRST + 1, 0.8);
        for (auto *e : {sustain.get(), dead.get(), palm.get()})
            e->note_on(E + 1, 0.8);
        const auto s = play(*sustain, 0.6), d = play(*dead, 0.6), p = play(*palm, 0.6);
        std::printf("at 0.3-0.6 s against Sustain: Dead %.1f dB, Palm %.1f dB\n", 20 * std::log10(rms(d, 0.3, 0.6) / rms(s, 0.3, 0.6)),
                    20 * std::log10(rms(p, 0.3, 0.6) / rms(s, 0.3, 0.6)));
        check(rms(d, 0.3, 0.6) < 0.01 * rms(s, 0.3, 0.6), "a dead note does not ring");
        check(rms(p, 0.3, 0.6) < 0.5 * rms(s, 0.3, 0.6), "a palm-muted note dies sooner");
        // the keyswitch comes just before the note: the palm is already down when it is struck, not laid on it after
        check(rms(p, 0.3, 0.6) > 1e-3 * rms(s, 0.3, 0.6), "a palm-muted note still chugs (the palm is not laid twice)");
        check(palm->live_style() == LiveHand::Style::palm, "the Palm style stays until another keyswitch");
    }

    // ---- all notes off releases every key at once
    {
        auto e = engine_for(m);
        e->note_on(E + 1, 0.8);
        play(*e, 0.1);
        e->note_on(E + 3, 0.2);
        e->note_off_channel(1);
        check(!e->holds_midi_note(1, E + 1) && !e->holds_midi_note(1, E + 3), "all notes off: no key held");
    }

    std::printf("%d / %d checks passed\n", checks - failures, checks);
    return failures == 0 ? 0 : 1;
}
