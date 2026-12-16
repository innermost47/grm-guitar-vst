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

		// The driver is the solved grip response, scaled by the player's attack.
		static models::Pluck contact(const Model &m, int i, int from, int to, double effort, bool tap, const models::Palm *palm)
		{
			const auto &finger = m.fingers[(size_t)i];
			const double drive = effort * finger.drive * (tap ? std::sqrt(TAP_TRAVEL_RATIO) : 1.0);
			const bool hammer = tap || to > from;
			auto p = hammer ? land(m, i, to, HAMMER_SHARE * std::min(1.0, drive), palm)
							: leave(m, i, from, to, PULL_OFF_DEPTH * drive, palm);
			p.tau = finger.duration * (hammer ? 1.0 : TAU_LIFT / TAU_LAND) / std::max(drive / finger.drive, 0.1);
			p.retained = finger.retain;
			return p;
		}

		static double slide_time(const Model &m, int i, int from, int to, double room)
		{
			const double L = m.string(i).L;
			const double travel = (PI / 2) * std::abs(fret_x(L, to) - fret_x(L, from)) / m.fingers[(size_t)i].speed;
			return std::min(std::max(travel, SLIDE_MIN_S), SLIDE_SHARE_MAX * std::max(room, 0.0));
		}

		// Normalised half-cosine displacement, inverted at each wire. The same
		// phase drives the winding noise, the vibrating length and the impact.
		static double crossing(double fraction)
		{
			return std::acos(1 - 2 * std::clamp(fraction, 0.0, 1.0)) / PI;
		}

		static models::Pluck wire(const Model &m, int i, int from, int to, double speed, double effort, const models::Palm *palm)
		{
			const auto &finger = m.fingers[(size_t)i];
			auto p = to > from ? land(m, i, to, 0, palm) : leave(m, i, from, to, 0, palm);
			const double x = fret_x(p.place.L, to);
			const double compliance = x * p.place.Leff / p.place.L;
			const double speedRatio = speed / finger.speed;
			// A wire changes the speaking length under continuous pressure.
			// Combine the normal and tangential deflections into one initial
			// shape. No separate impulse is sent straight to the soundboard.
			const double gap = std::abs(fret_x(p.place.L, from) - x);
			const double a = std::min(FINGER_BEHIND, gap / 2);
			const double normal = gap > 0 ? finger.deflection * a * (gap - a) / gap : 0;
			const double drag = compliance * finger.drag;
			const double depth = std::hypot(drag, normal) * std::min(1.0, speedRatio) * effort;
			p.gain = m.s.finger_noises ? std::min(depth, m.action[(size_t)to].h) / Y_REF : 0;
			p.tau = CONTACT_TRAVEL / std::max(speed, 0.01);
			p.retained = finger.retain;
			return p;
		}

		// the finger slides from `from` to `to` in `seconds`, accelerating and braking from behind one fret to behind the
		// other: step(dt, fret, speed) each time a fret wire stops the string at `fret` (going up, once the finger is over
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
				const double phase = crossing((wire - r0) / (r1 - r0));
				const double speed = std::abs(r1 - r0) * (PI / 2) * std::sin(PI * phase) / std::max(seconds, 1e-6);
				step(seconds * phase, f, speed);
				if (f == to)
					break;
			}
		}
	};

} // namespace grmg
