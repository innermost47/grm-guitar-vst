// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// loudness.hpp
//
// How loud the ear hears a sound by its frequency (the equal-loudness contours of ISO 226:2003), and Punch's network:
// a guitar sounds full on stage because it is loud there, and the ear hears the lows better the louder it plays.
// Punch lends a guitar heard at a mix's level the balance the ear gives it on stage: the difference between the two
// contours, as a minimum-phase equaliser, with a compressor whose depth follows the same amount.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "../constants/core.hpp"
#include "../models/core.hpp"
#include "amp/min_phase.hpp"
#include "grm.hpp"

namespace grmg
{
    // the sound pressure level (dB) a tone needs at a frequency to be heard as loud as `phon` (ISO 226:2003, section
    // 4.1), its table's rows interpolated on a log frequency scale
    inline double iso226_spl(double hz, double phon)
    {
        const auto at = [&](const models::Iso226Row &r)
        {
            const double af = 4.47e-3 * (std::pow(10.0, 0.025 * phon) - 1.15) + std::pow(0.4 * std::pow(10.0, (r.tf + r.lu) / 10.0 - 9.0), r.alpha);
            return 10.0 / r.alpha * std::log10(af) - r.lu + 94.0;
        };
        const size_t rows = sizeof(ISO226) / sizeof(ISO226[0]);
        if (hz <= ISO226[0].hz)
            return at(ISO226[0]);
        if (hz >= ISO226[rows - 1].hz)
            return at(ISO226[rows - 1]);
        size_t k = 1;
        while (ISO226[k].hz < hz)
            ++k;
        const double t = std::log(hz / ISO226[k - 1].hz) / std::log(ISO226[k].hz / ISO226[k - 1].hz);
        return (1.0 - t) * at(ISO226[k - 1]) + t * at(ISO226[k]);
    }

    // how much a sound heard at `heard` phon must be lifted at a frequency to be balanced as the ear balances it at
    // `played` phon (dB, 0 at 1 kHz)
    inline double loudness_lift(double hz, double heard, double played)
    {
        return (iso226_spl(hz, heard) - iso226_spl(1000.0, heard)) - (iso226_spl(hz, played) - iso226_spl(1000.0, played));
    }

    // Punch at `amount` (0: none, 1: the stage's balance and the compressor's full ratio), at the rate sr
    inline models::PunchModel punch_network(double amount, double sr)
    {
        models::PunchModel m;
        m.amount = std::clamp(amount, 0.0, 1.0);
        m.sr = sr;
        if (m.amount <= 0.0)
            return m;
        grm::Network net;
        net.add_node("listen_phon", PUNCH_LISTEN_PHON, false, true);
        net.add_node("stage_phon_max", PUNCH_STAGE_PHON, false, true);
        net.add_node("amount", m.amount, false, true);
        net.add_node("stage_phon", PUNCH_LISTEN_PHON);
        net.add_node("ratio", 1.0);
        const int iL = net.index("listen_phon"), iS = net.index("stage_phon_max"), iA = net.index("amount");
        const int iP = net.index("stage_phon"), iR = net.index("ratio");
        // the guitar is played as loud as the amount takes it from the mix's level towards the stage's
        net.add_fn("how loud it is played", {"stage_phon", "listen_phon", "stage_phon_max", "amount"}, [=](const grm::Values &v)
                   { return (v[iP] - v[iL] - v[iA] * (v[iS] - v[iL])) / 10.0; }, 1e-9);
        // and squeezed as hard: from 1:1 to the full ratio
        net.add_fn("compressor's ratio", {"ratio", "amount"}, [=](const grm::Values &v)
                   { return v[iR] - 1.0 - v[iA] * (PUNCH_RATIO_MAX - 1.0); }, 1e-9);
        const auto r = net.solve({}, 20, 1e-3, 1e-14, false);
        m.stage_phon = r["stage_phon"];
        m.ratio = r["ratio"];
        // the equaliser: the two contours' difference, below the lowest tone of the table held
        const size_t taps = (size_t)std::clamp((int)(sr * PUNCH_IR_SECONDS + 7) & ~7, 64, FIR_MAX_TAPS);
        const size_t n = next_pow2(4 * taps), half = n / 2;
        std::vector<double> magnitude(half + 1);
        for (size_t b = 0; b <= half; ++b)
        {
            const double hz = std::max(b * sr / (double)n, ISO226[0].hz);
            magnitude[b] = std::pow(10.0, loudness_lift(hz, PUNCH_LISTEN_PHON, m.stage_phon) / 20.0);
        }
        m.fir = min_phase_fir(magnitude, taps);
        return m;
    }
}
