// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// tab_import.hpp
//
// A tablature (models/tab.hpp) as a song of the plugin: each six-string track a guitar (its tuning; a capo raises
// every fret), the score played through (its repeats unfolded, each pass taking its ending) and cut into sections
// where a section, a signature, a tempo, a repeat or an ending starts. A section played again, or written out again
// note for note, is the same pattern: the song keeps the order its patterns play in. Every guitar
// gets the same patterns, so that a key plays the same section on all of them. Patterns count quarters: bars of odd
// eighths are joined in pairs (two bars of 7/8 are one of 7 quarters). Each guitar takes the song's order as its
// arrangement. What cannot be kept is said in the report.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <string>
#include <utility>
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
			std::vector<int> order;
			const auto parts = cut(score, order, report);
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
				if ((int)out.size() == MAX_GUITARS)
				{
					report.lines.push_back(name + ": left out (" + std::to_string(MAX_GUITARS) + " guitars at most)");
					continue;
				}
				models::TabGuitar g;
				g.name = name;
				g.order = order;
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

		// the bars of the score in the order they play: each repeat as many times as it says, each pass through its
		// own ending (a repeat closing with no opening goes back to the start)
		static std::vector<int> unfold(const std::vector<models::TabMasterBar> &bars)
		{
			std::vector<int> played;
			const size_t limit = bars.size() * TAB_MAX_UNFOLD;
			int start = 0, pass = 1;
			bool back = false;
			for (int i = 0; i < (int)bars.size() && played.size() < limit;)
			{
				const auto &b = bars[(size_t)i];
				if (b.repeat_open && !back)
				{
					start = i;
					pass = 1;
				}
				back = false;
				if (b.alternate != 0 && (pass > 30 || !(b.alternate & (1 << (pass - 1)))))
				{
					++i; // not this pass's ending
					continue;
				}
				played.push_back(i);
				if (pass < b.repeat_close)
				{
					++pass;
					i = start;
					back = true;
					continue;
				}
				++i;
			}
			return played;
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
		// a run of the song: the score's bars it plays, and what they play (a bar's class: bars alike share one)
		struct Run
		{
			models::TabSection part;
			std::vector<int> key;
		};

		// the patterns of the song, and the order they play in
		static std::vector<models::TabSection> cut(const models::TabScore &score, std::vector<int> &order, models::TabReport &report)
		{
			const auto played = unfold(score.bars);
			const auto classes = bar_classes(score);
			std::vector<Run> runs;
			for (size_t k = 0; k < played.size(); ++k)
			{
				const int i = played[k];
				const bool jump = k > 0 && played[k - 1] + 1 != i;
				if (runs.empty() || jump || starts_section(score.bars, i) || (int)runs.back().part.bars.size() == Song::MAX_BARS)
					runs.push_back({{{}, score.bars[(size_t)i].marker}, {}});
				runs.back().part.bars.push_back(i);
				runs.back().key.push_back(classes[(size_t)i]);
			}
			const size_t before = distinct(runs);
			while (distinct(runs) > (size_t)MAX_PATTERNS)
			{
				const auto joined = join_best(score.bars, runs);
				if (joined.size() == runs.size())
					break; // every pair too long to join
				runs = joined;
			}
			const size_t after = distinct(runs);
			if (after < before)
				report.lines.push_back(std::to_string(before) + " sections joined into " + std::to_string(after) + " patterns (" +
									   std::to_string(MAX_PATTERNS) + " at most)");
			if (after > (size_t)MAX_PATTERNS)
				report.lines.push_back(std::to_string(after) + " patterns: more than " + std::to_string(MAX_PATTERNS) + " (sections too long to join)");
			std::map<std::vector<int>, int> ids;
			std::vector<models::TabSection> parts;
			for (const auto &r : runs)
			{
				auto found = ids.find(r.key);
				if (found == ids.end())
				{
					found = ids.emplace(r.key, (int)parts.size()).first;
					parts.push_back(r.part);
				}
				order.push_back(found->second);
			}
			return parts;
		}

		static size_t distinct(const std::vector<Run> &runs)
		{
			std::map<std::vector<int>, int> seen;
			for (const auto &r : runs)
				seen.emplace(r.key, 0);
			return seen.size();
		}

		// the song with one pair of sections joined wherever it follows on: the pair that leaves the fewest patterns
		// (those of the same signature and tempo first, then the shortest)
		static std::vector<Run> join_best(const std::vector<models::TabMasterBar> &bars, const std::vector<Run> &runs)
		{
			std::vector<Run> best = runs;
			size_t bestCount = runs.size() + 1, bestLength = 0;
			bool bestAlike = false;
			std::map<std::pair<std::vector<int>, std::vector<int>>, bool> tried;
			for (size_t k = 0; k + 1 < runs.size(); ++k)
			{
				const auto &a = runs[k], &b = runs[k + 1];
				const size_t length = a.key.size() + b.key.size();
				if (length > (size_t)Song::MAX_BARS || !tried.emplace(std::make_pair(a.key, b.key), true).second)
					continue;
				const auto &ha = bars[(size_t)a.part.bars.front()], &hb = bars[(size_t)b.part.bars.front()];
				const bool alike = ha.quarters() == hb.quarters() && ha.tempo == hb.tempo;
				const auto joined = join(runs, a.key, b.key);
				const size_t count = distinct(joined);
				if (count < bestCount || (count == bestCount && ((alike && !bestAlike) || (alike == bestAlike && length < bestLength))))
				{
					best = joined;
					bestCount = count;
					bestLength = length;
					bestAlike = alike;
				}
			}
			return best;
		}

		// every section `a` followed by a section `b`, as one
		static std::vector<Run> join(const std::vector<Run> &runs, const std::vector<int> &a, const std::vector<int> &b)
		{
			std::vector<Run> out;
			for (size_t k = 0; k < runs.size(); ++k)
			{
				out.push_back(runs[k]);
				if (k + 1 < runs.size() && runs[k].key == a && runs[k + 1].key == b)
				{
					auto &r = out.back();
					const auto &next = runs[++k];
					r.part.bars.insert(r.part.bars.end(), next.part.bars.begin(), next.part.bars.end());
					r.key.insert(r.key.end(), next.key.begin(), next.key.end());
				}
			}
			return out;
		}

		// each bar of the score, numbered so that bars playing the same thing on every track share a number
		static std::vector<int> bar_classes(const models::TabScore &score)
		{
			std::vector<int> classes(score.bars.size(), 0), first;
			for (size_t i = 0; i < score.bars.size(); ++i)
			{
				size_t c = 0;
				while (c < first.size() && !same_bar(score, (size_t)first[c], i))
					++c;
				if (c == first.size())
					first.push_back((int)i);
				classes[i] = (int)c;
			}
			return classes;
		}

		static bool same_bar(const models::TabScore &score, size_t a, size_t b)
		{
			const auto &x = score.bars[a], &y = score.bars[b];
			if (x.numerator != y.numerator || x.denominator != y.denominator || x.tempo != y.tempo)
				return false;
			for (const auto &t : score.tracks)
			{
				const bool hasA = a < t.bars.size(), hasB = b < t.bars.size();
				if (hasA != hasB || (hasA && !(t.bars[a] == t.bars[b])))
					return false;
			}
			return true;
		}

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
			const auto &head = bars[(size_t)part.bars.front()];
			s.tempo = head.tempo;
			s.beats_per_bar = beats_per_bar(head.quarters());
			std::array<int, NUM_STRINGS> last;
			last.fill(-1);
			double offset = 0.0;
			for (int b : part.bars)
			{
				if ((size_t)b < track.bars.size())
					for (const auto &beat : track.bars[(size_t)b])
						for (const auto &n : beat.notes)
							place(s, track, offset + beat.start, beat.length, n, last, folded);
				offset += bars[(size_t)b].quarters();
			}
			s.bars = std::clamp((int)std::ceil(offset / s.beats_per_bar - 1e-9), 1, Song::MAX_BARS);
			s.trim_overlaps(); // a let-ring note stops where its string is played again
			s.sort();
			return s;
		}

		// Bend points are fractions of a note's length. A tie extends the note, but the bend
		// written on each beat must still happen at that beat's original time.
		static void extend_bend(models::RollNote &held, const models::TabNote &next, double offset, double length)
		{
			for (auto &p : held.bend)
				p.at *= held.length / length;
			if (next.bend.empty())
				return; // the previous bend holds its final value
			auto append = [&](double at, double semitones)
			{
				if (held.bend.empty() || std::abs(held.bend.back().at - at) > 1e-9 ||
					std::abs(held.bend.back().semitones - semitones) > 1e-9)
					held.bend.push_back({at, semitones});
			};
			if (held.bend.empty())
				append(0.0, 0.0);
			// Keep the previous pitch until the tie, even if its last point was earlier.
			append(offset / length, held.bend.back().semitones);
			for (const auto &p : next.bend)
				append((offset + p.at * (length - offset)) / length, p.semitones);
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
				const double end = start + length - held.start;
				if (end > held.length)
				{
					extend_bend(held, n, std::max(held.length, start - held.start), end);
					held.length = end;
				}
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
