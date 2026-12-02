// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// min_phase.hpp
//
// A magnitude response turned into the minimum-phase impulse response that has it (the real cepstrum folded onto
// its causal half), as a speaker is: no latency, its energy as early as it can be. Off the audio thread.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "../fft.hpp"

namespace grmg
{
    // magnitude: N / 2 + 1 bins of an N-point spectrum (N a power of two); taps: the length kept, its last tenth
    // faded out
    inline std::vector<float> min_phase_fir(const std::vector<double> &magnitude, size_t taps)
    {
        const size_t half = magnitude.size() - 1, n = 2 * half;
        std::vector<cplx> c(n);
        for (size_t b = 0; b <= half; ++b)
        {
            const double l = std::log(std::max(magnitude[b], 1e-9));
            c[b] = l;
            if (b > 0 && b < half)
                c[n - b] = l;
        }
        fft(c, true); // the real cepstrum
        // fold it onto the causal half: the minimum-phase spectrum's log
        for (size_t k = 1; k < half; ++k)
        {
            c[k] = 2.0 * c[k].real();
            c[n - k] = 0.0;
        }
        c[0] = c[0].real();
        c[half] = c[half].real();
        fft(c, false);
        for (auto &v : c)
            v = std::exp(v);
        fft(c, true);
        taps = std::min(taps, n);
        std::vector<float> h(taps);
        const size_t fade = std::max<size_t>(1, taps / 10);
        for (size_t t = 0; t < taps; ++t)
        {
            double g = 1.0;
            if (t >= taps - fade)
                g = 0.5 * (1.0 + std::cos(PI * (double)(t - (taps - fade) + 1) / (double)fade));
            h[t] = (float)(c[t].real() * g);
        }
        return h;
    }
}
