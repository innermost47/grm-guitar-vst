// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// engine.hpp
//
// Real-time guitar engine (no JUCE inside, so that it can be tested and rendered offline).
//
// The split that makes a GRM guitar playable in real time:
//   - the GRM networks are solved when something changes, never in the audio callback: their results are a
//     Model (strings at every fret, attack, palm, fingers, body, room) and a Performance (the guitar roll
//     turned into what the hands do);
//   - the audio callback only runs the strings: each string is a bank of modes pushing on the bridge;
//     the strings that nobody plays answer the others through the bridge (sympathetic strings).
// Its output is the force of the strings on the bridge (newtons, mono). The body and the room are impulse
// responses from their networks (Model::body_ir, Model::room_ir), applied by a convolution after it.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <memory>
#include <vector>

#include "amp/amp_rig.hpp"
#include "feedback.hpp"
#include "fretted_intonation.hpp"
#include "guitar_circuit.hpp"
#include "live_hand.hpp"
#include "performance.hpp"
#include "feel_generator.hpp"
#include "smoothed.hpp"
#include "voice.hpp"
#include "../constants/core.hpp"

namespace grmg
{

	// One object handed from a background thread to the audio thread without locks: the worker posts, the
	// audio thread takes the newest between two blocks, the worker frees what the audio thread let go.
	template <class T>
	class Mailbox
	{
	public:
		~Mailbox()
		{
			delete pending_.load();
			delete trash_.load();
			delete current_;
		}
		void post(T *p)
		{ // worker
			collect();
			delete pending_.exchange(p);
		}
		void collect() { delete trash_.exchange(nullptr); } // worker
		T *take()
		{ // audio thread
			if (trash_.load() == nullptr)
				if (T *p = pending_.exchange(nullptr))
				{
					trash_.store(current_);
					current_ = p;
				}
			return current_;
		}
		T *current() const { return current_; }

	private:
		std::atomic<T *> pending_{nullptr}, trash_{nullptr};
		T *current_ = nullptr;
	};

	class Engine
	{
	public:
		enum class MidiStrings
		{
			automatic,
			channel_per_string
		};
		MidiStrings midi_strings = MidiStrings::automatic;
		bool live_palm = false;
		double live_velocity_curve = 1.0;
		double bend_range = LIVE_BEND_RANGE;			 // the pitch wheel's top (semitones)
		double legato_velocity = LIVE_LEGATO_VELOCITY; // a key over a held note at or under it: hammer-on, pull-off
		models::Voicing voicing;   // the strings' two planes (set live from the sliders)
		models::GuitarKnobs knobs; // the guitar's volume and tone (set live from the knobs)

		std::array<std::atomic<int>, NUM_STRINGS> shown_fret{};
		std::array<std::atomic<float>, NUM_STRINGS> shown_level{};
		std::atomic<double> shown_beat{-1.0};

		void prepare(double sample_rate)
		{
			sr_ = sample_rate;
			for (auto &b : string_force_)
				b.assign(BLOCK, 0.0);
			total_.assign(BLOCK, 0.0);
			others_.assign(BLOCK, 0.0);
			mix_.assign(BLOCK, 0.0);
			for (auto &v : voices_)
				v.active = false;
			for (auto &v : fading_)
				v.active = false;
			for (auto &s : squeaks_)
				s.clear();
			circuit_ = GuitarCircuit{};
			switching_ = 0.0;
			knob_volume_.prepare(sample_rate, KNOB_GLIDE_S);
			knob_tone_.prepare(sample_rate, KNOB_GLIDE_S);
			knob_volume_.jump(knobs.volume);
			knob_tone_.jump(knobs.tone);
			wired_knobs_ = knobs;
			sym_set_ = false;

			amp_proc_.prepare(sample_rate);

			feedback_proc_.prepare(sample_rate);
			fb_force_.fill(0.0);
		}

		void set_model(const Model *m)
		{
			if (m == model_)
				return;
			const Model *prev = model_;
			model_ = m;

			// the guitar's circuit, from its pickups to the amplifier's input: rewired (a pickup switched, another type,
			// another cable), the old circuit fades out under the new one as a selector's contacts would
			if (model_ && (!prev || !Model::same_pickups(prev->s, model_->s)))
			{
				const bool was_heard = prev && std::any_of(circuit_.on().begin(), circuit_.on().end(), [](bool on) { return on; });
				if (was_heard)
				{
					switched_ = circuit_;
					switching_ = 1.0;
				}
				circuit_.set(model_->wiring, wired_knobs_, sr_);
			}

			if (model_ && !sym_set_)
			{
				for (int i = 0; i < NUM_STRINGS; ++i)
					free_string(i, 0, 0.05);
				sym_set_ = true;
			}

			if (model_ && model_->amp_active)
				amp_proc_.set_model(model_->amp);

			if (model_)
			{
				feedback_proc_.set_model(model_->feedback);
			}
		}

		void set_performance(const Performance *p, bool carry = false)
		{
			if (p == perf_)
				return;
			pending_count_ = 0;
			if (carry && perf_ && expected_beat_ >= 0)
				carry_endings();
			for (auto &s : squeaks_)
				s.clear();
			perf_ = p;
			relocate_ = true;
		}
		const Model *model() const { return model_; }
		const Performance *performance() const { return perf_; }

		void note_on(int midi, double velocity, int channel = 1)
		{
			if (!model_)
				return;
			if (hand_.keyswitch(midi))
			{
				follow_palm(); // the palm lands (or leaves) with the keyswitch, before the notes that follow it
				return;
			}
			const Model &m = *model_;
			// a line: the finger takes over the string the one held note rings (within the hand's span; a slide goes
			// anywhere up the neck)
			int string = -1;
			bool legato = false;
			if (hand_.wants_legato(velocity, legato_velocity))
			{
				const int line = midi_strings == MidiStrings::channel_per_string ? (channel >= 1 && channel <= 6 ? 6 - channel : -1)
																				 : hand_.line_string(channel, clock_, sr_);
				const LiveHand::Key *held = line >= 0 ? hand_.top(line) : nullptr;
				if (held && voices_[(size_t)line].active && (double)(clock_ - held->pressed) >= LIVE_LEGATO_MIN_S * sr_)
				{
					const int to = midi - m.open_midi(line), from = voices_[(size_t)line].what.fret;
					const bool slide = hand_.style == LiveHand::Style::slide && from > 0 && to > 0;
					if (to >= 0 && to < NUM_FRETS && (slide || LiveHand::within_reach(from, to)))
					{
						string = line;
						legato = true;
					}
				}
			}
			// a harmonic of the octave: the note an octave below, touched over its 12th fret
			const bool octave = !legato && hand_.style == LiveHand::Style::harmonic;
			const int stopped = octave ? midi - 12 : midi;
			if (string < 0)
				string = choose_string(stopped, channel);
			if (string < 0)
				return;
			const int fret = stopped - m.open_midi(string);
			if (fret < 0 || fret >= NUM_FRETS)
				return;
			auto &voice = voices_[(size_t)string];
			if (legato)
				finger_to(string, voice.what.fret, fret, velocity, hand_.style == LiveHand::Style::slide);
			else
			{
				hand_.clear_string(string); // struck again, the string forgets the keys it had
				strike_harmonic(string, fret, velocity);
				if (hand_.style == LiveHand::Style::dead)
					schedule(DEAD_TOUCH, string, nullptr);
			}
			voice.note = midi;
			voice.note_channel = channel;
			hand_.press(string, {midi, channel, fret, velocity, clock_, legato});
			follow_wheels(voice, !legato);
		}
		bool holds_midi_note(int channel, int pitch) const
		{
			return hand_.string_of(pitch, channel) >= 0 || std::any_of(voices_.begin(), voices_.end(), [=](const auto &voice)
																			{ return voice.holds_midi_note(channel, pitch); });
		}
		void note_off(int midi, int channel = 0)
		{
			// the keys of the fretting hand: a finger lifts back to the note it took over (a trill); every key of the
			// channel (midi < 0) only leaves
			if (midi < 0)
				hand_.release_channel(channel);
			for (int string; midi >= 0 && (string = hand_.string_of(midi, channel)) >= 0;)
			{
				bool sounding = false;
				LiveHand::Key released;
				const LiveHand::Key *back = hand_.release(string, midi, channel, sounding, released);
				auto &voice = voices_[(size_t)string];
				if (back && voice.active)
				{
					finger_to(string, voice.what.fret, back->fret, released.velocity, hand_.style == LiveHand::Style::slide);
					voice.note = back->midi;
					voice.note_channel = back->channel;
				}
			}
			for (auto &voice : voices_)
				if (voice.holds_midi_note(channel, midi))
					voice.damp();
		}
		void note_off_channel(int channel) { note_off(-1, channel); }

		// the pitch wheel on `channel` (-1 .. 1): its upper half bends the notes held there, up to `bend_range`
		// semitones (a finger only raises a note: the lower half leaves them), as far as the finger reaches
		void pitch_wheel(int channel, double value)
		{
			wheel_bend_[(size_t)std::clamp(channel, 0, 16)] = std::max(value, 0.0) * bend_range;
			for (auto &voice : voices_)
				if (voice.active && voice.note >= 0 && (channel == 0 || voice.note_channel == channel))
					follow_wheels(voice, false);
		}
		// the modulation wheel on `channel` (0 .. 1): the finger rocks the notes held there, up to
		// LIVE_VIBRATO_SEMITONES
		void mod_wheel(int channel, double value)
		{
			wheel_vibrato_[(size_t)std::clamp(channel, 0, 16)] = std::clamp(value, 0.0, 1.0) * LIVE_VIBRATO_SEMITONES;
			for (auto &voice : voices_)
				if (voice.active && voice.note >= 0 && (channel == 0 || voice.note_channel == channel))
					follow_wheels(voice, false);
		}
		LiveHand::Style live_style() const { return hand_.style; }
		// the pitch the fretting hand gives string i now (cents over its fret: a bend, a vibrato)
		double string_cents(int i) const { return voices_[(size_t)i].active ? voices_[(size_t)i].cents() : 0.0; }

		void all_off()
		{
			for (auto &v : voices_)
			{
				v.active = false;
				v.note = -1;
			}
			for (auto &v : fading_)
				v.active = false;
			for (auto &s : sym_)
				s.on = false;
			hand_.clear();
			step_count_ = 0;
			gesture_beats_ = 0;

			feedback_proc_.reset();
			amp_proc_.reset();
			fb_force_.fill(0.0);
		}

		// how many times a sound that was not a number had to be thrown away (it should stay 0)
		int recoveries() const { return recoveries_; }

		void reset_strings()
		{
			for (auto &v : voices_)
				v.active = false;
			for (auto &v : fading_)
				v.active = false;
			for (auto &s : sym_)
				s.on = false;
			sym_set_ = false;
		}
		void tap_string(int i, int fret, double velocity)
		{
			if (!model_ || fret <= 0 || fret >= NUM_FRETS)
				return;
			++string_gen_[(size_t)i];
			start(FrettingHand::contact(*model_, i, 0, fret, velocity / 0.8, true, live_palm_at(i, fret)));
		}

		// string i struck at `fret`, the pick at `at` (a share of the vibrating length; < 0: where the player strikes)
		void pluck_string(int i, int fret, double velocity, double at = -1.0, double delay = 0.0, bool up = false, double pick_depth = 0.0, const models::PreviewAttack *attack = nullptr)
		{
			if (!model_)
				return;
			const Model &m = *model_;
			const double y0 = attack ? attack->y0 : m.y0[(size_t)i][(size_t)fret];
			const double tau = attack ? attack->tau : m.tau[(size_t)i][(size_t)fret];
			const double gain = y0 / Y_REF * std::pow(std::max(velocity, 0.0) / 0.8, live_velocity_curve);
			models::Pluck p = FrettingHand::pluck(m, i, fret, gain, tau, at < 0.0 ? m.s.pluck : at,
												  models::Kind::strike, live_palm_at(i, fret));
			++string_gen_[(size_t)i]; // what the fretting hand was still to do on it is forgotten
			p.up = up;
			p.pick_depth = pick_depth;
			if (attack) p.pick = attack->pick;
			if (delay > 0.0)
			{
				p.palm = nullptr; // resolve the current model's palm only when the pick reaches this string
				schedule(delay, i, &p);
			}
			else
				start(p);
		}

		void render(float *out, int samples, const models::Transport &tr, float *pickup = nullptr)
		{
			follow_palm();
			int pos = 0;
			while (pos < samples)
			{
				int n = std::min(samples - pos, BLOCK);
				// a gesture of the fretting hand lands on its sample
				for (int k = 0; k < step_count_; ++k)
					n = (int)std::min<long>(n, std::max<long>(1, steps_[(size_t)k].at - clock_));
				render_part(out + pos, n, tr, pos, pickup ? pickup + pos : nullptr);
				pos += n;
				clock_ += n;
				run_steps();
			}
			if (was_playing_ && !tr.playing)
			{
				all_off();
				song_palm_ = false;
				set_palm(palm_live());
				feedback_proc_.reset();
				amp_proc_.reset();
				fb_force_.fill(0.0);
			}
			was_playing_ = tr.playing;
		}

	private:
		LiveHand hand_;
		long clock_ = 0; // samples rendered: the live gestures' clock
		std::array<double, 17> wheel_bend_{}, wheel_vibrato_{}; // each channel's wheels (semitones)
		// a gesture of the fretting hand to come (a slide's next fret, a dead note's damp): at `at`, while the string
		// was not struck since (`gen`)
		struct Step
		{
			long at = 0;
			int string = 0;
			unsigned gen = 0;
			bool damp = false;
			models::Pluck pluck;
		};
		std::array<Step, 64> steps_{};
		int step_count_ = 0;
		std::array<unsigned, NUM_STRINGS> string_gen_{};

		bool palm_live() const { return live_palm || hand_.style == LiveHand::Style::palm; }

		// the live palm goes down (on what rings) or leaves
		void follow_palm()
		{
			if (palm_live() == live_palm_was_)
				return;
			live_palm_was_ = palm_live();
			if (live_palm_was_ && model_ && model_->palm_ready)
				for (auto &v : voices_)
					if (v.active)
						v.damp(LIVE_PALM_DAMP);
			set_palm(live_palm_was_ || song_palm_);
		}
		const models::Palm *live_palm_at(int i, int fret) const
		{
			return (palm_live() && model_->palm_ready) ? model_->palm[(size_t)i][(size_t)fret].get() : nullptr;
		}

		// the string a struck key takes: the lowest fret that plays it, on a string not holding a key if one can
		// (Channel = string: its channel's string)
		int choose_string(int midi, int channel) const
		{
			if (midi_strings == MidiStrings::channel_per_string && channel >= 1 && channel <= 6)
				return 6 - channel;
			int best = -1, best_score = 1 << 20;
			for (int i = NUM_STRINGS - 1; i >= 0; --i)
			{
				const int f = midi - model_->open_midi(i);
				if (f < 0 || f >= NUM_FRETS)
					continue;
				const bool busy = voices_[(size_t)i].active && voices_[(size_t)i].note >= 0;
				const int score = f + (busy ? 100 : 0);
				if (score < best_score)
				{
					best_score = score;
					best = i;
				}
			}
			return best;
		}

		// string i struck in the live style: a pinched harmonic (the pick on the node of the harmonic nearest the
		// player's pluck point, the thumb on it just after) or a touched octave (a finger over the 12th fret)
		void strike_harmonic(int i, int fret, double velocity)
		{
			const Model &m = *model_;
			if (hand_.style == LiveHand::Style::pinch)
			{
				const double node = Harmonics::node(Harmonics::nearest(m.s.pluck, PINCH_MAX_N), m.s.pluck);
				pluck_string(i, fret, velocity, Harmonics::pinch_pick(node, m.place[(size_t)i][(size_t)fret].Leff));
				voices_[(size_t)i].touch(node, PINCH_DAMP, PINCH_HOLD_S);
			}
			else
			{
				pluck_string(i, fret, velocity);
				if (hand_.style == LiveHand::Style::harmonic)
					voices_[(size_t)i].touch(0.5, TOUCH_DAMP, TOUCH_HOLD_S);
			}
		}

		// the finger takes string i from `from` to `to` without the pick: up, it hammers on; down, it pulls off; with
		// `slide`, it slides there fret by fret (the gestures come on their samples)
		void finger_to(int i, int from, int to, double velocity, bool slide)
		{
			const Model &m = *model_;
			const double share = std::max(velocity, 0.0) / 0.8;
			if (slide && from > 0 && to > 0 && from != to)
			{
				const double L = m.string(i).L;
				const double seconds = std::min(FrettingHand::slide_time(m, i, from, to, 1e9), LIVE_SLIDE_MAX_S);
				int at = from;
				FrettingHand::slide(L, from, to, seconds, [&](double dt, int fret, double speed)
				{
					const auto p = FrettingHand::wire(m, i, at, fret, speed, share, live_palm_at(i, fret));
					at = fret;
					schedule(dt, i, &p); });
				return;
			}
			if (to != from)
				start(FrettingHand::contact(m, i, from, to, share, false, live_palm_at(i, to)));
		}

		// a gesture on string i in `seconds` (a pluck, or the fretting hand's damp when null)
		void schedule(double seconds, int i, const models::Pluck *p)
		{
			if (step_count_ >= (int)steps_.size())
				return;
			Step &s = steps_[(size_t)step_count_++];
			s.at = clock_ + std::max<long>(0, (long)std::lround(seconds * sr_));
			s.string = i;
			s.gen = string_gen_[(size_t)i];
			s.damp = p == nullptr;
			if (p)
				s.pluck = *p;
			if (s.at <= clock_)
				run_steps();
		}

		// the gestures due: played on a string not struck since, keeping the key the string holds
		void run_steps()
		{
			int keep = 0;
			for (int k = 0; k < step_count_; ++k)
			{
				const Step s = steps_[(size_t)k];
				if (s.at > clock_)
				{
					steps_[(size_t)keep++] = s;
					continue;
				}
				if (s.gen != string_gen_[(size_t)s.string])
					continue;
				auto &voice = voices_[(size_t)s.string];
				const int note = voice.note, channel = voice.note_channel;
				if (s.damp)
					voice.damp(RELEASE_DEAD);
				else if (s.pluck.kind == models::Kind::strike)
				{
					if (model_)
					{
						auto p = s.pluck;
						p.palm = live_palm_at(s.string, p.fret);
						start(p);
					}
				}
				else
				{
					start(s.pluck);
					voice.note = note;
					voice.note_channel = channel;
				}
			}
			step_count_ = keep;
		}

		// a held note follows its channel's wheels: the bend (as far as the finger reaches at its fret), the vibrato
		// (none on an open string). `at_once`: a note just struck starts there
		void follow_wheels(StringVoice &voice, bool at_once)
		{
			const int ch = std::clamp(voice.note_channel, 0, 16), i = voice.what.string, fret = voice.what.fret;
			const double reach = model_->bend_reach[(size_t)i][(size_t)fret];
			const double bend = std::min(wheel_bend_[(size_t)ch], reach);
			if (bend > 0.0 || std::abs(voice.cents()) > 0.0)
				voice.bend(100.0 * bend, at_once ? 0.0 : LIVE_BEND_GLIDE_S);
			const bool axial = model_->nylon(i);
			const double depth = fret > 0 ? std::min(wheel_vibrato_[(size_t)ch], axial ? wheel_vibrato_[(size_t)ch] : reach) : 0.0;
			voice.vibrato(100.0 * depth, VIBRATO_HZ, axial);
		}

	private:
		static constexpr int BLOCK = 256;
		double sr_ = 48000.0;
		const Model *model_ = nullptr;
		const Performance *perf_ = nullptr;
		std::array<StringVoice, NUM_STRINGS> voices_{}, fading_{};
		std::array<SympatheticString, NUM_STRINGS> sym_{};
		struct SqueakPlay
		{
			const std::vector<float> *sound = nullptr;
			bool sliding = false;
			size_t at = 0;
			int string = 0;
			void clear() { sound = nullptr; }
		};
		std::array<SqueakPlay, NUM_STRINGS * 2> squeaks_{};
		std::array<std::vector<double>, NUM_STRINGS> string_force_;
		std::vector<double> total_, others_, mix_;
		// what each pickup slot's coils hear (bridge, middle, neck; sensor 1: slot 0), then the guitar's circuit
		std::array<std::array<double, BLOCK>, 3> coils_{};
		GuitarCircuit circuit_, switched_;
		double switching_ = 0.0; // the share of the circuit the selector left still heard
		Smoothed knob_volume_, knob_tone_;
		models::GuitarKnobs wired_knobs_; // the knobs the circuit was last set at
		bool sym_set_ = false, relocate_ = true, was_playing_ = false, palm_down_ = false;
		bool song_palm_ = false, live_palm_was_ = false;
		static constexpr double LIVE_PALM_DAMP = 60.0;
		size_t next_ = 0;
		double expected_beat_ = -1.0, gesture_beats_ = 0.0;

		AmpRig amp_proc_;
		FeedbackProcessor feedback_proc_;
		std::array<double, BLOCK> fb_force_{};
		std::array<float, BLOCK> speaker_{};
		int recoveries_ = 0;

		// a sound that is not a number would stay in every loop (the strings, the larsen's air, the amplifier's
		// filters) and silence the guitar for good: it is thrown away, they start again from silence
		void recover_if_lost(float *out, float *pk, int n)
		{
			bool lost = false;
			for (int t = 0; t < n; ++t)
				lost |= !std::isfinite(out[t]) || (pk != nullptr && !std::isfinite(pk[t]));
			if (!lost)
				return;
			++recoveries_;
			for (int t = 0; t < n; ++t)
			{
				out[t] = 0.0f;
				if (pk != nullptr)
					pk[t] = 0.0f;
			}
			all_off();
			reset_strings();
			circuit_.reset();
			switching_ = 0.0;
		}

		// the pickups' coils through the guitar's circuit (its knobs as the hand left them) to the amplifier's input
		void through_circuit(float *pk, int n, const std::array<double *, 3> &heard)
		{
			knob_volume_.set(knobs.volume);
			knob_tone_.set(knobs.tone);
			for (int t = 0; t < n; ++t)
			{
				knob_volume_.next();
				knob_tone_.next();
			}
			if (model_ && (std::abs(knob_volume_.value() - wired_knobs_.volume) > KNOB_STEP ||
						   std::abs(knob_tone_.value() - wired_knobs_.tone) > KNOB_STEP))
			{
				wired_knobs_ = {knob_volume_.value(), knob_tone_.value()};
				circuit_.set(model_->wiring, wired_knobs_, sr_);
			}
			const double fade = 1.0 / (PICKUP_SWITCH_S * sr_);
			std::array<double, 3> e{};
			for (int t = 0; t < n; ++t)
			{
				for (size_t k = 0; k < 3; ++k)
					e[k] = heard[k] ? heard[k][t] : 0.0;
				double y = circuit_.process(e);
				if (switching_ > 0.0)
				{
					y += switching_ * (switched_.process(e) - y);
					switching_ = std::max(0.0, switching_ - fade);
				}
				pk[t] = (float)y;
			}
		}

		static constexpr double CARRY_BEATS = 16.0;
		std::array<models::Pending, 64> pending_{};
		int pending_count_ = 0;

		// the performance is replaced: each string that rings keeps the end its note was asked in the old one, which is
		// the string's next event there when it is a damp (a pluck first: that note was ended by a stroke the new
		// performance does not play). The notes of the old one not struck yet are not played, nor their endings.
		void carry_endings()
		{
			std::array<bool, NUM_STRINGS> decided{};
			for (size_t k = perf_->first_at(expected_beat_); k < perf_->events.size(); ++k)
			{
				const auto &e = perf_->events[k];
				if (e.beat > expected_beat_ + CARRY_BEATS)
					break;
				if (e.beat <= expected_beat_ || (e.type != models::EventType::damp && e.type != models::EventType::pluck))
					continue;
				const auto &v = voices_[(size_t)e.string];
				if (decided[(size_t)e.string] || !v.active)
					continue;
				decided[(size_t)e.string] = true;
				if (e.type == models::EventType::damp && pending_count_ < (int)pending_.size())
					pending_[(size_t)pending_count_++] = {e, e.beat - expected_beat_, v.starts};
			}
		}

		void set_palm(bool down)
		{
			if (down == palm_down_)
				return;
			palm_down_ = down;
			for (int i = 0; i < NUM_STRINGS; ++i)
				if (sym_[(size_t)i].on)
					free_string(i, sym_[(size_t)i].fret, 0.005);
		}

		void free_string(int i, int fret, double fade)
		{
			if (!model_)
				return;
			const Model &m = *model_;
			const models::Palm *palm = (palm_down_ && m.palm_ready) ? m.palm[(size_t)i][(size_t)fret].get() : nullptr;
			auto &s = sym_[(size_t)i];
			s.fret = fret;
			s.palm = palm != nullptr;
			s.set(m.place[(size_t)i][(size_t)fret], palm, m.body, m.losses[(size_t)i], sr_, m.pickups);
			s.free_from_now(fade);
		}

		void start(const models::Pluck &p0)
		{
			const Model &m = *model_;
			models::Pluck p = p0;
			if (palm_live() && !p.palm && p.kind == models::Kind::strike && m.palm_ready)
				p.palm = m.palm[(size_t)p.string][(size_t)p.fret].get();
			// the finger stretches the string over its fret: the note is that much sharper (a few cents: every mode moves
			// alike, the stiffness's own share of so small a change is far below what can be heard)
			const double sharp = FrettedIntonation::cents(p.place.L, p.fret, p.place.T, m.stretch_gain[(size_t)p.string],
														  voicing.action_mm / 1000.0, p.press);
			p.place.f1 *= std::pow(2.0, sharp / 1200.0);
			auto &v = voices_[(size_t)p.string];
			auto &previous = fading_[(size_t)p.string];
			// struck again, the string forgets its note (it fades out); a finger landing or leaving only changes the
			// vibrating length: the new voice carries on what rings
			const bool carries = v.active && p.kind != models::Kind::strike;
			if (v.active)
			{
				previous = v;
				if (!carries)
					previous.fade_out(0.02);
			}
			v.start(p, m.body, m.losses[(size_t)p.string], m.s.brightness, sr_, m.pickups, carries ? &previous : nullptr, voicing);
			if (carries)
				previous.active = false;
			v.note = -1;
			shown_fret[(size_t)p.string].store(p.fret);
			if (!m.s.sympathy)
				return;
			if (p.kind == models::Kind::strike)
				sym_[(size_t)p.string].hold();
			else
				free_string(p.string, p.fret, 0.005);
		}

		void apply(const models::Event &e, double elapsed = 0.0)
		{
			switch (e.type)
			{
			case models::EventType::pluck:
				if (e.pluck.motion > 0.0 && e.pluck.kind == models::Kind::strike)
				{
					auto p = e.pluck;
					const double drift = e.pluck.motion * FeelGenerator::movement(elapsed);
					p.gain *= 1.0 + 0.055 * drift;
					if (p.pick_depth > 0.0)
						p.pick_depth = std::clamp(p.pick_depth * (1.0 + 0.08 * drift), 0.0, 1.0);
					start(p);
				}
				else
					start(e.pluck);
				break;
			case models::EventType::damp:
				voices_[(size_t)e.string].damp(e.extra, e.contact, e.land_s > 0.0 ? e.land_s : HAND_LAND_S);
				break;
			case models::EventType::squeak:
				for (auto &s : squeaks_)
					if (!s.sound)
					{
						s.sound = &perf_->squeaks[(size_t)e.squeak];
						s.sliding = e.sliding;
						s.at = 0;
						s.string = e.string;
						break;
					}
				break;
			case models::EventType::bend:
				voices_[(size_t)e.string].bend(e.cents, e.seconds);
				break;
			case models::EventType::vibrato:
				voices_[(size_t)e.string].vibrato(e.cents, e.rate, e.axial);
				break;
			case models::EventType::touch:
				voices_[(size_t)e.string].touch(e.at, e.extra, e.seconds);
				break;
			case models::EventType::palm_on:
			case models::EventType::palm_off:
				song_palm_ = e.type == models::EventType::palm_on;
				set_palm(song_palm_ || palm_live());
				// the palm leaves the strings: what still rings under it opens up again
				if (!song_palm_ && !palm_live())
					for (auto &v : voices_)
						if (v.active && v.touched())
							v.lift(PALM_LIFT_S);
				break;
			}
		}

		void render_part(float *out, int n, const models::Transport &tr, int offset, float *pk)
		{
			int pos = 0;
			if (pending_count_ > 0 && tr.playing)
			{
				const double advance = n * tr.beats_per_sample;
				int keep = 0;
				for (int k = 0; k < pending_count_; ++k)
				{
					auto &pd = pending_[(size_t)k];
					pd.beats -= advance;
					if (pd.beats > 0)
						pending_[(size_t)keep++] = pd;
					else if (voices_[(size_t)pd.e.string].starts == pd.voice_start)
						apply(pd.e); // the note it ends still rings (a string struck again forgot it)
				}
				pending_count_ = keep;
			}
			const bool song = tr.playing && perf_ && model_ && tr.beats_per_sample > 0;
			double beat = tr.beat + offset * tr.beats_per_sample;
			if (song)
			{
				const double len = perf_->length_beats;
				if (tr.loop && len > 0)
					beat = std::fmod(std::max(beat, 0.0), len);
				if (relocate_ || std::abs(beat - expected_beat_) > 1e-3)
				{
					next_ = perf_->first_at(beat);
					relocate_ = false;
				}
				while (pos < n)
				{
					int until = n;
					bool wrap = false;
					if (tr.loop && len > 0)
					{
						const double to_end = (len - beat) / tr.beats_per_sample;
						if (to_end < until - pos)
						{
							until = pos + std::max(0, (int)std::ceil(to_end));
							wrap = true;
						}
					}
					while (next_ < perf_->events.size())
					{
						const double at = (perf_->events[next_].beat - beat) / tr.beats_per_sample;
						if (at >= until - pos)
							break;
						const int k = pos + std::max(0, (int)std::floor(at));
						if (k > pos)
						{
							synth(out + pos, k - pos, pk ? pk + pos : nullptr);
							beat += (k - pos) * tr.beats_per_sample;
							pos = k;
						}
						apply(perf_->events[next_++], gesture_beats_ + pos * tr.beats_per_sample);
					}
					if (until > pos)
					{
						synth(out + pos, until - pos, pk ? pk + pos : nullptr);
						beat += (until - pos) * tr.beats_per_sample;
						pos = until;
					}
					if (wrap)
					{
						beat = 0.0;
						next_ = 0;
						if (until == pos && pos < n && n - pos > 0)
							continue;
					}
				}
				gesture_beats_ += n * tr.beats_per_sample;
				expected_beat_ = beat;
				shown_beat.store(beat + perf_->origin);
			}
			else
			{
				synth(out, n, pk);
				if (!tr.playing)
					gesture_beats_ = 0.0;
				shown_beat.store(tr.playing ? beat : -1.0);
			}
		}

		void synth(float *out, int n, float *pk = nullptr)
		{
			if (n <= 0)
				return;

			// the coils of the pickups the circuit listens to (and the ones the selector just left, while they fade)
			std::array<double *, 3> heard = {nullptr, nullptr, nullptr};
			if (pk)
				for (int k = 0; k < 3; ++k)
				{
					if (!circuit_.on()[(size_t)k] && !(switching_ > 0.0 && switched_.on()[(size_t)k]))
						continue;
					std::fill(coils_[(size_t)k].begin(), coils_[(size_t)k].begin() + n, 0.0);
					heard[(size_t)k] = coils_[(size_t)k].data();
				}

			const bool fb_on = pk && model_ && model_->s.feedback_amount > 1e-4 && model_->s.is_magnetic_pickup();
			const double *fb_ptr = nullptr;
			if (fb_on)
			{
				for (int t = 0; t < n; ++t)
					fb_force_[(size_t)t] = feedback_proc_.get_acoustic_force();
				fb_ptr = fb_force_.data();
			}

			for (int t = 0; t < n; ++t)
				total_[(size_t)t] = 0.0;
			for (int i = 0; i < NUM_STRINGS; ++i)
			{
				auto &f = string_force_[(size_t)i];
				for (int t = 0; t < n; ++t)
					f[(size_t)t] = 0.0;

				double *drag = nullptr;
				for (const auto &s : squeaks_)
					if (s.sound && s.sliding && s.string == i)
					{
						if (!drag)
						{
							drag = others_.data();
							std::fill_n(drag, n, 0.0);
						}
						const double coupled = model_->fingers[(size_t)i].transfer;
						for (int t = 0; t < n && s.at + t < s.sound->size(); ++t)
							drag[t] += coupled * (*s.sound)[s.at + t];
					}
				voices_[(size_t)i].render(f.data(), n, heard, fb_ptr, drag);
				fading_[(size_t)i].render(f.data(), n, heard, fb_ptr);
			}

			for (auto &s : squeaks_)
			{
				if (!s.sound)
					continue;
				const auto &snd = *s.sound;
				auto &f = string_force_[(size_t)s.string];
				for (int t = 0; t < n && s.at < snd.size(); ++t)
					f[(size_t)t] += snd[s.at++];
				if (s.at >= snd.size())
					s.clear();
			}
			float level[NUM_STRINGS] = {};
			for (int i = 0; i < NUM_STRINGS; ++i)
			{
				const auto &f = string_force_[(size_t)i];
				for (int t = 0; t < n; ++t)
				{
					total_[(size_t)t] += f[(size_t)t];
					level[i] = std::max(level[i], (float)std::abs(f[(size_t)t]));
				}
			}
			for (int t = 0; t < n; ++t)
				mix_[(size_t)t] = total_[(size_t)t];
			if (model_ && model_->s.sympathy)
			{
				for (int i = 0; i < NUM_STRINGS; ++i)
				{
					if (!sym_[(size_t)i].on)
						continue;
					const auto &f = string_force_[(size_t)i];
					for (int t = 0; t < n; ++t)
						others_[(size_t)t] = total_[(size_t)t] - f[(size_t)t];
					sym_[(size_t)i].render(others_.data(), mix_.data(), n, heard);
				}
			}
			for (int t = 0; t < n; ++t)
				out[t] = (float)mix_[(size_t)t];

			if (pk)
			{
				through_circuit(pk, n, heard);

				// the amplifier; the larsen hears its speaker (or the jack's signal when there is none)
				const bool amp = model_ && model_->amp_active;
				if (amp)
					amp_proc_.process(pk, n, speaker_.data());
				if (fb_on)
				{
					for (int t = 0; t < n; ++t)
						feedback_proc_.push(amp ? (double)speaker_[(size_t)t] : (double)pk[t]);
				}
			}
			recover_if_lost(out, pk, n);
			for (int i = 0; i < NUM_STRINGS; ++i)
				shown_level[(size_t)i].store(std::max(level[i], shown_level[(size_t)i].load() * 0.97f));
		}
	};

} // namespace grmg