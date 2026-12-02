// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// Renders the reference djent riff (G# tuning, 770 mm, 11-49, HSS bridge + neck, the player of examples/) through
// the internal metal rig, to compare with a real chain (tools/ltas_compare.py reference.wav render.wav...).
// Build (after vcvars64.bat): cl /std:c++17 /O2 /fp:fast /arch:AVX2 /EHsc /I. /Ibuild/_deps/cppgrm-src tools/djent_probe.cpp
// Usage: djent_probe out.wav [gain] [drive_on] [cab] [mic] [voicing]
#include <cstdio>
#include <cstdlib>
#include "core/offline_renderer.hpp"
#include "tests/support/rigs.hpp"
#include "tests/support/wav.hpp"
using namespace grmg;

int main(int argc, char **argv)
{
    const double sr = 48000.0;
    auto s = rigs::named("metal");
    s.open_midi = {32, 37, 42, 47, 51, 56};
    s.string_set = 3; // Nickel 11-49
    s.scale_mm = 770.0;
    s.sensor = 3;
    s.pickup_bridge_on = true;
    s.pickup_neck_on = true;
    s.pickup_bridge_type = 1;
    s.pickup_neck_type = 0;
    s.pickup_height_mm = 2.5;
    s.palm_intensity = 0.47;
    s.human_amount = 1.71;
    s.swing_cm = 15.9;
    s.imperfection = 0.75;
    s.palm_coupling = 0.27;
    if (argc > 2) s.amp.lead.gain = std::atof(argv[2]);
    if (argc > 3) s.amp.drive.on = std::atoi(argv[3]) != 0;
    if (argc > 4) s.amp.cabinet.kind = std::atoi(argv[4]);
    if (argc > 5) s.amp.cabinet.mic = std::atof(argv[5]);
    if (argc > 6) s.amp.lead.voicing = std::atoi(argv[6]);
    models::Voicing v;
    v.angle_down = 40; v.angle_up = 15; v.h_coupling = 0.15; v.h_radiation = 0.30; v.split_cents = 0.0;
    v.action_mm = 1.8; v.fret_bounce = 0.6; v.fret_click = 0.15; v.push_ms = 0.3; v.slip_stick = 0.4; v.scrape = 0.4;
    v.wound_scrape = 3.0; v.glide = 1.0; v.longitudinal = 0.3;

    Song song;
    song.bars = 8;
    song.tempo = 150.0;
    song.notes.clear();
    auto note = [&](int string, int fret, double start, double len)
    { models::RollNote n; n.string = string; n.fret = fret; n.start = start; n.length = len; song.notes.push_back(n); };
    for (int loop = 0; loop < 4; ++loop)
    {
        const double o = loop * 8.0;
        note(0, 0, o + 0.0, 1.5); note(0, 12, o + 1.5, 1.5); note(0, 13, o + 3.0, 1.0);
        note(0, 0, o + 4.0, 1.0); note(3, 3, o + 5.0, 0.5); note(0, 1, o + 5.5, 1.0);
        note(0, 0, o + 6.5, 1.0); note(3, 3, o + 7.5, 0.5);
    }
    OfflineRenderer r(s, sr);
    const auto take = r.render_song(song, 7u, 1.0, v);
    double peak = 0;
    for (double x : take.pickup) peak = std::max(peak, std::abs(x));
    std::vector<double> out(take.pickup.size());
    for (size_t t = 0; t < out.size(); ++t) out[t] = take.pickup[t] / std::max(peak, 1e-9) * 0.9;
    wav::write_mono(argc > 1 ? argv[1] : "djent_probe.wav", out, (int)sr);
    return 0;
}
