// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// articulation_tool.hpp
//
// The roll's articulation tools (03/12/2026): what each one does to a note. An attack (pick, legato, slide, tap) is one
// of four; a bend, a vibrato, a harmonic (touched or pinched) is switched on or off, with how much of it. A brush
// holds them all: new notes take it, and a tool applied to notes changes only what that tool writes (switching a
// vibrato on keeps the bend each note had).
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "../constants/core.hpp"
#include "../models/core.hpp"

namespace grmg
{

	class ArticulationTool
	{
	public:
		enum Tool
		{
			pick,
			legato,
			slide,
			bend,
			vibrato,
			harmonic, // touched: a finger lightly on a node
			tap,
			pinch	  // the thumb on the string just after the pick
		};
		static constexpr int TOOLS = 8;

		// the bend of a shape (points over the note's length)
		static std::vector<models::BendPoint> bend_points(int shape, double semitones)
		{
			const double a = std::clamp(semitones, 0.0, BEND_MAX_SEMITONES);
			switch (shape)
			{
			case models::ArticulationBrush::bend_release:
				return {{0.0, 0.0}, {0.25, a}, {0.6, a}, {0.85, 0.0}};
			case models::ArticulationBrush::prebend_release:
				return {{0.0, a}, {0.4, a}, {0.75, 0.0}};
			default:
				return {{0.0, 0.0}, {0.25, a}};
			}
		}

		// what a note shows of the tools, its amounts where it has the effect (`amounts` elsewhere)
		static models::ArticulationBrush of(const models::RollNote &n, const models::ArticulationBrush &amounts)
		{
			models::ArticulationBrush b = amounts;
			b.attack = n.attack;
			b.bend = false;
			for (const auto &p : n.bend)
				b.bend |= p.semitones > 0.0;
			if (b.bend)
			{
				double top = 0.0;
				for (const auto &p : n.bend)
					top = std::max(top, p.semitones);
				b.bend_semitones = top;
				b.bend_shape = n.bend.front().semitones > 0.0	? models::ArticulationBrush::prebend_release
							   : n.bend.back().semitones < top ? models::ArticulationBrush::bend_release
															   : models::ArticulationBrush::bend_up;
			}
			b.vibrato = n.vibrato > 0.0;
			if (b.vibrato)
				b.vibrato_semitones = n.vibrato;
			b.harmonic = n.harmonic;
			if (n.harmonic == models::RollNote::touched)
				b.touched_n = std::max(n.harmonic_n, 2);
			else if (n.harmonic == models::RollNote::pinch)
				b.pinch_n = n.harmonic_n;
			return b;
		}

		static bool on(const models::ArticulationBrush &b, Tool t)
		{
			switch (t)
			{
			case pick:
				return b.attack == models::RollNote::picked;
			case tap:
				return b.attack == models::RollNote::tap;
			case legato:
				return b.attack == models::RollNote::legato;
			case slide:
				return b.attack == models::RollNote::slide;
			case bend:
				return b.bend;
			case vibrato:
				return b.vibrato;
			case harmonic:
				return b.harmonic == models::RollNote::touched;
			case pinch:
				return b.harmonic == models::RollNote::pinch;
			}
			return false;
		}

		// the tool switched on (an attack replaces the others; a touched harmonic replaces a pinched one) or off (an
		// attack cannot be: one is always there)
		static void set(models::ArticulationBrush &b, Tool t, bool state)
		{
			switch (t)
			{
			case pick:
			case legato:
			case tap:
			case slide:
				if (state)
					b.attack = t == tap ? models::RollNote::tap : t == pick ? models::RollNote::picked : t == legato ? models::RollNote::legato
																				  : models::RollNote::slide;
				break;
			case bend:
				b.bend = state;
				break;
			case vibrato:
				b.vibrato = state;
				break;
			case harmonic:
			case pinch:
			{
				const int kind = t == harmonic ? models::RollNote::touched : models::RollNote::pinch;
				if (state)
					b.harmonic = kind;
				else if (b.harmonic == kind)
					b.harmonic = models::RollNote::no_harmonic;
				break;
			}
			}
		}

		// how much of the tool's effect (bend: semitones and its shape; vibrato: semitones; harmonics: their rank),
		// switched on
		static void choose(models::ArticulationBrush &b, Tool t, double amount, int shape = 0)
		{
			switch (t)
			{
			case bend:
				b.bend_semitones = std::clamp(amount, 0.0, BEND_MAX_SEMITONES);
				b.bend_shape = std::clamp(shape, (int)models::ArticulationBrush::bend_up, (int)models::ArticulationBrush::prebend_release);
				break;
			case vibrato:
				b.vibrato_semitones = std::clamp(amount, 0.0, VIBRATO_MAX_SEMITONES);
				break;
			case harmonic:
				b.touched_n = std::clamp((int)std::lround(amount), 2, HARMONIC_MAX_N);
				break;
			case pinch:
				b.pinch_n = amount <= 0.0 ? 0 : std::clamp((int)std::lround(amount), 2, HARMONIC_MAX_N);
				break;
			default:
				break;
			}
			set(b, t, true);
		}

		// what the tool writes on the note, from the brush
		static void apply(const models::ArticulationBrush &b, Tool t, models::RollNote &n)
		{
			switch (t)
			{
			case pick:
			case legato:
			case tap:
			case slide:
				n.attack = b.attack;
				break;
			case bend:
				n.bend = b.bend ? bend_points(b.bend_shape, b.bend_semitones) : std::vector<models::BendPoint>{};
				break;
			case vibrato:
				n.vibrato = b.vibrato ? b.vibrato_semitones : 0.0;
				break;
			case harmonic:
			case pinch:
				n.harmonic = b.harmonic;
				n.harmonic_n = b.harmonic == models::RollNote::touched ? b.touched_n
							   : b.harmonic == models::RollNote::pinch ? b.pinch_n
																	   : 0;
				break;
			}
		}

		// every tool written on a new note
		static void apply(const models::ArticulationBrush &b, models::RollNote &n)
		{
			for (Tool t : {pick, bend, vibrato, harmonic})
				apply(b, t, n);
		}
	};

} // namespace grmg
