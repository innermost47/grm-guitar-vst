// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// live_hand.hpp
//
// The fretting hand of the live player (MIDI keys): the keys held on each string, in the order they came, and the
// style of playing the keyswitches chose (notes below any guitar, C-1 to F#-1). It says what a key does:
//   - a key struck: the pick (or a finger) strikes its string;
//   - a key that comes while one note is held alone (a line, not a chord: held at least LIVE_LEGATO_MIN_S), played
//     softly (at or under the legato velocity) or in the Legato or Slide style: the finger takes over the string that
//     note rings, hammering on, pulling off (within the hand's span) or sliding there;
//   - a key released while the note it took over is still held: the finger lifts back to that note (a trill).
// Plain state, no sound: the engine plays the gestures (FrettingHand).
#pragma once

#include <array>
#include <cstdlib>

#include "../constants/core.hpp"

namespace grmg
{

	class LiveHand
	{
	public:
		enum class Style
		{
			sustain, // struck, rings until the key is released
			palm,	 // struck under the palm
			dead,	 // struck while the fretting hand damps it (a dead note)
			legato,	 // a key over a held note: hammer-on or pull-off
			slide,	 // a key over a held note: the finger slides there
			pinch,	 // struck with the thumb touching the string just after the pick: a pinched harmonic
			harmonic // a finger lightly over the 12th fret of the note an octave below the key: the key's pitch, a harmonic
		};
		static constexpr int STYLES = 7;

		struct Key
		{
			int midi = -1, channel = 0, fret = 0;
			double velocity = 0.8;
			long pressed = 0;	// the engine's sample when it came
			bool legato = false; // born from the fretting hand (the finger goes back when it is released)
		};

		Style style = Style::sustain;

		// a keyswitch selects its style; false: the key is no keyswitch
		bool keyswitch(int midi)
		{
			if (midi < KEYSWITCH_FIRST || midi >= KEYSWITCH_FIRST + STYLES)
				return false;
			style = (Style)(midi - KEYSWITCH_FIRST);
			return true;
		}

		// a key at `velocity` asks the fretting hand to take over a held note (soft: the legato velocity, 0: never)
		bool wants_legato(double velocity, double soft) const
		{
			return style == Style::legato || style == Style::slide || (soft > 0.0 && velocity <= soft);
		}

		// the string a new key on `channel` can take over at sample `now`: the only one holding a key on that
		// channel, held long enough to be a line and not a chord (-1: none)
		int line_string(int channel, long now, double sr) const
		{
			int found = -1;
			for (int i = 0; i < NUM_STRINGS; ++i)
				for (int k = 0; k < count_[(size_t)i]; ++k)
				{
					const Key &key = held_[(size_t)i][(size_t)k];
					if (key.channel != channel)
						continue;
					if (found >= 0 && found != i)
						return -1; // a chord: no line to take over
					if ((double)(now - key.pressed) < LIVE_LEGATO_MIN_S * sr)
						return -1;
					found = i;
				}
			return found;
		}

		// whether the finger on `from` can reach `to` without moving the hand (a pull-off to the open string always can)
		static bool within_reach(int from, int to) { return to == 0 || std::abs(to - from) <= HAND_SPAN_FRETS; }

		void press(int string, const Key &key)
		{
			auto &n = count_[(size_t)string];
			if (n == MAX_HELD)
				drop(string, 0); // the oldest key of a full string is forgotten
			held_[(size_t)string][(size_t)n++] = key;
		}

		// the key sounding on `string` (the last one pressed), null: none
		const Key *top(int string) const
		{
			const int n = count_[(size_t)string];
			return n > 0 ? &held_[(size_t)string][(size_t)n - 1] : nullptr;
		}

		// the string holding key `midi` on `channel` (0: any channel), -1: none
		int string_of(int midi, int channel) const
		{
			for (int i = 0; i < NUM_STRINGS; ++i)
				for (int k = 0; k < count_[(size_t)i]; ++k)
				{
					const Key &key = held_[(size_t)i][(size_t)k];
					if ((midi < 0 || key.midi == midi) && (channel == 0 || key.channel == channel))
						return i;
				}
			return -1;
		}

		// key `midi` on `channel` released from `string`. Returns the key the finger lifts back to (the sounding key
		// was born from the fretting hand and a key is still held under it), null: the note ends or goes on as it is.
		// `sounding`: whether the released key was the one sounding.
		const Key *release(int string, int midi, int channel, bool &sounding, Key &released)
		{
			const int n = count_[(size_t)string];
			for (int k = n - 1; k >= 0; --k)
			{
				const Key &key = held_[(size_t)string][(size_t)k];
				if (key.midi != midi || (channel != 0 && key.channel != channel))
					continue;
				sounding = k == n - 1;
				released = key;
				drop(string, k);
				return sounding && released.legato ? top(string) : nullptr;
			}
			sounding = false;
			return nullptr;
		}

		// every key of `channel` (0: all) released at once (all notes off): no finger goes back
		void release_channel(int channel)
		{
			for (int i = 0; i < NUM_STRINGS; ++i)
				for (int k = count_[(size_t)i] - 1; k >= 0; --k)
					if (channel == 0 || held_[(size_t)i][(size_t)k].channel == channel)
						drop(i, k);
		}

		void clear_string(int string) { count_[(size_t)string] = 0; }
		void clear()
		{
			count_.fill(0);
		}

	private:
		static constexpr int MAX_HELD = 8;
		std::array<std::array<Key, MAX_HELD>, NUM_STRINGS> held_{};
		std::array<int, NUM_STRINGS> count_{};

		void drop(int string, int k)
		{
			auto &keys = held_[(size_t)string];
			auto &n = count_[(size_t)string];
			for (int j = k; j + 1 < n; ++j)
				keys[(size_t)j] = keys[(size_t)j + 1];
			--n;
		}
	};

} // namespace grmg
