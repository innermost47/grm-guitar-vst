// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// tab_import.hpp
//
// A tablature (models/tab.hpp) as the plugin's guitars: each six-string track a guitar (its tuning; a capo raises
// every fret), the score cut into patterns where a section, a signature, a tempo, a repeat or an ending starts. A
// repeated part becomes a pattern of its own (a pattern loops), and every guitar gets the same patterns, so that a
// key plays the same section on all of them. Patterns count quarters: bars of odd eighths are joined in pairs (two
// bars of 7/8 are one of 7 quarters). What cannot be kept is said in the report.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "../../constants/core.hpp"
#include "../../models/tab.hpp"
#include "../harmonics.hpp"
#include "../song.hpp"

namespace grmg
{

	class TabImport
	{
	public:
		static std::vector<models::TabGuitar> guitars(const models::TabScore &score, models::TabReport &report)
		{
			std::vector<models::TabGuitar> out;
			const auto parts = sections(score.bars, report);
			for (size_t t = 0; t < score.tracks.size(); ++t)
			{
				const auto &track = score.tracks[t];
				const std::string name = track.name.empty() ? "Track " + std::to_string(t + 1) : track.name;
				if (track.percussion)
				{
					report.lines.push_back(name + ": drums, left out");
					continue;
				}
				if (track.tuning.size() != NUM_STRINGS)
				{
					report.lines.push_back(name + ": " + std::to_string(track.tuning.size()) + " strings, left out (six-string guitars only)");
					continue;
				}
				if ((int)out.size() == TAB_MAX_GUITARS)
				{
					report.lines.push_back(name + ": left out (" + std::to_string(TAB_MAX_GUITARS) + " guitars at most)");
					continue;
				}
				models::TabGuitar g;
				g.name = name;
				for (int i = 0; i < NUM_STRINGS; ++i)
					g.open[(size_t)i] = std::clamp(track.tuning[(size_t)i], OPEN_NOTE_LOWEST, OPEN_NOTE_HIGHEST);
				int folded = 0;
				for (const auto &part : parts)
					g.patterns.push_back(pattern(score.bars, track, part, folded));
				if (folded > 0)
					report.lines.push_back(name + ": " + std::to_string(folded) + " notes past the " + std::to_string(NUM_FRETS - 1) +
										   "th fret played an octave lower");
				out.push_back(std::move(g));
			}
			if (out.empty())
				report.lines.push_back("No six-string guitar in this score");
			return out;
		}

		// where the patterns start: a section, a signature, a tempo, a repeat or an ending; at most TAB_MAX_PATTERNS
		// (the shortest neighbours joined, those of the same signature and tempo first), none longer than a song
		static std::vector<models::TabSection> sections(const std::vector<models::TabMasterBar> &bars, models::TabReport &report)
		{
			std::vector<models::TabSection> parts;
			for (int i = 0; i < (int)bars.size(); ++i)
			{
				if (parts.empty() || starts_section(bars, i) || parts.back().count == Song::MAX_BARS)
					parts.push_back({i, 0, bars[(size_t)i].marker});
				++parts.back().count;
			}
			const size_t before = parts.size();
			while (parts.size() > (size_t)TAB_MAX_PATTERNS)
			{
				size_t best = 0;
				int bestLength = 1 << 30;
				bool bestAlike = false;
				for (size_t k = 0; k + 1 < parts.size(); ++k)
				{
					const auto &a = bars[(size_t)parts[k].first], &b = bars[(size_t)parts[k + 1].first];
					const bool alike = a.quarters() == b.quarters() && a.tempo == b.tempo;
					const int length = parts[k].count + parts[k + 1].count;
					if (length <= Song::MAX_BARS && ((alike && !bestAlike) || (alike == bestAlike && length < bestLength)))
					{
						best = k;
						bestLength = length;
						bestAlike = alike;
					}
				}
				parts[best].count += parts[best + 1].count;
				parts.erase(parts.begin() + (std::ptrdiff_t)best + 1);
			}
			if (parts.size() < before)
				report.lines.push_back(std::to_string(before) + " sections joined into " + std::to_string(parts.size()) +
									   " patterns (" + std::to_string(TAB_MAX_PATTERNS) + " at most)");
			return parts;
		}

		// the beats a bar of `quarters` gives a pattern: itself, or the fewest bars that make whole quarters
		static int beats_per_bar(double quarters)
		{
			for (int k = 1; k <= TAB_MAX_BAR_GROUP; ++k)
			{
				const double v = k * quarters, whole = std::round(v);
				if (std::abs(v - whole) < 1e-6 && whole >= 1.0 && whole <= 12.0)
					return (int)whole;
			}
			return std::clamp((int)std::lround(quarters), 1, 12);
		}

	private:
		static bool starts_section(const std::vector<models::TabMasterBar> &bars, int i)
		{
			if (i == 0)
				return true;
			const auto &a = bars[(size_t)i - 1], &b = bars[(size_t)i];
			return !b.marker.empty() || a.quarters() != b.quarters() || a.tempo != b.tempo || b.repeat_open ||
				   a.repeat_close > 0 || a.alternate != b.alternate;
		}

		// the track's bars of one section, as a pattern
		static Song pattern(const std::vector<models::TabMasterBar> &bars, const models::TabTrack &track,
							const models::TabSection &part, int &folded)
		{
			Song s;
			s.name = part.name;
			const auto &head = bars[(size_t)part.first];
			s.tempo = head.tempo;
			s.beats_per_bar = beats_per_bar(head.quarters());
			std::array<int, NUM_STRINGS> last;
			last.fill(-1);
			double offset = 0.0;
			for (int b = part.first; b < part.first + part.count; ++b)
			{
				if ((size_t)b < track.bars.size())
					for (const auto &beat : track.bars[(size_t)b])
						for (const auto &n : beat.notes)
							place(s, track, offset + beat.start, beat.length, n, last, folded);
				offset += bars[(size_t)b].quarters();
			}
			s.bars = std::clamp((int)std::ceil(offset / s.beats_per_bar - 1e-9), 1, Song::MAX_BARS);
			s.sort();
			return s;
		}

		// a note of the track on the pattern (a tie lengthens the note before on its string)
		static void place(Song &s, const models::TabTrack &track, double start, double length, const models::TabNote &n,
						  std::array<int, NUM_STRINGS> &last, int &folded)
		{
			if (n.string < 0 || n.string >= NUM_STRINGS)
				return;
			const size_t i = (size_t)n.string;
			int fret = n.natural ? track.capo : n.fret + track.capo;
			while (fret > NUM_FRETS - 1)
			{
				fret -= 12;
				++folded;
			}
			if (n.tie && last[i] >= 0 && s.notes[(size_t)last[i]].fret == fret)
			{
				auto &held = s.notes[(size_t)last[i]];
				held.length = std::max(held.length, start + length - held.start);
				return;
			}
			models::RollNote r;
			r.string = n.string;
			r.fret = std::max(fret, 0);
			r.start = start;
			r.length = std::max(TAB_QUANTUM, length * (n.staccato ? TAB_STACCATO : 1.0));
			r.velocity = std::clamp(n.velocity, 0.05, 1.0);
			r.palm = n.palm;
			r.dead = n.dead;
			r.end = n.let_ring ? models::RollNote::ring : models::RollNote::stop;
			r.attack = n.attack;
			r.bend = n.bend;
			r.vibrato = std::clamp(n.vibrato, 0.0, VIBRATO_MAX_SEMITONES);
			if (n.natural)
			{
				r.harmonic = models::RollNote::touched;
				r.harmonic_n = Harmonics::natural_n((double)n.fret);
			}
			else
			{
				r.harmonic = n.harmonic;
				r.harmonic_n = n.harmonic_n;
			}
			last[i] = (int)s.notes.size();
			s.notes.push_back(r);
		}
	};

} // namespace grmg
