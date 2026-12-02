// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// Punch on a guitar's output: the equal-loudness contours it is built on (ISO 226:2003), the stage's balance it
// lends (more lows, the mids where they were), untouched at 0, its compressor (the peaks kept, the body between them
// raised, its release following the tempo).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "../core/loudness.hpp"
#include "../core/output_punch.hpp"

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

static double db(double x) { return 20.0 * std::log10(std::max(x, 1e-30)); }

// a rhythm guitar's envelope: a decaying chord (three partials) struck on each eighth note at `bpm`
static std::vector<float> strums(double bpm, double seconds)
{
    std::vector<float> x((size_t)(seconds * SR));
    const double every = 30.0 / bpm; // an eighth note
    for (size_t t = 0; t < x.size(); ++t)
    {
        const double time = t / SR, since = std::fmod(time, every);
        const double env = std::exp(-since / 0.08) * 0.8 + 0.1;
        x[t] = (float)(0.3 * env * (std::sin(2 * PI * 110 * time) + 0.6 * std::sin(2 * PI * 220 * time) + 0.4 * std::sin(2 * PI * 660 * time)));
    }
    return x;
}

static void levels(const std::vector<float> &x, size_t from, double &peak, double &rms)
{
    peak = 0.0;
    rms = 0.0;
    for (size_t t = from; t < x.size(); ++t)
    {
        peak = std::max(peak, (double)std::abs(x[t]));
        rms += (double)x[t] * x[t];
    }
    rms = std::sqrt(rms / (double)(x.size() - from));
}

int main()
{
    // ---- ISO 226:2003: a 1 kHz tone is as loud as its own level, a low one needs more, more so when quiet
    {
        double worst = 0.0;
        for (double phon = 20.0; phon <= 90.0; phon += 10.0)
            worst = std::max(worst, std::abs(iso226_spl(1000.0, phon) - phon));
        std::printf("     ISO 226: at 1 kHz the contours stay within %.2f dB of their phons\n", worst);
        ok("ISO 226: at 1 kHz a contour's level is its loudness", worst < 0.6);
        const double quiet = iso226_spl(63.0, 40.0) - 40.0, loud = iso226_spl(63.0, 90.0) - 90.0;
        std::printf("     ISO 226: 63 Hz needs %+.1f dB at 40 phon, %+.1f dB at 90 phon\n", quiet, loud);
        ok("ISO 226: the ear hears the lows better the louder it plays", quiet > loud + 10.0);
    }

    // ---- the stage's balance at a mix's level: more lows, the mids and the presence as they were
    {
        const auto m = punch_network(1.0, SR);
        const double low = loudness_lift(63.0, PUNCH_LISTEN_PHON, m.stage_phon), mid = loudness_lift(1000.0, PUNCH_LISTEN_PHON, m.stage_phon);
        const double presence = loudness_lift(3150.0, PUNCH_LISTEN_PHON, m.stage_phon);
        std::printf("     punch at full: played at %.0f phon, lift %+.1f dB at 63 Hz, %+.1f at 1 kHz, %+.1f at 3.15 kHz\n",
                    m.stage_phon, low, mid, presence);
        ok("punch: more lows, as the ear hears them on stage", low > 2.0 && low < 10.0);
        ok("punch: the mids and the presence stay where they were", std::abs(mid) < 1e-9 && std::abs(presence) < 2.0);
        ok("punch: its compressor squeezes at full", m.ratio > 2.5);
        const auto half = punch_network(0.5, SR);
        ok("punch: half the amount, half the way", half.stage_phon > PUNCH_LISTEN_PHON && half.stage_phon < m.stage_phon && half.ratio < m.ratio);
    }

    // ---- at 0 the guitar goes through untouched
    {
        OutputPunch p;
        p.prepare(SR);
        p.set_model(punch_network(0.0, SR));
        auto x = strums(120.0, 1.0);
        const auto y0 = x;
        p.process(x.data(), (int)x.size());
        ok("punch at 0: the guitar untouched", x == y0);
    }

    // ---- the compressor: the peaks kept, the body between them raised
    {
        OutputPunch p;
        p.prepare(SR);
        p.set_tempo(120.0);
        p.set_model(punch_network(1.0, SR));
        const auto in = strums(120.0, 8.0);
        auto out = in;
        p.process(out.data(), (int)out.size());
        const size_t from = (size_t)(4.0 * SR);
        double peak_in, rms_in, peak_out, rms_out;
        levels(in, from, peak_in, rms_in);
        levels(out, from, peak_out, rms_out);
        const double crest_in = db(peak_in / rms_in), crest_out = db(peak_out / rms_out);
        std::printf("     punch at full: crest factor %.1f dB -> %.1f dB, peaks %+.1f dB\n", crest_in, crest_out, db(peak_out / peak_in));
        ok("punch: the body between the strokes rises against their peaks", crest_out < crest_in - 1.0);
        ok("punch: the peaks come out as high as they went in", std::abs(db(peak_out / peak_in)) < 1.5);
    }

    // ---- its release breathes with the groove: slower at a slower tempo
    {
        const auto recovered = [](double bpm)
        {
            OutputPunch p;
            p.prepare(SR);
            p.set_tempo(bpm);
            p.set_model(punch_network(1.0, SR));
            // a steady level, a loud burst, then the level again: how long the squeeze takes to let go by half
            std::vector<float> x((size_t)(6.0 * SR));
            for (size_t t = 0; t < x.size(); ++t)
            {
                const double time = t / SR;
                const double a = time > 4.0 && time < 4.1 ? 1.0 : 0.1;
                x[t] = (float)(a * std::sin(2 * PI * 200 * time));
            }
            double held = 0.0;
            double after = -1.0;
            for (size_t t = 0; t < x.size(); ++t)
            {
                float s = x[t];
                p.process(&s, 1);
                const double time = t / SR;
                if (time > 4.0 && time < 4.1)
                    held = std::max(held, p.reduction_db());
                if (time >= 4.1 && after < 0.0 && p.reduction_db() < held / 2.0)
                    after = time - 4.1;
            }
            return after;
        };
        const double slow = recovered(60.0), fast = recovered(180.0);
        std::printf("     punch: lets go in %.0f ms at 60 bpm, %.0f ms at 180 bpm\n", 1000 * slow, 1000 * fast);
        ok("punch: its release follows the tempo", slow > 0.0 && fast > 0.0 && slow > 2.0 * fast);
    }

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
