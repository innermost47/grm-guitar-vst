// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// cabinet.hpp
//
// The speaker in its cabinet, as a close microphone hears it: the minimum-phase response its network solved
// (models::CabinetModel, ConeField), convolved sample by sample (no latency). A new response (the microphone moved,
// another cabinet) crossfades in from the one playing. Nothing is allocated on the audio thread.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "../../constants/core.hpp"
#include "../../models/amp.hpp"

namespace grmg
{
    class Cabinet
    {
    public:
        void set_model(const models::CabinetModel &m, double sr)
        {
            const int taps = std::min((int)m.fir.size(), CAB_IR_MAX);
            if (taps == 0)
                return;
            const bool first = taps_ == 0 || taps != taps_;
            if (!first && same(kernels_[(size_t)current_], m.fir)) // another setting changed: the same response
                return;
            const int incoming = first ? current_ : 1 - current_;
            auto &kernel = kernels_[(size_t)incoming];
            // stored reversed: the newest sample meets the response's first tap
            for (int k = 0; k < taps; ++k)
                kernel[(size_t)k] = m.fir[(size_t)(taps - 1 - k)];
            fade_length_ = std::max(1, (int)std::lround(CAB_FADE_S * sr));
            if (first)
            {
                taps_ = taps;
                fade_ = 0;
                reset();
                return;
            }
            current_ = incoming;
            fade_ = fade_length_;
        }

        void reset()
        {
            history_.fill(0.0f);
            at_ = 0;
        }

        double process(double x)
        {
            if (taps_ == 0)
                return x;
            history_[(size_t)at_] = history_[(size_t)(at_ + taps_)] = (float)x;
            at_ = at_ + 1 == taps_ ? 0 : at_ + 1;
            const float *window = history_.data() + at_;
            double y = dot(kernels_[(size_t)current_].data(), window);
            if (fade_ > 0)
            {
                const double g = (double)fade_ / (double)fade_length_;
                y += g * (dot(kernels_[(size_t)(1 - current_)].data(), window) - y);
                --fade_;
            }
            return y;
        }

    private:
        std::array<std::array<float, CAB_IR_MAX>, 2> kernels_{};
        std::array<float, 2 * CAB_IR_MAX> history_{}; // the last taps_ samples twice: one window, never wrapped
        int taps_ = 0, at_ = 0, current_ = 0;
        int fade_ = 0, fade_length_ = 1;

        bool same(const std::array<float, CAB_IR_MAX> &kernel, const std::vector<float> &fir) const
        {
            for (int k = 0; k < taps_; ++k)
                if (kernel[(size_t)k] != fir[(size_t)(taps_ - 1 - k)])
                    return false;
            return true;
        }

        double dot(const float *kernel, const float *window) const
        {
            float sum = 0.0f;
            for (int k = 0; k < taps_; ++k)
                sum += kernel[k] * window[k];
            return sum;
        }
    };
}
