// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// fretted_intonation.hpp
//
// A fretted note is sharp: the finger presses the string down behind its fret, the string gets longer and its
// tension rises (Varieschi & Gower, "Intonation and compensation of fretted string instruments", Am. J. Phys. 78,
// 2010, Eqs. 5 to 9). Heights are measured over the frets' tops: the nut `nut` over them, the saddle `nut + saddle`.
// The string runs from the saddle to its fret's top, down to the finger, up to the fret behind it (or the nut), then
// on to the nut. The finger presses with a force, not to a depth: the depth is where the string's pull balances it,
// capped by the fingerboard under the frets. One force for all frets reproduces their 20 uncompensated measurements
// (Table II) within 3.7 cents RMS: the closer the frets, the stiffer the string between them, the shallower the press.
// The guitar is set up as a luthier does it: its saddle set back until the 12th fret is in tune under the usual force;
// the nut is not compensated. What is left is a guitar's own: the first frets a little sharp, and every note a little
// sharper or flatter as the finger squeezes harder or softer.
#pragma once

#include <algorithm>
#include <cmath>

#include "../constants/core.hpp"

namespace grmg
{

	class FrettedIntonation
	{
	public:
		// the heights (m) over the frets' tops: the nut, the saddle over the nut, the frets over the fingerboard
		struct Setup
		{
			double nut = NUT_HEIGHT, saddle = 0.0, fret = FRET_HEIGHT;
		};

		// a guitar whose string runs `action` (m) over its 12th fret: halfway, the nut's height plus half the saddle's
		static Setup setup(double action)
		{
			Setup g;
			g.saddle = std::max(2.0 * (action - g.nut), 0.0);
			return g;
		}

		// the relative stretch (L' - L0) / L0 of a string of tension T (N) on a scale L (m), held at `fret` (>= 1) by
		// a finger pressing with `force` (N), `behind` (m) behind the fret wire (kept within the gap to the fret behind)
		static double stretch(double L, int fret, double T, double force, double behind, const Setup &g)
		{
			const double X = L * std::pow(2.0, -fret / 12.0), X_back = L * std::pow(2.0, -(fret - 1) / 12.0);
			const double gap = X_back - X;
			const double f = std::clamp(behind, 0.05 * gap, 0.95 * gap), b = gap - f;
			const double up = fret == 1 ? g.nut : 0.0; // what holds the string behind the finger: the nut, or a fret
			// the finger's push against the two lines' pull (small slopes): force / T = h / f + (h + up) / b
			const double h = std::clamp((force / T - up / b) / (1.0 / f + 1.0 / b), 0.0, g.fret);
			const double to_saddle = std::hypot(X, g.nut + g.saddle);
			const double to_finger = std::hypot(f, h) + std::hypot(b, h + up);
			const double to_nut = fret == 1 ? 0.0 : std::hypot(L - X_back, g.nut);
			const double open = std::hypot(L, g.saddle);
			return (to_saddle + to_finger + to_nut - open) / open;
		}

		// the pitch a relative stretch gives (cents): the tension rises by `gain` (the tension per unit of relative
		// stretch over the tension, EA / T, times the share kept between nut and saddle) times it
		static double cents_of(double stretched, double gain) { return 600.0 * std::log2(1.0 + gain * stretched); }

		// the saddle's setback (m) that puts the 12th fret in tune at `force`: the vibrating lengths grow by it, the
		// open string is tuned again, the 12th fret lowers by 1200 log2((L + s) / (L + 2 s)), against its stretch
		static double setback(double L, double T, double gain, double force, const Setup &g)
		{
			const double r = std::pow(2.0, -cents_of(stretch(L, 12, T, force, FINGER_BEHIND, g), gain) / 1200.0);
			return L * (1.0 - r) / (2.0 * r - 1.0);
		}

		// a note at `fret` on a guitar with `action` (m), set up for the usual player's force, the finger pressing with
		// `press` times FRET_FINGER_FORCE: how far it is from the tempered note (cents). An open string, or no frets: 0.
		static double cents(double L, int fret, double T, double gain, double action, double press)
		{
			if (fret <= 0 || action <= 0.0 || T <= 0.0 || gain <= 0.0)
				return 0.0;
			const Setup g = setup(action);
			const double s = setback(L, T, gain, FRET_USUAL_PRESS * FRET_FINGER_FORCE, g);
			const double shift = 1200.0 * std::log2((L + s) / (L + s * std::pow(2.0, fret / 12.0)));
			return shift + cents_of(stretch(L, fret, T, press * FRET_FINGER_FORCE, FINGER_BEHIND, g), gain);
		}
	};

} // namespace grmg
