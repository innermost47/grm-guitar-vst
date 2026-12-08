// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// A fretted note is sharp (FrettedIntonation): Varieschi & Gower's measurements reproduced, a guitar set up with its
// 12th fret in tune, the first frets left a little sharp, a harder squeeze sharper; then the engine: a fretted note
// sounds where the model says, and the human player's finger never squeezes twice alike.
#include <cmath>
#include <cstdio>
#include <vector>

#include "../core/fretted_intonation.hpp"
#include "../core/offline_renderer.hpp"
#include "support/rigs.hpp"
#include "timbre/partial_tracker.hpp"

using namespace grmg;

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

static void measured()
{
    // Varieschi & Gower 2010, Table II: string 1 (C3, steel, T = 5.16e6 dyn, R = 130) on a classical fingerboard
    // (645 mm, frets 1.3 mm high), nut 1.5 mm over the frets, no saddle height, pressed halfway between the frets,
    // uncompensated: the cents each fret sounds over the tempered note
    const double table[20] = {64.3, 43.3, 39.2, 37.3, 36.6, 34.8, 38.3, 36.7, 36.2, 32.5,
                              37.5, 30.9, 29.6, 28.5, 22.9, 27.1, 20.6, 16.5, 20.2, 14.3};
    const double L = 0.645, T = 51.6, gain = 2.0 * 130.0; // R = (dnu / nu) / (dL / L) = gain / 2
    FrettedIntonation::Setup g;
    g.nut = 1.5e-3;
    g.saddle = 0.0;
    g.fret = 1.3e-3;
    double sum = 0.0;
    for (int fret = 1; fret <= 20; ++fret)
    {
        const double X = L * std::pow(2.0, -fret / 12.0), gap = X * (std::pow(2.0, 1.0 / 12.0) - 1.0);
        const double c = FrettedIntonation::cents_of(FrettedIntonation::stretch(L, fret, T, FRET_FINGER_FORCE, 0.5 * gap, g), gain);
        sum += (c - table[fret - 1]) * (c - table[fret - 1]);
    }
    const double rms = std::sqrt(sum / 20.0);
    std::printf("  Varieschi & Gower's 20 frets: %.1f cents RMS from the measurements\n", rms);
    ok("the pressed string reproduces the measured sharpening", rms < 4.5);
}

static void set_up()
{
    // a 10s high E (EA of a 0.254 mm core over its tension) on a 648 mm scale, 1.8 mm over the 12th fret
    const double L = 0.648, T = 72.0, gain = STRETCH_SHARE * E_STEEL * PI * 0.254e-3 * 0.254e-3 / 4.0 / T, action = 1.8e-3;
    // the usual player (the default hand): the guitar is set up for that force, not for Varieschi & Gower's rig
    const double usual = models::Settings().fretting_pressure;
    ok("the default hand presses with the usual force", usual == FRET_USUAL_PRESS);
    const double f1 = FrettedIntonation::cents(L, 1, T, gain, action, usual), f3 = FrettedIntonation::cents(L, 3, T, gain, action, usual);
    const double f12 = FrettedIntonation::cents(L, 12, T, gain, action, usual), f19 = FrettedIntonation::cents(L, 19, T, gain, action, usual);
    std::printf("  high E set up: fret 1 %+.1f, 3 %+.1f, 12 %+.1f, 19 %+.1f cents\n", f1, f3, f12, f19);
    ok("the luthier's setback puts the 12th fret in tune under the usual force", std::abs(f12) < 0.1);
    ok("the first frets stay a little sharp (the nut is not compensated)", f1 > 1.0 && f1 < 20.0 && f3 > 0.0 && f3 < f1);
    ok("no fret is far out of tune on a set-up guitar", std::abs(f19) < 10.0);
    const double hard = FrettedIntonation::cents(L, 5, T, gain, action, 1.5 * usual), soft = FrettedIntonation::cents(L, 5, T, gain, action, 0.6 * usual);
    std::printf("  fret 5: soft squeeze %+.1f, hard %+.1f cents\n", soft, hard);
    ok("a harder squeeze is sharper", hard > soft + 1.0);
    ok("an open string is not touched", FrettedIntonation::cents(L, 0, T, gain, action, 2.0) == 0.0);
    ok("a string with no fret under it is not touched", FrettedIntonation::cents(L, 5, T, gain, 0.0, 1.0) == 0.0);
}

// `string` at `fret`, struck alone: the pitch it settles to over the tempered note (cents)
static double sounding_cents(int string, int fret, double action_mm)
{
    auto s = rigs::named("acoustic");
    s.human = false;
    OfflineRenderer renderer(s, SR);
    Song song;
    song.bars = 1;
    song.tempo = 60.0;
    models::RollNote note;
    note.string = string;
    note.fret = fret;
    note.length = 3.0;
    song.notes.push_back(note);
    models::Voicing voicing;
    voicing.action_mm = action_mm;
    voicing.glide = 0.0; // the tension's own glide aside: only the finger's stretch is left
    const auto take = renderer.render_song(song, 7, 0.0, voicing);
    const auto &pl = renderer.model().place[(size_t)string][(size_t)fret];
    timbre::PartialTracker tracker(SR);
    tracker.track(take.force, pl.f1, pl.f1, 0.3, 2.5);
    return timbre::PartialTracker::cents(tracker.median_frequency(0.5, 2.5), pl.f1);
}

// the body pulls each plane of the string from the frequency its fret sets (the plane across the top far more than
// the one along it): the note that rings on stays near the fret's pitch. It once moved the plane along the top
// instead, the one that rings longest: notes near the body's resonances rang up to 62 cents off (08/12/2026).
static void body()
{
    double worst = 0.0;
    int worst_string = 0, worst_fret = 0;
    for (int string = 0; string < 6; ++string)
        for (int fret : {0, 3, 7})
        {
            const double c = std::abs(sounding_cents(string, fret, 0.0));
            if (c > worst)
            {
                worst = c;
                worst_string = string;
                worst_fret = fret;
            }
        }
    std::printf("  acoustic, 6 strings at frets 0, 3, 7: the ringing note at most %.1f cents from its fret's (string %d, fret %d)\n",
                worst, worst_string, worst_fret);
    ok("the body never pulls a ringing note far from its fret", worst < 15.0);
}

static void engine()
{
    const double voicing_action = models::Voicing().action_mm;
    const auto s = rigs::named("acoustic");
    OfflineRenderer renderer(s, SR);
    const Model &m = renderer.model();
    // the first fret: the nut is not compensated, the stretch is left whole
    const auto &pl = m.place[3][1];
    const double expected = FrettedIntonation::cents(pl.L, 1, pl.T, m.stretch_gain[3], voicing_action / 1000.0, s.fretting_pressure);
    const double heard = sounding_cents(3, 1, voicing_action), flat = sounding_cents(3, 1, 0.0);
    std::printf("  G string, fret 1: the model says %+.2f cents, the engine sounds %+.2f (no frets: %+.2f)\n", expected, heard, flat);
    ok("the engine sounds a fretted note where the model says", std::abs(heard - flat - expected) < 0.5);
    ok("the stretch is heard", expected > 0.5);
}

static void squeeze()
{
    // the human player: every fretted note squeezed differently, around the usual force; the exact one: all alike
    auto s = rigs::named("acoustic");
    s.human = true;
    s.human_amount = 1.0;
    OfflineRenderer renderer(s, SR);
    renderer.render_song(Song::demo(), 7, 0.0);
    std::vector<double> presses;
    for (const auto &e : renderer.performance()->events)
        if (e.type == models::EventType::pluck && e.pluck.fret > 0)
            presses.push_back(std::log10(e.pluck.press));
    double mean = 0.0, sd = 0.0;
    for (double p : presses)
        mean += p / (double)presses.size();
    for (double p : presses)
        sd += (p - mean) * (p - mean) / (double)presses.size();
    sd = std::sqrt(sd);
    std::printf("  human squeeze over %zu fretted notes: mean %+.3f dex, spread %.3f dex\n", presses.size(), mean, sd);
    ok("the human finger squeezes each note differently", presses.size() > 20 && sd > 0.5 * FRET_FORCE_SD && sd < 1.5 * FRET_FORCE_SD);
    ok("around the player's force", std::abs(mean - std::log10(s.fretting_pressure)) < 0.05);
    s.human = false;
    OfflineRenderer exact(s, SR);
    exact.render_song(Song::demo(), 7, 0.0);
    bool alike = true;
    for (const auto &e : exact.performance()->events)
        if (e.type == models::EventType::pluck)
            alike &= e.pluck.press == s.fretting_pressure;
    ok("the exact player squeezes every note alike", alike);
    // a heavy hand (Fretting pressure): every fretted note pressed that much harder, the open strings untouched
    s.fretting_pressure = 2.0 * FRET_USUAL_PRESS;
    OfflineRenderer heavy(s, SR);
    heavy.render_song(Song::demo(), 7, 0.0);
    bool harder = true;
    for (const auto &e : heavy.performance()->events)
        if (e.type == models::EventType::pluck && e.pluck.fret > 0)
            harder &= e.pluck.press == 2.0 * FRET_USUAL_PRESS;
    ok("a heavy hand presses every fretted note harder", harder);
}

int main()
{
    measured();
    set_up();
    body();
    engine();
    squeeze();
    std::printf("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
