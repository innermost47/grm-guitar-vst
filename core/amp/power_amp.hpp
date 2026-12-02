// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// power_amp.hpp
//
// The push-pull power stage as it plays, from what its network solved (models::PowerAmpModel):
//   - the phase inverter drives two tubes in opposition, each conducting as (u + idle)^1.5 past its cutoff: their
//     difference cancels the even harmonics and leaves the class AB crossover;
//   - their current flows into the speaker, whose impedance is not a resistor (its resonance, its coil's inductance)
//     in parallel with the tubes' own resistance: the speaker's volts follow its impedance (models::SpeakerLoad),
//     the resonance and the top rise, all the more as the feedback is weak (Zollner 11.3: +17 dB without, +9 with);
//   - those volts saturate against the supply, which sags as the tubes draw more (the compression of a cranked amp);
//   - the output is fed back to the phase inverter (negative feedback), less of it above the presence corner and
//     below the resonance corner: those two knobs lift the highs and the lows. The loop is solved within each
//     sample (Newton on y = F(u - feedback(y))), so that it holds at any depth;
//   - the output transformer's band.
// Its output is normalised: 1 at full power.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>

#include "../../models/amp.hpp"
#include "one_pole.hpp"
#include "../smoothed.hpp"

namespace grmg
{
    class PowerAmp
    {
    public:
        void set_model(const models::PowerAmpModel &m, double sr)
        {
            const bool first = model_ == nullptr;
            model_ = &m;
            input_.prepare(sr);
            if (first)
                input_.jump(m.input * m.drive);
            else
                input_.set(m.input * m.drive);
            norm_ = 1.0 / std::pow(1.0 + m.idle, 1.5);
            hard_ = m.knee >= 3.0;
            presence_a_ = std::exp(-2 * PI * m.presence_hz / sr);
            resonance_k_ = 1.0 - std::exp(-2 * PI * m.resonance_hz / sr);
            sag_attack_ = 1.0 - std::exp(-1.0 / (SAG_ATTACK_S * sr));
            sag_release_ = 1.0 - std::exp(-1.0 / (std::max(m.sag_s, 1e-4) * sr));
            low_.set_highpass(sr, m.lo_hz);
            high_.set_lowpass(sr, m.hi_hz);
            set_load(m.load, sr);
        }

        void reset()
        {
            y_ = hp_ = lp_ = sag_ = 0.0;
            z_ = {};
            low_.reset();
            high_.reset();
        }

        // x: the preamp's swing (V)
        double process(double x)
        {
            const models::PowerAmpModel &m = *model_;
            const double u0 = x * input_.next();
            const double supply = 1.0 - m.sag_depth * sag_;
            // the feedback, affine in this sample's output: nfb (K y + C)
            const double K = 1.0 - m.presence * presence_a_ - m.resonance * resonance_k_;
            const double C = -m.presence * presence_a_ * (hp_ - y_) - m.resonance * (1.0 - resonance_k_) * lp_;
            double y = y_;
            double u = u0;
            for (int i = 0; i < 3; ++i)
            {
                u = u0 - m.nfb * (K * y + C);
                double slope = 0.0;
                const double out = transfer(u, supply, slope);
                const double h = y - out;
                y -= h / (1.0 + m.nfb * K * slope);
            }
            u = u0 - m.nfb * (K * y + C);
            // the speaker's impedance takes this sample's current
            const double d = (tube(u) - tube(-u)) * norm_;
            const double lin = b_[0] * d + z_[0];
            z_[0] = b_[1] * d - a_[1] * lin + z_[1];
            z_[1] = b_[2] * d - a_[2] * lin + z_[2];
            z_[2] = b_[3] * d - a_[3] * lin;
            // the feedback filters and the supply follow the output
            hp_ = presence_a_ * (hp_ + y - y_);
            lp_ += resonance_k_ * (y - lp_);
            y_ = y;
            const double draw = (tube(u) + tube(-u)) * norm_;
            sag_ += (draw - sag_) * (draw > sag_ ? sag_attack_ : sag_release_);
            return high_.process(low_.process(y));
        }

    private:
        const models::PowerAmpModel *model_ = nullptr;
        Smoothed input_;
        OnePole low_, high_;
        double norm_ = 1.0, presence_a_ = 0.0, resonance_k_ = 0.0, sag_attack_ = 0.0, sag_release_ = 0.0;
        bool hard_ = false;
        double y_ = 0.0, hp_ = 0.0, lp_ = 0.0, sag_ = 0.0;
        // the speaker's load, digitised (bilinear), as a transposed direct form
        std::array<double, 4> b_{1.0, 0.0, 0.0, 0.0}, a_{1.0, 0.0, 0.0, 0.0};
        std::array<double, 3> z_{};

        // s -> 2 sr (1 - 1/z) / (1 + 1/z) on the cubic H(s): (1 - x)^k (1 + x)^(3 - k) for each power k of s
        void set_load(const models::SpeakerLoad &load, double sr)
        {
            static constexpr double expand[4][4] = {{1, 3, 3, 1}, {1, 1, -1, -1}, {1, -1, -1, 1}, {1, -3, 3, -1}};
            const double K = 2.0 * sr;
            std::array<double, 4> b{}, a{};
            double Kk = 1.0;
            for (int k = 0; k < 4; ++k, Kk *= K)
                for (int i = 0; i < 4; ++i)
                {
                    b[(size_t)i] += load.b[(size_t)k] * Kk * expand[k][i];
                    a[(size_t)i] += load.a[(size_t)k] * Kk * expand[k][i];
                }
            for (int i = 0; i < 4; ++i)
            {
                b_[(size_t)i] = b[(size_t)i] / a[0];
                a_[(size_t)i] = a[(size_t)i] / a[0];
            }
        }

        // one tube's plate current, normalised: (u + idle)^1.5 past cutoff
        double tube(double u) const
        {
            const double t = std::max(0.0, u + model_->idle);
            return t * std::sqrt(t);
        }

        // the push-pull current into the speaker, its volts (this sample's share b0 of the load's response, plus
        // its memory) against the plates' saturation: v / (1 + |v / S|^k)^(1 / k), k 2 (soft) or 4 (hard)
        double transfer(double u, double supply, double &slope) const
        {
            const double idle = model_->idle;
            const double d = b_[0] * (tube(u) - tube(-u)) * norm_ + z_[0];
            const double dd = b_[0] * 1.5 * (std::sqrt(std::max(0.0, u + idle)) + std::sqrt(std::max(0.0, idle - u))) * norm_;
            const double x = d / supply;
            const double x2 = x * x;
            double base, root;
            if (hard_)
            {
                base = 1.0 + x2 * x2;
                root = std::sqrt(std::sqrt(base));
            }
            else
            {
                base = 1.0 + x2;
                root = std::sqrt(base);
            }
            slope = dd / (base * root);
            return d / root;
        }
    };
}
