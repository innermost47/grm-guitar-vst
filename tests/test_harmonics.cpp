// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// Harmonics (03/12/2026, Anthony: "the pick attack where a finger blocks the string at once, an aggressive sound").
// A finger touching the string on a node of harmonic n lets the modes with a node there ring and kills the others:
// touched over the 12th fret, the octave rings alone; pinched, the pick strikes just before the thumb, which touches
// the node of the harmonic nearest the pick's usual place for a few milliseconds. The roll's text keeps them, the
// keyswitches F-1 (pinched) and F#-1 (harmonic of the octave) play them live.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

#include "../core/engine.hpp"
#include "../core/offline_renderer.hpp"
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

// the amplitude near f from a to b seconds (Goertzel, Hann window)
static double partial(const std::vector<double> &y, double a, double b, double f)
{
    const size_t i0 = (size_t)(a * SR), i1 = std::min(y.size(), (size_t)(b * SR));
    const double w = 2 * PI * f / SR;
    double re = 0.0, im = 0.0;
    for (size_t i = i0; i < i1; ++i)
    {
        const double h = 0.5 - 0.5 * std::cos(2 * PI * (double)(i - i0) / (double)(i1 - i0));
        re += h * y[i] * std::cos(w * (double)i);
        im += h * y[i] * std::sin(w * (double)i);
    }
    return std::hypot(re, im);
}

// the strongest amplitude within +-80 cents of f (the partials of a stiff string run sharp)
static double peak(const std::vector<double> &y, double a, double b, double f)
{
    double top = 0.0;
    for (double c = -80.0; c <= 80.0; c += 2.0)
        top = std::max(top, partial(y, a, b, f * std::pow(2.0, c / 1200.0)));
    return top;
}

static double db(double x) { return 20.0 * std::log10(std::max(x, 1e-30)); }

static RollNote note(int string, int fret, int harmonic = RollNote::no_harmonic, int n = 0)
{
    RollNote r;
    r.string = string;
    r.fret = fret;
    r.start = 0.0;
    r.length = 2.0;
    r.harmonic = harmonic;
    r.harmonic_n = n;
    return r;
}

static Song song_of(const RollNote &n)
{
    Song s;
    s.bars = 1;
    s.tempo = 120.0;
    s.notes = {n};
    return s;
}

// what the string gives to the bridge, the note played alone
static std::vector<double> heard(OfflineRenderer &r, const RollNote &n) { return r.render_song(song_of(n), 1, 0.1).force; }

// the live engine's output, `seconds` long
static std::vector<double> play(Engine &e, double seconds)
{
    std::vector<float> block(256);
    std::vector<double> out;
    const Transport idle;
    for (size_t t = 0; t < (size_t)(seconds * SR); t += 256)
    {
        e.render(block.data(), 256, idle);
        out.insert(out.end(), block.begin(), block.end());
    }
    return out;
}

int main()
{
    const auto settings = rigs::named("lead");
    OfflineRenderer r(settings, SR);
    const Model &m = r.model();
    int rolled = 0; // the harmonic the roll's pinch chose, from the stroke's own pick place

    // ---- the compiler: a touch on the node, with the pick just before it for a pinch
    {
        Compiler c;
        CompileOptions o;
        o.tempo = 120.0;
        auto model = std::make_shared<Model>(m);
        const auto touched = c.compile(song_of(note(3, 0, RollNote::touched, 2)), model, o);
        const auto pinched = c.compile(song_of(note(3, 5, RollNote::pinch)), model, o);
        int on_twelfth = 0, pinch_touch = 0;
        double pick = -1.0, node = -1.0;
        for (const auto &e : touched->events)
            on_twelfth += e.type == EventType::touch && std::abs(e.at - 0.5) < 1e-12 && e.extra == TOUCH_DAMP;
        for (const auto &e : pinched->events)
        {
            if (e.type == EventType::touch)
            {
                ++pinch_touch;
                node = e.at;
            }
            if (e.type == EventType::pluck && e.pluck.kind == Kind::strike)
                pick = e.pluck.pluck;
        }
        std::printf("pinch: pick %.4f, node %.4f, player's place %.4f\n", pick, node, m.s.pluck);
        check(on_twelfth == 1, "a touched octave: one finger over the 12th fret (half the string)");
        rolled = (int)std::lround(1.0 / node);
        check(pinch_touch == 1 && std::abs(node - 1.0 / rolled) < 1e-12 && std::abs(1.0 / rolled - pick) < 0.5 / rolled - 0.5 / (rolled + 1),
              "a pinch: the thumb on the first node of a harmonic, the one nearest where the pick strikes");
        check(pick > 0.0 && pick < node && node - pick < 0.02, "a pinch: the pick strikes just before the thumb");
    }

    // ---- heard, a touched octave: the fundamental (and every odd partial) is gone, the octave rings
    {
        const double f = m.place[3][0].f1;
        const auto plain = heard(r, note(3, 0)), harm = heard(r, note(3, 0, RollNote::touched, 2));
        const double before = db(peak(plain, 0.3, 0.9, 2 * f) / peak(plain, 0.3, 0.9, f));
        const double after = db(peak(harm, 0.3, 0.9, 2 * f) / peak(harm, 0.3, 0.9, f));
        const double third = db(peak(harm, 0.3, 0.9, 3 * f) / peak(harm, 0.3, 0.9, 2 * f));
        std::printf("touched octave: octave over fundamental %.1f dB (plain %.1f dB), 3rd partial %.1f dB under it\n", after, before, third);
        check(after - before > 30.0, "a touched octave: the fundamental dies against the octave");
        check(third < -20.0, "a touched octave: the odd partials die too");
        check(db(peak(harm, 0.3, 0.9, 2 * f)) > db(peak(plain, 0.3, 0.9, 2 * f)) - 12.0, "the octave still rings");
    }

    // ---- heard, a pinched harmonic: harmonic n stands over the note, far more than on a plain stroke
    {
        const double f = m.place[3][5].f1;
        const int n = rolled;
        const auto plain = heard(r, note(3, 5)), pinch = heard(r, note(3, 5, RollNote::pinch));
        const double before = db(peak(plain, 0.2, 0.8, n * f) / peak(plain, 0.2, 0.8, f));
        const double after = db(peak(pinch, 0.2, 0.8, n * f) / peak(pinch, 0.2, 0.8, f));
        std::printf("pinched harmonic %d: over the fundamental %.1f dB (plain %.1f dB)\n", n, after, before);
        check(after - before > 30.0 && after > 0.0, "a pinched harmonic: harmonic n rises over the note itself");
    }

    // ---- live: F-1 pinches, F#-1 plays the harmonic of the octave (the key's pitch, over the 12th fret an octave
    // below); a plain key for comparison. Played on the D string (channel 4 when each channel is a string)
    {
        const int D = m.open_midi(2), CH = 4;
        auto run = [&](int keyswitch, int key)
        {
            auto e = std::make_unique<Engine>(); // on the heap: an engine is too large for a stack
            e->prepare(SR);
            e->set_model(&m);
            e->midi_strings = Engine::MidiStrings::channel_per_string;
            if (keyswitch >= 0)
                e->note_on(keyswitch, 0.8, CH);
            e->note_on(key, 0.8, CH);
            play(*e, 0.02);
            const int fret = e->shown_fret[2].load();
            return std::make_pair(fret, play(*e, 0.8));
        };
        auto pinched = std::make_unique<Engine>();
        pinched->prepare(SR);
        pinched->set_model(&m);
        pinched->note_on(KEYSWITCH_FIRST + 5, 0.8);
        check(pinched->live_style() == LiveHand::Style::pinch, "F-1: the Pinched harmonic style");
        const double f = m.place[2][5].f1;
        const auto plain = run(-1, D + 5), pinch = run(KEYSWITCH_FIRST + 5, D + 5);
        const int n = Harmonics::nearest(m.s.pluck, PINCH_MAX_N);
        const double before = db(peak(plain.second, 0.2, 0.7, n * f) / peak(plain.second, 0.2, 0.7, f));
        const double after = db(peak(pinch.second, 0.2, 0.7, n * f) / peak(pinch.second, 0.2, 0.7, f));
        std::printf("live pinch: harmonic %d over the fundamental %.1f dB (plain %.1f dB)\n", n, after, before);
        check(pinch.first == 5 && after - before > 20.0, "a pinched key: its harmonic screams over the note");
        const double g = m.place[2][2].f1;
        const auto octave = run(KEYSWITCH_FIRST + 6, D + 14), low = run(-1, D + 2);
        const double plain_ratio = db(peak(low.second, 0.2, 0.7, 2 * g) / peak(low.second, 0.2, 0.7, g));
        const double harm_ratio = db(peak(octave.second, 0.2, 0.7, 2 * g) / peak(octave.second, 0.2, 0.7, g));
        std::printf("live harmonic: octave over the fundamental %.1f dB (plain %.1f dB)\n", harm_ratio, plain_ratio);
        check(octave.first == 2, "F#-1: the key's note is played an octave below, at the 2nd fret");
        check(harm_ratio - plain_ratio > 20.0, "F#-1: what sounds is the octave, the key's pitch");
    }

    // ---- the roll's text keeps a harmonic; older songs open without one
    {
        Song s = song_of(note(3, 7, RollNote::pinch, 5));
        Song back;
        check(back.from_text(s.to_text()) && back.notes.size() == 1 && back.notes[0].harmonic == RollNote::pinch &&
                  back.notes[0].harmonic_n == 5,
              "a pinched harmonic and its rank read back");
        Song touched = song_of(note(2, 0, RollNote::touched, 3));
        Song touched_back;
        check(touched_back.from_text(touched.to_text()) && touched_back.notes[0].harmonic == RollNote::touched &&
                  touched_back.notes[0].harmonic_n == 3,
              "a touched harmonic reads back");
        // a vibrato written before harmonics existed: no harmonic fields after it
        Song old;
        check(old.from_text("grm-guitar-roll 1\nbars 1 4 100\nnote 2 3 0 1 0.8 0 0 0 0 0.25 0\n") && old.notes.size() == 1 &&
                  old.notes[0].harmonic == RollNote::no_harmonic && std::abs(old.notes[0].vibrato - 0.25) < 1e-9,
              "a song saved before harmonics reads with none");
    }

    std::printf("%d / %d checks passed\n", checks - failures, checks);
    return failures == 0 ? 0 : 1;
}
