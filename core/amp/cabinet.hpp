// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// cabinet.hpp
//
// The speaker in its cabinet, as a close microphone hears it: the minimum-phase response its network solved
// (models::CabinetModel, ConeField), convolved with no latency; a new response (the microphone moved, another
// cabinet) crossfades in.
#pragma once

#include "../../constants/core.hpp"
#include "../../models/amp.hpp"
#include "../fir_convolver.hpp"

namespace grmg
{
    class Cabinet
    {
    public:
        void set_model(const models::CabinetModel &m, double sr) { fir_.set(m.fir, sr, CAB_FADE_S); }
        void reset() { fir_.reset(); }
        double process(double x) { return fir_.process(x); }

    private:
        FirConvolver fir_;
    };
}
