// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// Renders the reference djent riff (G# tuning, 770 mm, 11-49, HSS bridge + neck, the player of examples/) through
// the internal metal rig, to compare with a real chain (tools/ltas_compare.py reference.wav render.wav...).
// Build (after vcvars64.bat): cl /std:c++17 /O2 /fp:fast /arch:AVX2 /EHsc /I. /Ibuild/_deps/cppgrm-src tools/djent_probe.cpp
// Usage: djent_probe out.wav [gain] [drive_on] [cab] [mic] [voicing]
#include <cstdio>
#include <cstdlib>
#include <string>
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
    // key=value: gain bass middle treble presence resonance master voicing drive_on od_drive od_tone od_level cab mic
    for (int a = 2; a < argc; ++a)
    {
        const std::string arg = argv[a];
        const auto eq = arg.find('=');
        if (eq == std::string::npos)
            continue;
        const std::string k = arg.substr(0, eq);
        const double v = std::atof(arg.c_str() + eq + 1);
        auto &l = s.amp.lead;
        if (k == "gain") l.gain = v;
        else if (k == "bass") l.bass = v;
        else if (k == "middle") l.middle = v;
        else if (k == "treble") l.treble = v;
        else if (k == "presence") l.presence = v;
        else if (k == "resonance") l.resonance = v;
        else if (k == "master") l.master = v;
        else if (k == "voicing") l.voicing = (int)v;
        else if (k == "drive_on") s.amp.drive.on = v != 0.0;
        else if (k == "od_drive") s.amp.drive.drive = v;
        else if (k == "od_tone") s.amp.drive.tone = v;
        else if (k == "od_level") s.amp.drive.level = v;
        else if (k == "cab") s.amp.cabinet.kind = (int)v;
        else if (k == "mic") s.amp.cabinet.mic = v;
    }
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
    const std::string path = argc > 1 ? argv[1] : "djent_probe.wav";
    wav::write_mono(path, out, (int)sr);
    // the cabinet's response it played through, to take it out of the render (what the amplifier gave it)
    const auto &fir = r.model().amp.cabinet.fir;
    wav::write_mono(path.substr(0, path.size() - 4) + "_cab.wav", std::vector<double>(fir.begin(), fir.end()), (int)sr);
    return 0;
}
