// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// tab_export.hpp
//
// The plugin's guitars as a tablature (models/tab.hpp): each guitar a track, its patterns in the order its arrangement
// plays them (with none, each pattern once in turn). Section j of the score is entry j of every guitar's arrangement,
// side by side; a shorter pattern is repeated under a longer one, as the plugin plays them. A tablature gives all the
// notes of a beat one length: each bar is cut where a note starts or ends, a note going on past a cut is tied, and its
// bend is shared out between its pieces. Strums are written as their notes, with their stroke.
#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "../../constants/core.hpp"
#include "../../models/tab.hpp"
#include "../song.hpp"

namespace grmg
{

	class TabExport
	{
	public:
		static models::TabScore score(const std::vector<models::TabGuitar> &guitars, models::TabReport &report)
		{
			models::TabScore out;
			std::vector<std::vector<int>> orders;
			size_t sections = 0;
			for (const auto &g : guitars)
			{
				models::TabTrack t;
				t.name = g.name;
				t.tuning.assign(g.open.begin(), g.open.end());
				out.tracks.push_back(std::move(t));
				std::vector<int> order = g.order;
				if (order.empty())
					for (int k = 0; k < (int)g.patterns.size(); ++k)
						order.push_back(k);
				sections = std::max(sections, order.size());
				orders.push_back(std::move(order));
			}
			models::TabReport said;
			for (size_t j = 0; j < sections; ++j)
			{
				std::vector<const Song *> played;
				std::vector<int> numbers;
				for (size_t g = 0; g < guitars.size(); ++g)
				{
					const int k = j < orders[g].size() ? orders[g][j] : -1;
					const bool has = k >= 0 && (size_t)k < guitars[g].patterns.size();
					played.push_back(has ? &guitars[g].patterns[(size_t)k] : nullptr);
					numbers.push_back(k);
				}
				section(out, guitars, played, numbers, said);
			}
			for (const auto &line : said.lines) // a pattern played again says it once
				if (std::find(report.lines.begin(), report.lines.end(), line) == report.lines.end())
					report.lines.push_back(line);
			return out;
		}

	private:
		using Sounding = models::TabSounding;

		// one pattern of each guitar (none: it rests), side by side, as bars of the score
		static void section(models::TabScore &out, const std::vector<models::TabGuitar> &guitars, const std::vector<const Song *> &played,
							const std::vector<int> &numbers, models::TabReport &report)
		{
			const Song *lead = nullptr;
			int leadNumber = 0;
			double length = 0.0;
			for (size_t g = 0; g < played.size(); ++g)
				if (played[g])
				{
					if (!lead)
					{
						lead = played[g];
						leadNumber = numbers[g];
					}
					length = std::max(length, played[g]->length_beats());
				}
			if (!lead)
				return;
			const int bpb = lead->beats_per_bar;
			const int count = std::max(1, (int)std::ceil(length / bpb - 1e-9));
			for (int b = 0; b < count; ++b)
			{
				models::TabMasterBar bar;
				bar.numerator = bpb;
				bar.denominator = 4;
				bar.tempo = lead->tempo;
				if (b == 0)
					bar.marker = lead->name.empty() ? "Pattern " + std::to_string(leadNumber + 1) : lead->name;
				out.bars.push_back(bar);
			}
			for (size_t g = 0; g < guitars.size(); ++g)
			{
				auto &track = out.tracks[g];
				const Song *song = played[g];
				if (song && song->beats_per_bar != bpb)
					report.lines.push_back(guitars[g].name + ", pattern " + std::to_string(numbers[g] + 1) + ": " +
										   std::to_string(song->beats_per_bar) + " beats a bar, written in " + std::to_string(bpb));
				const auto notes = song ? sounding(*song, length) : std::vector<Sounding>{};
				for (int b = 0; b < count; ++b)
					track.bars.push_back(bar(notes, (double)b * bpb, (double)(b + 1) * bpb));
			}
		}

		static double quantize(double t) { return std::round(t / TAB_QUANTUM) * TAB_QUANTUM; }

		// what the pattern plays over `length` quarters (repeated if it is shorter), each string one note at a time
		static std::vector<Sounding> sounding(const Song &song, double length)
		{
			std::vector<Sounding> all;
			const double period = song.length_beats();
			for (double shift = 0.0; shift < length - 1e-9; shift += period)
			{
				for (const auto &n : song.notes)
				{
					models::TabNote t;
					t.string = n.string;
					t.fret = n.fret;
					t.velocity = n.velocity;
					t.dead = n.dead;
					t.palm = n.palm;
					t.let_ring = n.end == models::RollNote::ring;
					t.attack = n.attack;
					t.bend = n.bend;
					t.vibrato = n.vibrato;
					t.harmonic = n.harmonic;
					t.harmonic_n = n.harmonic_n;
					all.push_back({shift + n.start, shift + n.start + n.length, t, models::TabBeat::no_stroke});
				}
				for (const auto &s : song.strums)
					for (int i = 0; i < NUM_STRINGS; ++i)
						if (s.frets[(size_t)i] >= 0)
						{
							models::TabNote t;
							t.string = i;
							t.fret = s.frets[(size_t)i];
							t.velocity = s.velocity;
							t.palm = s.palm;
							all.push_back({shift + s.start, shift + s.start + s.length, t, song.up_at(s.start) ? models::TabBeat::up : models::TabBeat::down});
						}
				if (period <= 0.0)
					break;
			}
			for (auto &a : all)
			{
				a.start = quantize(a.start);
				a.end = std::min(quantize(a.end), quantize(length));
			}
			std::stable_sort(all.begin(), all.end(), [](const Sounding &a, const Sounding &b)
							 { return a.start < b.start; });
			// a string plays one note at a time: a note ends where the next one on its string starts
			for (size_t a = 0; a < all.size(); ++a)
				for (size_t b = a + 1; b < all.size(); ++b)
					if (all[b].note.string == all[a].note.string && all[b].start > all[a].start - 1e-9)
					{
						all[a].end = std::min(all[a].end, all[b].start);
						break;
					}
			all.erase(std::remove_if(all.begin(), all.end(), [](const Sounding &s)
									 { return s.end <= s.start + 1e-9; }),
					  all.end());
			return all;
		}

		// one bar [from, to): its beats, cut where a note starts or ends
		static std::vector<models::TabBeat> bar(const std::vector<Sounding> &notes, double from, double to)
		{
			std::vector<double> cuts{from, to};
			for (const auto &n : notes)
				for (double t : {n.start, n.end})
					if (t > from + 1e-9 && t < to - 1e-9)
						cuts.push_back(t);
			std::sort(cuts.begin(), cuts.end());
			cuts.erase(std::unique(cuts.begin(), cuts.end(), [](double a, double b)
								   { return std::abs(a - b) < 1e-9; }),
					   cuts.end());
			std::vector<models::TabBeat> beats;
			for (size_t c = 0; c + 1 < cuts.size(); ++c)
			{
				const double a = cuts[c], b = cuts[c + 1];
				models::TabBeat beat;
				beat.start = a - from;
				beat.length = b - a;
				for (int i = 0; i < NUM_STRINGS; ++i)
				{
					const Sounding *on = nullptr;
					for (const auto &n : notes)
						if (n.note.string == i && n.start <= a + 1e-9 && n.end > a + 1e-9)
							on = &n;
					if (!on)
						continue;
					models::TabNote t = on->note;
					t.tie = on->start < a - 1e-9;
					t.bend = bend_part(on->note.bend, on->end - on->start, a - on->start, b - on->start);
					if (t.tie)
					{
						t.attack = models::RollNote::picked;
						t.harmonic = models::RollNote::no_harmonic;
						t.harmonic_n = 0;
					}
					else if (on->stroke != models::TabBeat::no_stroke)
						beat.stroke = on->stroke;
					beat.notes.push_back(t);
				}
				beats.push_back(std::move(beat));
			}
			return beats;
		}

		// the part of a bend (points over a note of `length`) from `a` to `b` of it, over that piece
		static std::vector<models::BendPoint> bend_part(const std::vector<models::BendPoint> &bend, double length, double a, double b)
		{
			if (bend.empty() || length <= 0.0)
				return {};
			if (a <= 1e-9 && b >= length - 1e-9)
				return bend; // the whole note in one piece
			auto value = [&](double at)
			{
				if (at <= bend.front().at)
					return bend.front().semitones;
				for (size_t k = 1; k < bend.size(); ++k)
					if (at <= bend[k].at)
					{
						const double span = bend[k].at - bend[k - 1].at;
						const double w = span > 0.0 ? (at - bend[k - 1].at) / span : 1.0;
						return bend[k - 1].semitones + w * (bend[k].semitones - bend[k - 1].semitones);
					}
				return bend.back().semitones;
			};
			const double fa = a / length, fb = b / length, span = fb - fa;
			std::vector<models::BendPoint> out{{0.0, value(fa)}};
			for (const auto &p : bend)
				if (p.at > fa + 1e-9 && p.at < fb - 1e-9)
					out.push_back({(p.at - fa) / span, p.semitones});
			out.push_back({1.0, value(fb)});
			bool any = false;
			for (const auto &p : out)
				any |= p.semitones > 0.0;
			return any ? out : std::vector<models::BendPoint>{};
		}
	};

} // namespace grmg
