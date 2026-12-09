// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// The guitar's circuit (GuitarCircuit): the pickups, the volume and tone pots, the cable and the amplifier's input.
// The sampled circuit against the same circuit solved by hand (nodal analysis, complex admittances) at any knob
// setting and with two pickups in parallel; what the knobs do (the tone darkens, the volume lowers the level and the
// highs first, 0 is silence); a pot at its end stop does not ring at Nyquist; in the engine, a note heard through the
// pickup with the tone down.
#include <cmath>
#include <complex>
#include <cstdio>
#include <vector>

#include "../core/guitar_circuit.hpp"
#include "../core/offline_renderer.hpp"
#include "support/rigs.hpp"

using namespace grmg;
using cplx = std::complex<double>;

static int failures = 0, checks = 0;
static void ok(const char *name, bool pass)
{
    ++checks;
    if (!pass)
    {
        ++failures;
        std::printf("FAIL %s\n", name);
    }
}

static const double SR = 48000.0;

static double db(double x) { return 20.0 * std::log10(std::max(x, 1e-30)); }

// the guitar of a pickup `type` alone (the one of sensor 1), or of an HSS selector's pickups `on`
static models::GuitarWiring wired(int bridge_type, std::array<bool, 3> on = {true, false, false})
{
    models::Settings s;
    s.sensor = 3;
    s.pickup_bridge_type = bridge_type;
    s.pickup_bridge_on = on[0];
    s.pickup_middle_on = on[1];
    s.pickup_neck_on = on[2];
    Model m;
    m.s = s;
    m.solve_pickup();
    return m.wiring;
}

// the circuit solved by hand at f: the voltage at the amplifier's input over pickup slot `k`'s voltage, the other
// pickups connected and silent. Nodes A (volume pot's top), T (tone capacitor), B (wiper): Y v = i.
static cplx by_hand(const models::GuitarWiring &w, const models::GuitarKnobs &knobs, int k, double f)
{
    const cplx jw(0.0, 2.0 * PI * f);
    const double volume = GuitarCircuit::taper(knobs.volume / 10.0), tone = GuitarCircuit::taper(knobs.tone / 10.0);
    const double R2 = w.volume_pot * volume + POT_END_OHM, R1 = w.volume_pot * (1.0 - volume) + POT_END_OHM;
    const double Rt = w.tone_pot * tone + POT_END_OHM;
    cplx yA = 0.0, source = 0.0;
    for (int j = 0; j < 3; ++j)
    {
        if (!w.on[(size_t)j])
            continue;
        const auto &c = w.coils[(size_t)j];
        const cplx y = 1.0 / (c.R + jw * c.L);
        yA += y + jw * c.C;
        if (j == k)
            source = y; // a voltage source behind its coil: its Norton current
    }
    const cplx g1 = 1.0 / R1, gt = 1.0 / Rt, yT = jw * w.tone_cap, yB = jw * w.cable + 1.0 / R2 + 1.0 / w.amp_input;
    // T eliminated: vT = gt vA / (gt + yT); then A and B
    const cplx yTone = gt * yT / (gt + yT);
    const cplx a11 = yA + g1 + yTone, a12 = -g1, a21 = -g1, a22 = g1 + yB;
    const cplx det = a11 * a22 - a12 * a21;
    return -a21 * source / det; // vB for a unit source
}

// the sampled circuit's gain at f for slot `k` (a steady sine, its level over the last part)
static double sampled(const models::GuitarWiring &w, const models::GuitarKnobs &knobs, int k, double f)
{
    GuitarCircuit circuit;
    circuit.set(w, knobs, SR);
    const int total = (int)(0.25 * SR), from = total / 2;
    double re = 0.0, im = 0.0;
    std::array<double, 3> e{};
    for (int i = 0; i < total; ++i)
    {
        e[(size_t)k] = std::sin(2.0 * PI * f * i / SR);
        const double y = circuit.process(e);
        if (i >= from)
        {
            re += y * std::cos(2.0 * PI * f * i / SR);
            im += y * std::sin(2.0 * PI * f * i / SR);
        }
    }
    return 2.0 * std::hypot(re, im) / (double)(total - from);
}

static void against_hand()
{
    struct Case
    {
        const char *name;
        models::GuitarWiring w;
        models::GuitarKnobs knobs;
        int k;
    };
    const Case cases[] = {
        {"hot humbucker, knobs full up", wired(1), {10.0, 10.0}, 0},
        {"hot humbucker, volume 6, tone 3", wired(1), {6.0, 3.0}, 0},
        {"single coil, tone 0", wired(0), {10.0, 0.0}, 0},
        {"bridge and middle in parallel, the middle heard", wired(0, {true, true, false}), {8.0, 7.0}, 1},
    };
    for (const auto &c : cases)
    {
        double worst = 0.0;
        for (double f : {80.0, 250.0, 700.0, 1500.0, 2500.0, 4000.0, 6000.0})
            worst = std::max(worst, std::abs(db(sampled(c.w, c.knobs, c.k, f)) - db(std::abs(by_hand(c.w, c.knobs, c.k, f)))));
        std::printf("  %s: at most %.2f dB from the circuit solved by hand (80 Hz to 6 kHz)\n", c.name, worst);
        ok(c.name, worst < 0.3);
    }
}

static void knobs()
{
    const auto w = wired(1);
    auto gain = [&](models::GuitarKnobs k, double f) { return db(std::abs(by_hand(w, k, 0, f))); };
    // the tone down: the highs go, the pickup's resonance moves down into the capacitor
    const double bright = gain({10, 10}, 3000.0), dark = gain({10, 0}, 3000.0);
    double peak_f = 0.0, peak = -1e9;
    for (double f = 200.0; f < 6000.0; f *= 1.02)
        if (gain({10, 0}, f) > peak)
        {
            peak = gain({10, 0}, f);
            peak_f = f;
        }
    std::printf("  hot humbucker at 3 kHz: tone 10 %.1f dB, tone 0 %.1f dB; tone 0 rings at %.0f Hz\n", bright, dark, peak_f);
    ok("the tone down takes the highs", bright - dark > 15.0);
    ok("the tone down rings lower, darker", peak_f < 1000.0);
    // the volume: half way an audio taper leaves a tenth of the pot below the wiper. Turned down a little, the pot's
    // upper half in series damps the pickup's resonance (its presence, near 2 kHz on a hot humbucker) before the level
    const double full_low = gain({10, 10}, 200.0), half_low = gain({5, 10}, 200.0);
    const double peak_full = gain({10, 10}, 2000.0) - full_low, peak_seven = gain({7, 10}, 2000.0) - gain({7, 10}, 200.0);
    std::printf("  volume 5: %.1f dB at 200 Hz; 2 kHz over 200 Hz: %+.1f dB at 10, %+.1f dB at 7\n", half_low - full_low, peak_full, peak_seven);
    ok("half way, the volume is well down", half_low - full_low < -12.0 && half_low - full_low > -30.0);
    ok("the volume turned down takes the pickup's presence first", peak_seven < peak_full - 3.0);
    ok("the volume at 0 is silence", gain({0, 10}, 1000.0) - gain({10, 10}, 1000.0) < -80.0);
    ok("the taper is an audio one", std::abs(GuitarCircuit::taper(0.5) - POT_TAPER_HALF) < 1e-12 && GuitarCircuit::taper(1.0) == 1.0);
}

static void end_stop()
{
    // knobs full up: the volume pot's end stop (ohms) against the picofarads, a pole far above Nyquist. A step in: it
    // must settle, not ring from one sample to the next
    GuitarCircuit circuit;
    circuit.set(wired(1), {10.0, 10.0}, SR);
    std::vector<double> y;
    for (int i = 0; i < (int)(0.02 * SR); ++i)
        y.push_back(circuit.process({1.0, 0.0, 0.0}));
    // what is left after 10 ms is the tone capacitor's slow charge, smooth: its second difference is tiny, a pole
    // ringing at Nyquist would flip sign from sample to sample
    double wobble = 0.0;
    for (size_t i = (size_t)(0.01 * SR); i + 1 < y.size(); ++i)
        wobble = std::max(wobble, std::abs(y[i + 1] - 2.0 * y[i] + y[i - 1]));
    std::printf("  a step, 10 ms on: second difference at most %.2e (settled near %.3f)\n", wobble, y.back());
    ok("a pot at its end stop does not ring", wobble < 1e-7 && std::isfinite(y.back()));
}

static void engine()
{
    // an open low E heard through a hot humbucker, the amplifier off: the tone down, the highs of the note go
    auto s = rigs::named("clean");
    s.amp.on = false;
    s.pickup_type = 1;
    s.human = false;
    Song song;
    song.bars = 1;
    song.tempo = 60.0;
    models::RollNote note;
    note.string = 0;
    note.fret = 0;
    note.length = 2.0;
    song.notes.push_back(note);
    OfflineRenderer renderer(s, SR);
    auto highs = [&](double tone)
    {
        renderer.knobs.tone = tone;
        const auto take = renderer.render_song(song, 7, 0.0);
        // the energy above 2 kHz (four one-pole high-passes: the low E's fundamental, far louder, kept out)
        const double a = std::exp(-2.0 * PI * 2000.0 / SR);
        std::vector<double> x(take.pickup.begin(), take.pickup.end());
        for (int pass = 0; pass < 4; ++pass)
        {
            double prev_x = 0.0, prev_y = 0.0;
            for (auto &v : x)
            {
                const double y = a * (prev_y + v - prev_x);
                prev_x = v;
                prev_y = y;
                v = y;
            }
        }
        double e = 0.0;
        for (double v : x)
            e += v * v;
        return 10.0 * std::log10(e + 1e-30);
    };
    const double bright = highs(10.0), dark = highs(0.0);
    std::printf("  low E through the pickup, energy above 2 kHz: tone 10 %.1f dB, tone 0 %.1f dB\n", bright, dark);
    ok("in the engine, the tone knob darkens the pickup", bright - dark > 10.0);
}

int main()
{
    against_hand();
    knobs();
    end_stop();
    engine();
    std::printf("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
