// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// gp_reader.hpp
//
// A Guitar Pro 3, 4 or 5 file (.gp3, .gp4, .gp5; TuxGuitar writes .gp5 too) as a tablature (models/tab.hpp). The
// format, after the reading of PyGuitarPro (LGPL-3.0, github.com/Perlence/PyGuitarPro): a header (texts, tempo,
// 64 MIDI channels), the bars' headers (signature, repeats, endings, sections), the tracks (strings and their tuning
// from the highest, capo), then every bar of every track: its beats (one voice, two from Guitar Pro 5), each with its
// notes and effects. A hammer-on or a slide is written on the note it leaves: it becomes the next note's attack. A
// tempo change sits in a beat: it starts the bar it opens, or the next one. What the roll cannot play (grace notes,
// tremolo picking, trills, the whammy bar) is counted in the report.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "../../constants/core.hpp"
#include "../../models/tab.hpp"
#include "../harmonics.hpp"
#include "gp_bytes.hpp"

namespace grmg
{

	class GpReader
	{
	public:
		// throws std::runtime_error on a file it cannot read; `unread`, if given, gets the bytes left after the score
		static models::TabScore read(const std::vector<std::uint8_t> &bytes, models::TabReport &report, size_t *unread = nullptr)
		{
			GpReader r(bytes);
			auto score = r.song();
			r.say(report);
			if (unread)
				*unread = bytes.size() - r.in.position();
			return score;
		}

	private:
		GpBytes in;
		int major = 5, minor = 0;
		models::TabScore score;
		double tempo = 120.0;
		std::vector<std::pair<int, double>> tempos; // (bar, beat in it), with tempo_values
		std::vector<double> tempo_values;
		// per track and string (from the lowest): the last fret, the attack a hammer-on or a slide left to the next note
		std::vector<std::array<int, 7>> last_fret, pending;
		int graces = 0, tremolos = 0, trills = 0, whammies = 0;

		explicit GpReader(const std::vector<std::uint8_t> &bytes) : in(bytes) {}

		bool v5() const { return major >= 5; }
		bool v5_1() const { return major == 5 && minor > 0; } // 5.10 and later

		void say(models::TabReport &report) const
		{
			auto count = [&](int n, const char *one, const char *many, const char *outcome)
			{
				if (n > 0)
					report.lines.push_back(std::to_string(n) + " " + (n == 1 ? one : many) + ": " + outcome);
			};
			count(graces, "grace note", "grace notes", "left out");
			count(tremolos, "tremolo-picked note", "tremolo-picked notes", "played once");
			count(trills, "trill", "trills", "played as the note trilled");
			count(whammies, "whammy bar move", "whammy bar moves", "left out");
		}

		models::TabScore song()
		{
			version();
			if (v5())
			{
				info(true);
				lyrics();
				if (v5_1())
				{
					in.i32();
					in.i32();
					in.skip(11); // the master equalizer
				}
				page_setup();
				in.int_byte_string(); // the tempo's name
				tempo = in.i32();
				if (v5_1())
					in.flag();
				in.i8();  // key
				in.i32(); // octave
			}
			else
			{
				info(false);
				in.flag(); // triplet feel
				if (major == 4)
					lyrics();
				tempo = in.i32();
				in.i32(); // key
				if (major == 4)
					in.i8();
			}
			std::array<int, 64> instruments{};
			for (auto &ins : instruments)
			{
				ins = in.i32();
				in.skip(6 + 2);
			}
			if (v5())
			{
				in.skip(19 * 2); // directions (coda, segno...)
				in.i32();		 // reverb
			}
			const int bars = in.i32(), tracks = in.i32();
			if (bars < 0 || tracks < 0 || bars > 100000 || tracks > 1000)
				throw std::runtime_error("not a Guitar Pro file");
			for (int b = 0; b < bars; ++b)
				header(b);
			for (int t = 0; t < tracks; ++t)
				track(t, bars);
			if (v5())
				in.skip(v5_1() ? 1 : 2);
			for (int b = 0; b < bars; ++b)
				for (int t = 0; t < tracks; ++t)
					measure(b, t);
			// the tempo of each bar
			double now = tempo;
			for (int b = 0; b < bars; ++b)
			{
				for (size_t k = 0; k < tempos.size(); ++k)
					if (tempos[k].first == b && tempos[k].second < 1e-9)
						now = tempo_values[k];
				score.bars[(size_t)b].tempo = now;
				for (size_t k = 0; k < tempos.size(); ++k)
					if (tempos[k].first == b && tempos[k].second >= 1e-9)
						now = tempo_values[k];
			}
			for (auto &t : score.tracks)
				for (auto &bar : t.bars)
					std::stable_sort(bar.begin(), bar.end(), [](const models::TabBeat &a, const models::TabBeat &b)
									 { return a.start < b.start; });
			return score;
		}

		void version()
		{
			const std::string v = in.byte_string(30);
			if (v.rfind("CLIPBOARD", 0) == 0)
				throw std::runtime_error("a Guitar Pro clipboard, not a file");
			const size_t at = v.find(" v");
			if (v.find("GUITAR PRO") == std::string::npos || at == std::string::npos || at + 2 >= v.size())
				throw std::runtime_error("not a Guitar Pro 3, 4 or 5 file");
			major = v[at + 2] - '0';
			const size_t dot = v.find('.', at);
			minor = dot != std::string::npos ? std::atoi(v.c_str() + dot + 1) : 0;
			if (major < 3 || major > 5)
				throw std::runtime_error("Guitar Pro " + std::to_string(major) + " is not read here");
		}

		void info(bool music)
		{
			score.title = in.int_byte_string();
			in.int_byte_string(); // subtitle
			score.artist = in.int_byte_string();
			for (int k = 0; k < (music ? 6 : 5); ++k) // album, words, (music), copyright, tab, instructions
				in.int_byte_string();
			const int notices = in.i32();
			for (int k = 0; k < notices; ++k)
				in.int_byte_string();
		}

		void lyrics()
		{
			in.i32();
			for (int k = 0; k < 5; ++k)
			{
				in.i32();
				in.int_string();
			}
		}

		void page_setup()
		{
			in.skip(4 * 7 + 2);
			for (int k = 0; k < 10; ++k)
				in.int_byte_string();
		}

		void header(int b)
		{
			if (v5() && b > 0)
				in.skip(1);
			const std::uint8_t flags = in.u8();
			models::TabMasterBar bar = b > 0 ? score.bars.back() : models::TabMasterBar{};
			bar.marker.clear();
			bar.repeat_open = false;
			bar.repeat_close = 0;
			bar.alternate = 0;
			if (flags & 0x01)
				bar.numerator = in.i8();
			if (flags & 0x02)
				bar.denominator = in.i8();
			bar.repeat_open = (flags & 0x04) != 0;
			if (flags & 0x08)
				bar.repeat_close = std::max(2, in.i8() + (v5() ? 0 : 1)); // Guitar Pro 3 and 4 count the repeats, 5 the times
			if (!v5())
			{
				if (flags & 0x10)
					bar.alternate = endings(in.u8());
				if (flags & 0x20)
					bar.marker = marker();
				if (flags & 0x40)
					in.skip(2);
			}
			else
			{
				if (flags & 0x20)
					bar.marker = marker();
				if (flags & 0x40)
					in.skip(2);
				if (flags & 0x10)
					bar.alternate = in.u8();
				if (flags & 0x03)
					in.skip(4); // beams
				if (!(flags & 0x10))
					in.skip(1);
				in.skip(1); // triplet feel
			}
			if (bar.numerator <= 0 || bar.denominator <= 0)
				throw std::runtime_error("a bar without a signature");
			score.bars.push_back(bar);
		}

		// Guitar Pro 3 and 4 count the endings: those not yet taken since the repeat opened
		int endings(int count) const
		{
			int taken = 0;
			for (auto it = score.bars.rbegin(); it != score.bars.rend(); ++it)
			{
				if (it->repeat_open)
					break;
				taken |= it->alternate;
			}
			return ((1 << count) - 1) ^ taken;
		}

		std::string marker()
		{
			std::string name = in.int_byte_string();
			in.skip(4); // colour
			return name;
		}

		void track(int t, int bars)
		{
			if (v5() && (t == 0 || !v5_1()))
				in.skip(1);
			const std::uint8_t flags = in.u8();
			models::TabTrack track;
			track.percussion = (flags & 0x01) != 0;
			track.name = in.byte_string(40);
			const int strings = in.i32();
			std::array<int, 7> tuning{};
			for (auto &n : tuning)
				n = in.i32();
			if (strings < 1 || strings > 7)
				throw std::runtime_error("a track with " + std::to_string(strings) + " strings");
			for (int s = strings - 1; s >= 0; --s) // the file lists them from the highest
				track.tuning.push_back(tuning[(size_t)s]);
			in.i32();						  // MIDI port
			const int channel = in.i32() - 1; // and channel
			in.i32();
			track.percussion |= channel % 16 == 9;
			in.i32(); // frets
			track.capo = std::max(0, (int)in.i32());
			in.skip(4); // colour
			if (v5())
			{
				in.skip(2 + 3 + 4 * 3 + 12);
				in.skip(4 * 3);
				if (v5_1())
				{
					in.i32();
					in.skip(4); // equalizer
					in.int_byte_string();
					in.int_byte_string();
				}
				else
					in.skip(2 + 1);
			}
			track.bars.resize((size_t)bars);
			score.tracks.push_back(std::move(track));
			std::array<int, 7> none;
			none.fill(-1);
			last_fret.push_back(none);
			pending.push_back(std::array<int, 7>{});
		}

		void measure(int b, int t)
		{
			for (int v = 0; v < (v5() ? 2 : 1); ++v)
			{
				const int beats = in.i32();
				if (beats < 0 || beats > 10000)
					throw std::runtime_error("a bar with " + std::to_string(beats) + " beats");
				double start = 0.0;
				for (int k = 0; k < beats; ++k)
					start += beat(b, t, start);
			}
			if (v5() && !in.done())
				in.u8(); // line break
		}

		// one beat at `start` of bar b of track t; how long it lasts
		double beat(int b, int t, double start)
		{
			const std::uint8_t flags = in.u8();
			const int status = (flags & 0x40) ? in.u8() : 1; // 0 empty, 1 notes, 2 rest
			double length = 4.0 / (double)(1 << std::clamp(in.i8() + 2, 0, 8));
			if (flags & 0x01)
				length *= 1.5;
			if (flags & 0x20)
				length *= tuplet(in.i32());
			if (flags & 0x02)
				chord();
			if (flags & 0x04)
				in.int_byte_string();
			BeatEffects fx;
			if (flags & 0x08)
				fx = beat_effects();
			if (flags & 0x10)
				mix(b, start);
			models::TabBeat beat;
			beat.start = start;
			beat.length = length;
			beat.stroke = fx.stroke;
			auto &track = score.tracks[(size_t)t];
			const int strings = (int)track.tuning.size();
			const std::uint8_t used = in.u8();
			for (int number = 1; number <= strings; ++number)
				if (used & (1 << (7 - number)))
					beat.notes.push_back(note(t, strings - number, fx));
			if (v5())
			{
				const std::int16_t flags2 = in.i16();
				if (flags2 & 0x800)
					in.u8();
			}
			if (status == 0)
				return 0.0;
			if (status == 2)
				beat.notes.clear();
			track.bars[(size_t)b].push_back(std::move(beat));
			return length;
		}

		static double tuplet(int enters)
		{
			switch (enters)
			{
			case 3:
				return 2.0 / 3.0;
			case 5:
			case 6:
			case 7:
				return 4.0 / enters;
			case 9:
			case 10:
			case 11:
			case 12:
			case 13:
				return 8.0 / enters;
			default:
				return 1.0;
			}
		}

		void chord()
		{
			const bool modern = in.flag();
			if (!modern)
			{
				in.int_byte_string();
				if (in.i32() != 0)
					in.skip(6 * 4);
				return;
			}
			if (major == 3)
			{
				in.skip(1 + 3 + 4 * 5 + 1);
				in.byte_string(22);
				in.skip(4 * 3 + 4 + 6 * 4 + 4 + 2 * 4 * 3 + 7 + 1);
			}
			else
			{
				in.skip(1 + 3 + 3 + 4 + 4 + 1);
				in.byte_string(22);
				in.skip(3 + 4 + 7 * 4 + 1 + 5 * 3 + 7 + 1 + 7 + 1);
			}
		}

		// what a beat's effects give its notes
		struct BeatEffects
		{
			int stroke = models::TabBeat::no_stroke;
			bool vibrato = false, wide = false, natural = false, artificial = false, tap = false;
		};

		BeatEffects beat_effects()
		{
			BeatEffects fx;
			const std::uint8_t f1 = in.u8();
			if (major == 3)
			{
				fx.vibrato = (f1 & 0x01) != 0;
				fx.wide = (f1 & 0x02) != 0;
				fx.natural = (f1 & 0x04) != 0;
				fx.artificial = (f1 & 0x08) != 0;
				if (f1 & 0x20)
				{
					const std::uint8_t slap = in.u8();
					in.i32();
					whammies += slap == 0;
					fx.tap = slap == 1;
				}
			}
			else
			{
				const std::uint8_t f2 = in.u8();
				fx.wide = (f1 & 0x02) != 0;
				if (f1 & 0x20)
					fx.tap = in.i8() == 1;
				if (f2 & 0x04)
				{
					bend();
					++whammies;
				}
				if (f1 & 0x40)
					fx.stroke = stroke();
				if (f2 & 0x02)
					in.i8();
				return fx;
			}
			if (f1 & 0x40)
				fx.stroke = stroke();
			return fx;
		}

		int stroke()
		{
			const int down = in.i8(), up = in.i8();
			// Guitar Pro 5 writes them the other way round
			const bool upward = v5() ? down > 0 : up > 0;
			const bool downward = v5() ? up > 0 : down > 0;
			return upward ? models::TabBeat::up : downward ? models::TabBeat::down
														  : models::TabBeat::no_stroke;
		}

		void mix(int b, double start)
		{
			in.i8(); // instrument
			if (v5())
			{
				in.skip(4 * 3);
				if (v5_1())
					in.i32();
				else
					in.skip(2 + 1 + 1);
			}
			std::array<int, 6> values{};
			for (auto &v : values)
				v = in.i8();
			if (v5())
				in.int_byte_string();
			const int bpm = in.i32();
			for (int v : values)
				if (v >= 0)
					in.i8();
			if (bpm >= 0)
			{
				in.i8();
				if (v5_1())
					in.flag();
				tempos.emplace_back(b, start);
				tempo_values.push_back((double)bpm);
			}
			if (major >= 4)
				in.i8(); // which tracks
			if (v5())
			{
				in.i8(); // wah
				if (v5_1())
				{
					in.int_byte_string();
					in.int_byte_string();
				}
			}
		}

		std::vector<models::BendPoint> bend()
		{
			in.i8();
			in.i32();
			const int count = in.i32();
			if (count < 0 || count > 1000)
				throw std::runtime_error("a bend of " + std::to_string(count) + " points");
			std::vector<models::BendPoint> points;
			for (int k = 0; k < count; ++k)
			{
				const double at = in.i32() / 60.0, value = in.i32() / 50.0; // 60 steps a note, 100 a tone
				in.flag();
				points.push_back({std::clamp(at, 0.0, 1.0), std::clamp(value, 0.0, BEND_MAX_SEMITONES)});
			}
			return points;
		}

		models::TabNote note(int t, int s, const BeatEffects &fx)
		{
			models::TabNote n;
			n.string = s;
			const std::uint8_t flags = in.u8();
			const bool accent = (flags & 0x40) || (v5() && (flags & 0x02));
			const bool ghost = (flags & 0x04) != 0;
			const int type = (flags & 0x20) ? in.u8() : 1; // 1 normal, 2 tie, 3 dead
			if (!v5() && (flags & 0x01))
				in.skip(2);
			const int dynamic = (flags & 0x10) ? in.i8() : 6; // forte
			const int fret = (flags & 0x20) ? in.i8() : 0;
			if (flags & 0x80)
				in.skip(2); // fingering
			if (v5() && (flags & 0x01))
				in.f64();
			if (v5())
				in.u8();
			auto &last = last_fret[(size_t)t][(size_t)s];
			auto &next = pending[(size_t)t][(size_t)s];
			n.tie = type == 2;
			n.dead = type == 3;
			n.fret = n.tie && last >= 0 ? last : std::max(0, fret);
			n.velocity = TAB_DYNAMICS[std::clamp(dynamic - 1, 0, 7)];
			if (ghost)
				n.velocity = TAB_GHOST_VELOCITY;
			if (accent)
				n.velocity = std::min(1.0, n.velocity * TAB_ACCENT_GAIN);
			if (!n.tie)
			{
				n.attack = fx.tap && !n.dead && n.fret > 0 ? models::RollNote::tap : next;
				next = models::RollNote::picked;
			}
			if (fx.vibrato)
				n.vibrato = TAB_VIBRATO;
			if (fx.wide)
				n.vibrato = TAB_WIDE_VIBRATO;
			n.natural = fx.natural;
			if (fx.artificial)
			{
				n.harmonic = models::RollNote::touched;
				n.harmonic_n = 2;
			}
			if (flags & 0x08)
				note_effects(n, t, next);
			last = n.fret;
			return n;
		}

		void note_effects(models::TabNote &n, int t, int &next)
		{
			const std::uint8_t f1 = in.u8();
			const std::uint8_t f2 = major == 3 ? 0 : in.u8();
			if (f1 & 0x02)
				next = models::RollNote::legato; // hammer-on or pull-off to the next note
			n.let_ring = (f1 & 0x08) != 0;
			if (f1 & 0x01)
				n.bend = bend();
			if (f1 & 0x10)
			{
				in.skip(v5() ? 5 : 4);
				++graces;
			}
			if (major == 3)
			{
				if (f1 & 0x04)
					next = models::RollNote::slide;
				return;
			}
			n.staccato = (f2 & 0x01) != 0;
			n.palm = (f2 & 0x02) != 0;
			if (f2 & 0x40)
				n.vibrato = std::max(n.vibrato, TAB_VIBRATO);
			if (f2 & 0x04)
			{
				in.i8();
				++tremolos;
			}
			if (f2 & 0x08)
				slides(n, next);
			if (f2 & 0x10)
				harmonic(n, t);
			if (f2 & 0x20)
			{
				in.skip(2);
				++trills;
			}
		}

		void slides(models::TabNote &n, int &next)
		{
			if (v5())
			{
				const std::uint8_t kinds = in.u8();
				if (kinds & 0x03) // shift or legato slide to the next note
					next = models::RollNote::slide;
				if (kinds & 0x30) // into this note, from below or above
					n.attack = models::RollNote::slide;
				return;
			}
			const int kind = in.i8(); // -2 from above, -1 from below, 1 shift, 2 legato, 3 and 4 out
			if (kind == 1 || kind == 2)
				next = models::RollNote::slide;
			else if (kind < 0)
				n.attack = models::RollNote::slide;
		}

		void harmonic(models::TabNote &n, int t)
		{
			const int kind = in.i8();
			const int pitch = score.tracks[(size_t)t].tuning[(size_t)n.string] + n.fret;
			auto touched = [&](int rank)
			{
				n.harmonic = models::RollNote::touched;
				n.harmonic_n = std::clamp(rank, 2, HARMONIC_MAX_N);
			};
			if (kind == 1)
				n.natural = true;
			else if (kind == 4 || kind == 5)
				n.harmonic = models::RollNote::pinch; // pinched, or semi-harmonic
			else if (v5() && kind == 2)
			{ // artificial: the harmonic's pitch class and octave over the note
				int semitone = in.u8();
				semitone += in.i8(); // its accidental
				const int octave = in.u8();
				const int above = ((semitone - pitch) % 12 + 12) % 12 + 12 * (octave == 2 ? 2 : 1);
				touched((int)std::lround(std::pow(2.0, above / 12.0)));
			}
			else if (kind == 3)
				touched(v5() ? Harmonics::natural_n((double)(in.u8() - n.fret)) : 2); // tapped
			else if (kind == 15)
				touched(3);
			else if (kind == 17)
				touched(4);
			else if (kind == 22)
				touched(2);
		}
	};

} // namespace grmg
