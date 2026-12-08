// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// fretting_hand.hpp
//
// The fretting hand's gestures on one string, as the plucks the engine plays: a finger lands on a fret (it slams
// the string onto it from the action's height there), a finger leaves for a lower fret or the open string (it lets
// the string go from where it held it, on the string's new length), a slide (each fret wire the finger passes stops
// the string in turn). The compiler writes them into a performance; the live player plays them as keys come.
#pragma once

#include <algorithm>
#include <cmath>

#include "model.hpp"

namespace grmg
{

	class FrettingHand
	{
	public:
		// where `fret` stands from the nut, on a scale L
		static double fret_x(double L, int fret) { return L * (1.0 - std::pow(2.0, -fret / 12.0)); }

		// string i at `fret`, released from `gain` (over Y_REF) at `at` (a share of its vibrating length) in `tau`
		static models::Pluck pluck(const Model &m, int i, int fret, double gain, double tau, double at, models::Kind kind,
								   const models::Palm *palm)
		{
			models::Pluck p;
			p.string = i;
			p.fret = fret;
			p.place = m.place[(size_t)i][(size_t)fret];
			p.gain = gain;
			p.tau = tau;
			p.pluck = at;
			p.kind = kind;
			p.palm = palm;
			p.pick = m.s.pick;
			p.press = m.s.fretting_pressure;
			return p;
		}

		// a finger lands on `fret`: the string slammed onto it from `share` of the action's height there
		static models::Pluck land(const Model &m, int i, int fret, double share, const models::Palm *palm)
		{
			const models::Action &a = m.action[(size_t)fret];
			return pluck(m, i, fret, share * a.h / Y_REF, TAU_LAND, 0.03, models::Kind::land, palm);
		}

		// the finger on `from` leaves for `to`: it lets the string go from `depth` (m) aside, where it held it
		static models::Pluck leave(const Model &m, int i, int from, int to, double depth, const models::Palm *palm)
		{
			const double L = m.string(i).L, x_to = fret_x(L, to);
			const double at = std::max((fret_x(L, from) - x_to) / (L - x_to), 0.02);
			return pluck(m, i, to, depth / Y_REF, TAU_LIFT, at, models::Kind::lift, palm);
		}

		// how long a slide from `from` to `to` takes: the finger's travel at SLIDE_SPEED, at least SLIDE_MIN_S, at most
		// SLIDE_SHARE_MAX of `room` (the time it has)
		static double slide_time(double L, int from, int to, double room)
		{
			const double travel = std::abs(fret_x(L, to) - fret_x(L, from)) / SLIDE_SPEED;
			return std::min(std::max(travel, SLIDE_MIN_S), SLIDE_SHARE_MAX * std::max(room, 0.0));
		}

		// the finger slides from `from` to `to` in `seconds`, at a steady speed from behind one fret to behind the
		// other: step(dt, fret, up) each time a fret wire stops the string at `fret` (going up, once the finger is over
		// the wire behind it; going down, once it is behind the wire)
		template <class Step>
		static void slide(double L, int from, int to, double seconds, Step step)
		{
			if (from == to)
				return;
			const int dir = to > from ? 1 : -1;
			const double r0 = fret_x(L, from) - FINGER_BEHIND, r1 = fret_x(L, to) - FINGER_BEHIND;
			for (int f = from + dir;; f += dir)
			{
				const double wire = fret_x(L, dir > 0 ? f - 1 : f);
				step(seconds * std::clamp((wire - r0) / (r1 - r0), 0.0, 1.0), f, dir > 0);
				if (f == to)
					break;
			}
		}
	};

} // namespace grmg
