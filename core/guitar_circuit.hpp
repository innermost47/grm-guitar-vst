// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// guitar_circuit.hpp
//
// The passive circuit of an electric guitar, from the pickups' voltages to the amplifier's input. The pickups the
// selector connects meet in parallel at the volume pot's top (node A), each a voltage source (what its coils hear)
// in series with its resistance and inductance, its own capacitance across A. The tone pot and its capacitor run from
// A to ground (the "modern" wiring: the tone works the same at any volume). The volume pot's wiper (node B) feeds the
// cable's capacitance and the amplifier's input. States: each pickup's current, the voltages at A, at the tone
// capacitor and at B:
//     L_j di_j/dt = e_j - R_j i_j - vA
//     C_A dvA/dt  = sum i_j - (vA - vB) / R1 - (vA - vT) / Rt       C_A: the pickups' capacitances
//     C_t dvT/dt  = (vA - vT) / Rt
//     C_B dvB/dt  = (vA - vB) / R1 - vB / R2 - vB / R_amp            C_B: the cable
// R1, R2: the volume pot above and below its wiper, Rt: the tone pot's resistance in play. Knobs full up: the
// pickup's own resonance against the cable, damped by the pots and the amplifier. The volume down: R1 in series
// with the cable's capacitance, the highs go first, and the level into the amplifier drops (a saturated amplifier
// cleans up). The tone down: the capacitor shunts the highs, then takes the pickup's inductance into a lower, darker
// resonance.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>

#include "state_space.hpp"
#include "../constants/core.hpp"

namespace grmg
{

	class GuitarCircuit
	{
	public:
		// an audio taper pot (A) turned by `rotation` (0 to 1): the share of its resistance below the wiper, an
		// exponential through POT_TAPER_HALF at half way
		static double taper(double rotation)
		{
			const double r = std::clamp(rotation, 0.0, 1.0);
			const double base = std::pow(1.0 / POT_TAPER_HALF - 1.0, 2.0); // a(1/2) = 1 / (sqrt(base) + 1)
			return (std::pow(base, r) - 1.0) / (base - 1.0);
		}

		// the circuit of `wiring` at `knobs`, sampled at `sr`; what flows in it is kept while only the knobs move
		void set(const models::GuitarWiring &wiring, const models::GuitarKnobs &knobs, double sr)
		{
			on_ = wiring.on;
			StateSpace::Matrix A{};
			StateSpace::InputMatrix B{};
			std::array<double, StateSpace::MAX_STATES> C{};
			int m = 0;
			double CA = 0.0;
			std::array<int, 3> slot{};
			for (int k = 0; k < 3; ++k)
				if (wiring.on[(size_t)k])
				{
					slot[(size_t)m] = k;
					CA += wiring.coils[(size_t)k].C;
					++m;
				}
			inputs_ = m;
			slots_ = slot;
			if (m == 0)
			{
				space_.set(A, B, C, 0, 0, 1.0 / sr);
				return;
			}
			const int a = m, t = m + 1, b = m + 2, n = m + 3;
			const double volume = taper(knobs.volume / 10.0), tone = taper(knobs.tone / 10.0);
			const double R2 = wiring.volume_pot * volume + POT_END_OHM, R1 = wiring.volume_pot * (1.0 - volume) + POT_END_OHM;
			const double Rt = wiring.tone_pot * tone + POT_END_OHM;
			const double g1 = 1.0 / R1, gt = 1.0 / Rt, gb = 1.0 / R2 + 1.0 / wiring.amp_input;
			for (int j = 0; j < m; ++j)
			{
				const auto &coil = wiring.coils[(size_t)slot[(size_t)j]];
				A[j][j] = -coil.R / coil.L;
				A[j][a] = -1.0 / coil.L;
				B[j][j] = 1.0 / coil.L;
				A[a][j] = 1.0 / CA;
			}
			A[a][a] = -(g1 + gt) / CA;
			A[a][b] = g1 / CA;
			A[a][t] = gt / CA;
			A[t][a] = gt / wiring.tone_cap;
			A[t][t] = -gt / wiring.tone_cap;
			A[b][a] = g1 / wiring.cable;
			A[b][b] = -(g1 + gb) / wiring.cable;
			C[b] = 1.0;
			space_.set(A, B, C, n, m, 1.0 / sr);
		}

		void reset() { space_.reset(); }

		// one sample: what each pickup slot's coils hear (bridge, middle, neck), the voltage at the amplifier's input
		double process(const std::array<double, 3> &heard)
		{
			if (inputs_ == 0)
				return 0.0;
			std::array<double, StateSpace::MAX_INPUTS> u{};
			for (int j = 0; j < inputs_; ++j)
				u[(size_t)j] = heard[(size_t)slots_[(size_t)j]];
			return space_.process(u.data());
		}

		// which pickup slots it listens to
		const std::array<bool, 3> &on() const { return on_; }

	private:
		StateSpace space_;
		std::array<bool, 3> on_{};
		std::array<int, 3> slots_{};
		int inputs_ = 0;
	};

} // namespace grmg
