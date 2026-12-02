// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// output_punch.hpp
//
// Punch on a guitar's own output, as its network solved it (models::PunchModel, loudness.hpp):
//   - the stage's balance heard at a mix's level (a minimum-phase equaliser);
//   - a compressor over the peaks that stand above the guitar's running level: its attack catches each stroke's
//     peak, its release breathes with the groove (back before the next eighth note at the song's tempo);
//   - its level kept: the peaks come out as high as they went in, the body between them louder.
// At amount 0 the guitar goes through untouched; turning it on or off glides. Nothing is allocated here.
#pragma once

#include <algorithm>
#include <cmath>

#include "../constants/core.hpp"
#include "../models/core.hpp"
#include "fir_convolver.hpp"
#include "smoothed.hpp"

namespace grmg
{
    class OutputPunch
    {
    public:
        void prepare(double sr)
        {
            sr_ = sr;
            wet_.prepare(sr, PUNCH_FADE_S);
            wet_.jump(0.0);
            attack_ = 1.0 - std::exp(-1.0 / (PUNCH_ATTACK_S * sr));
            level_k_ = 1.0 - std::exp(-1.0 / (PUNCH_LEVEL_S * sr));
            set_tempo(120.0);
            reset();
        }

        void reset()
        {
            eq_.reset();
            env_ = level_ = 0.0;
            reduction_db_ = 0.0;
            peak_in_ = peak_out_ = 0.0;
        }

        void set_model(const models::PunchModel &m)
        {
            ratio_ = m.ratio;
            if (!m.fir.empty())
                eq_.set(m.fir, sr_, PUNCH_FADE_S);
            wet_.set(m.amount > 0.0 ? 1.0 : 0.0);
        }

        // the song's tempo: the release lets go within an eighth note
        void set_tempo(double bpm)
        {
            const double release_s = PUNCH_RELEASE_BEATS * 60.0 / std::max(bpm, 20.0);
            release_ = 1.0 - std::exp(-1.0 / (release_s * sr_));
        }

        // the guitar (mono), in place
        void process(float *x, int n)
        {
            // off: untouched; coming back on, from nothing that it held
            if (wet_.target() <= 0.0 && wet_.value() < 1e-4)
            {
                if (!idle_)
                {
                    wet_.jump(0.0);
                    reset();
                    idle_ = true;
                }
                return;
            }
            idle_ = false;
            for (int t = 0; t < n; ++t)
            {
                const double dry = x[t];
                const double y = eq_.process(dry);
                const double a = std::abs(y);
                // the running level (RMS over a couple of seconds) and the peaks' envelope
                level_ += level_k_ * (y * y - level_);
                env_ += (a > env_ ? attack_ : release_) * (a - env_);
                // how far the envelope stands above the running level, past the threshold, through a soft knee
                const double over = db(env_) - (db(std::sqrt(level_)) + PUNCH_ABOVE_DB);
                double reduction = 0.0;
                if (over > PUNCH_KNEE_DB / 2.0)
                    reduction = over * (1.0 - 1.0 / ratio_);
                else if (over > -PUNCH_KNEE_DB / 2.0)
                {
                    const double k = over + PUNCH_KNEE_DB / 2.0;
                    reduction = (1.0 - 1.0 / ratio_) * k * k / (2.0 * PUNCH_KNEE_DB);
                }
                reduction_db_ = reduction; // the envelope already rises and falls at the compressor's pace
                const double squeezed = y * std::pow(10.0, -reduction_db_ / 20.0);
                // the peaks' level kept: slow peak followers on both sides
                peak_in_ = std::max(std::abs(dry), peak_in_ * (1.0 - level_k_));
                peak_out_ = std::max(std::abs(squeezed), peak_out_ * (1.0 - level_k_));
                const double makeup = peak_out_ > 1e-9 ? std::clamp(peak_in_ / peak_out_, 0.25, 4.0) : 1.0;
                const double wet = wet_.next();
                x[t] = (float)(dry + wet * (squeezed * makeup - dry));
            }
        }

        double reduction_db() const { return reduction_db_; }

    private:
        double sr_ = 48000.0;
        FirConvolver eq_;
        Smoothed wet_;
        double ratio_ = 1.0, attack_ = 0.0, release_ = 0.0, level_k_ = 0.0;
        double env_ = 0.0, level_ = 0.0, reduction_db_ = 0.0, peak_in_ = 0.0, peak_out_ = 0.0;
        bool idle_ = true;

        static double db(double x) { return 20.0 * std::log10(std::max(x, 1e-9)); }
    };
}
