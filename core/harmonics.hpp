// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// harmonics.hpp
//
// Where a harmonic is played: harmonic n rings alone when a finger touches the string on one of its nodes, at k / n
// of the vibrating length (k = 1 .. n - 1). A touched harmonic is played on the node nearest the stopping fret (over
// the 12th fret for the octave, the 7th, the 5th...); a pinched one where the player puts the pick, on the node of the
// harmonic nearest the pick's usual place.
#pragma once

#include <algorithm>
#include <cmath>

#include "../constants/core.hpp"

namespace grmg
{

	class Harmonics
	{
	public:
		// the harmonic whose first node (1 / n from the bridge) is nearest the pluck point p, from 2 to max_n
		static int nearest(double p, int max_n)
		{
			int best = 2;
			for (int n = 2; n <= max_n; ++n)
				if (std::abs(1.0 / n - p) < std::abs(1.0 / best - p))
					best = n;
			return best;
		}

		// the node of harmonic n nearest x (shares of the vibrating length)
		static double node(int n, double x)
		{
			n = std::max(n, 2);
			const double k = std::clamp(std::round(x * n), 1.0, (double)(n - 1));
			return k / n;
		}

		// a pinched harmonic: where the pick strikes, just before the thumb that touches the node (leff: the vibrating
		// length, m)
		static double pinch_pick(double node, double leff)
		{
			return std::clamp(node - PINCH_OFFSET / leff, 0.02, 0.98);
		}

		// the pitch harmonic n sounds over its string's note (semitones)
		static double semitones(int n) { return 12.0 * std::log2((double)std::max(n, 1)); }
	};

} // namespace grmg
