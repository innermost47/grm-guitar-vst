// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// model.hpp
//
// Everything the GRM networks give the guitar, solved off the audio thread from the settings:
// the strings at every fret, the attack, the palm, the fingers on the frets, the body and the room.
// The audio thread only reads a finished Model (see Engine); a new one replaces it between two blocks.
#pragma once

#include <array>
#include <atomic>
#include <memory>
#include <string>
#include <vector>
#include <cmath>

#include "../constants/core.hpp"
#include "feedback.hpp"
#include "finger_response.hpp"
#include "amp/amp_networks.hpp"
#include "loudness.hpp"
#include "physics.hpp"
#include "guitar_strings.hpp"

namespace grmg
{

	class Model
	{
	public:
		models::Settings s;
		double sample_rate = 48000.0;
		std::array<models::GuitarString, NUM_STRINGS> strings{};
		std::array<double, NUM_STRINGS> tension{};
		std::array<models::FingerResponse, NUM_STRINGS> fingers{};

		void solve_fingers()
		{
			for (size_t i = 0; i < fingers.size(); ++i)
				fingers[i] = finger_response(std::max(s.finger_force, 0.01), place[i][0].Zs, tension[i],
											 FRET_FINGER_FORCE * s.fretting_pressure);
		}
		std::array<std::array<models::Place, NUM_FRETS>, NUM_STRINGS> place{};
		std::array<models::StringLosses, NUM_STRINGS> losses{};
		std::array<std::array<double, NUM_FRETS>, NUM_STRINGS> y0{}, tau{};
		std::array<std::array<std::shared_ptr<const models::Palm>, NUM_FRETS>, NUM_STRINGS> palm{};
		std::array<models::Action, NUM_FRETS> action{};
		// how far a finger can bend each string at each fret (semitones, bend_network)
		std::array<std::array<double, NUM_FRETS>, NUM_STRINGS> bend_reach{};
		// how each string's tension answers a stretch: the tension added per unit of relative stretch, over the
		// tension (its core's EA / T, times the share kept between nut and saddle: FrettedIntonation)
		std::array<double, NUM_STRINGS> stretch_gain{};
		models::Body body;
		std::vector<float> body_ir;
		std::array<std::vector<float>, 2> room_ir;
		models::Room room;
		models::Settings palm_settings;
		bool palm_ready = false;
		unsigned body_id = 0, room_id = 0;

		models::AmpModel amp;
		bool amp_active = false;
		models::PunchModel punch; // Punch on the guitar's output (loudness.hpp)

		models::FeedbackModel feedback;

		static unsigned next_id()
		{
			static std::atomic<unsigned> counter{0};
			return ++counter;
		}

		int open_midi(int i) const { return s.open_midi[(size_t)i]; }
		const models::GuitarString &string(int i) const { return strings[(size_t)i]; }
		// a nylon string (a classical guitar's: its player's vibrato rolls along the string)
		bool nylon(int i) const
		{
			const auto *m = strings[(size_t)i].material;
			return m == &STRING_MATERIALS[NYLON_PLAIN] || m == &STRING_MATERIALS[NYLON_WOUND];
		}
		// the core against the diameter of an all-steel string of the same mass (the squeak network's measure)
		double core_fraction(int i) const { return strings[(size_t)i].bending / steel_equivalent_diameter(strings[(size_t)i].mu); }

		static bool same_strings(const models::Settings &a, const models::Settings &b)
		{
			return a.open_midi == b.open_midi && string_set_index(a) == string_set_index(b) &&
				   std::abs(a.scale_mm - b.scale_mm) < 1e-9 && std::abs(a.core - b.core) < 1e-12 && a.stiff == b.stiff;
		}
		static bool same_attack(const models::Settings &a, const models::Settings &b)
		{
			return a.pick == b.pick && std::abs(a.pluck - b.pluck) < 1e-12 &&
				   std::abs(a.force - b.force) < 1e-12 && std::abs(a.pick_mm - b.pick_mm) < 1e-12;
		}
		static bool same_palm(const models::Settings &a, const models::Settings &b)
		{
			return std::abs(a.palm_mm - b.palm_mm) < 1e-9 && std::abs(a.palm_intensity - b.palm_intensity) < 1e-9;
		}
		static bool same_body(const models::Settings &a, const models::Settings &b)
		{
			return std::abs(a.body_size - b.body_size) < 1e-12 && std::abs(a.top_mm - b.top_mm) < 1e-12 &&
				   std::abs(a.coupling - b.coupling) < 1e-12 && std::abs(a.braces_g - b.braces_g) < 1e-9 &&
				   std::abs(a.body_q - b.body_q) < 1e-9 && a.wood == b.wood &&
				   std::abs(a.density_pct - b.density_pct) < 1e-9 && std::abs(a.hollow - b.hollow) < 1e-9;
		}
		static bool same_room(const models::Settings &a, const models::Settings &b)
		{
			return a.room_size == b.room_size && a.room_material == b.room_material; // the listener moves alone
		}
		static bool same_pickups(const models::Settings &a, const models::Settings &b)
		{
			return a.sensor == b.sensor && std::abs(a.pickup_mm - b.pickup_mm) < 1e-9 &&
				   std::abs(a.pickup_height_mm - b.pickup_height_mm) < 1e-9 &&
				   a.pickup_type == b.pickup_type && std::abs(a.cable_pf - b.cable_pf) < 1e-9 &&
				   a.pickup_bridge_on == b.pickup_bridge_on && a.pickup_middle_on == b.pickup_middle_on &&
				   a.pickup_neck_on == b.pickup_neck_on && a.pickup_bridge_split == b.pickup_bridge_split &&
				   a.pickup_bridge_type == b.pickup_bridge_type && a.pickup_middle_type == b.pickup_middle_type &&
				   a.pickup_neck_type == b.pickup_neck_type;
		}

		static bool same_feedback(const models::Settings &a, const models::Settings &b)
		{
			return std::abs(a.feedback_amount - b.feedback_amount) < 1e-4 &&
				   std::abs(a.feedback_distance - b.feedback_distance) < 1e-4 &&
				   a.feedback_target == b.feedback_target;
		}

		static std::pair<double, double> palm_snap(double x, double force)
		{
			const double xs = std::max(0.002, std::round(x * 333.3) / 333.3);
			const double fs = std::pow(10.0, std::round(std::log10(std::max(force, 1e-3)) / 0.05) * 0.05);
			return {xs, fs};
		}
		std::pair<double, double> palm_home() const
		{
			return palm_snap(s.palm_mm / 1000.0, PALM_FORCE * s.palm_intensity);
		}

		models::BodySpec body_spec() const
		{
			models::BodySpec b;
			b.size = s.body_size;
			b.top_mm = s.top_mm;
			b.coupling = s.coupling;
			b.braces_kg = s.braces_g / 1000.0;
			b.q = s.body_q;
			const auto &w = WOODS[std::min(std::max(s.wood, 0), NUM_WOODS - 1)];
			b.rho = w.rho * (1.0 + s.density_pct / 100.0);
			b.E = w.E;
			b.hollow = s.hollow;
			return b;
		}

		// the guitar's circuit (GuitarCircuit): the pickups the selector connects (slot 0: the only one of sensor 1)
		models::GuitarWiring wiring;
		// how the magnetic pickups sense the strings (sensor 1: the first one; sensor 3: bridge, middle, neck)
		std::array<MagneticPickup, 3> pickups{};

		// the pots and the tone capacitor of a guitar built around a pickup of `type`, into the cable and the amplifier
		void wire(int type)
		{
			const auto &t = PICKUP_TYPES[std::min(std::max(type, 0), NUM_PICKUP_TYPES - 1)];
			wiring.volume_pot = wiring.tone_pot = t.pot_ohm;
			wiring.tone_cap = t.tone_cap;
			wiring.cable = std::max(s.cable_pf, 1.0) * 1e-12;
			wiring.amp_input = AMP_INPUT_OHM;
		}

		void solve_pickup()
		{
			pickups = {};
			wiring.on = {};
			if (s.sensor == 1)
			{
				wire(s.pickup_type);
				wiring.coils[0] = pickup_network(s.pickup_type, s.cable_pf, wiring.volume_pot);
				wiring.on = {true, false, false};
				pickups[0] = MagneticPickup(pickup_sensing_network(s.pickup_type, s.pickup_mm / 1000.0, s.pickup_height_mm));
			}
			else if (s.sensor == 3)
			{
				// the guitar is built around its bridge pickup (its pots); a split bridge humbucker: one of its coils, a
				// single coil's circuit
				wire(s.pickup_bridge_type);
				const int bridge_type = s.pickup_bridge_split ? 0 : s.pickup_bridge_type;
				wiring.coils[0] = pickup_network(bridge_type, s.cable_pf, wiring.volume_pot);
				wiring.coils[1] = pickup_network(s.pickup_middle_type, s.cable_pf, wiring.volume_pot);
				wiring.coils[2] = pickup_network(s.pickup_neck_type, s.cable_pf, wiring.volume_pot);
				wiring.on = {s.pickup_bridge_on, s.pickup_middle_on, s.pickup_neck_on};
				const std::array<int, 3> types = {s.pickup_bridge_type, s.pickup_middle_type, s.pickup_neck_type};
				for (int k = 0; k < 3; ++k)
					pickups[(size_t)k] = MagneticPickup(pickup_sensing_network(types[(size_t)k], PICKUP_POS_MM[k] / 1000.0, s.pickup_height_mm,
																			   k == 0 && s.pickup_bridge_split));
			}
		}

		void solve_losses()
		{
			for (int i = 0; i < NUM_STRINGS; ++i)
			{
				const auto r = string_losses_network(strings[(size_t)i], s.string_age);
				losses[(size_t)i] = {r["etaF"], r["etaA"], r["etaB"], 0.0, r["etaA_sqrt"]};
			}
		}

		void solve(const models::Settings &settings, double sr, const Model *previous, bool with_palm = true)
		{
			s = settings;
			sample_rate = sr;
			const bool keep_strings = previous && same_strings(previous->s, s);
			strings = guitar_strings(s);
			if (keep_strings)
			{
				tension = previous->tension;
				place = previous->place;
				action = previous->action;
				bend_reach = previous->bend_reach;
				stretch_gain = previous->stretch_gain;
			}
			else
			{
				for (int i = 0; i < NUM_STRINGS; ++i)
				{
					const auto &g = strings[(size_t)i];
					const double bend = bending_factor(g.bending, g.mu);
					// the tension the note asks (it does not depend on the stiffness), then the core's modulus under it
					tension[(size_t)i] = tune_string_model(g.L, g.mu, midi_hz(open_midi(i)), bend, g.material->E)["T"];
					const double E = string_modulus(g, tension[(size_t)i]);
					const double EA = E * PI * g.bending * g.bending / 4.0; // the core carries the stretch
					stretch_gain[(size_t)i] = STRETCH_SHARE * EA / tension[(size_t)i];
					for (int f = 0; f < NUM_FRETS; ++f)
					{
						const auto r = play_string_model(g.L, g.mu, tension[(size_t)i], f, bend, E);
						models::Place &p = place[(size_t)i][(size_t)f];
						p.f1 = r["f1"];
						p.B = s.stiff ? r["B"] : 0.0;
						p.T = tension[(size_t)i];
						p.Leff = r["Leff"];
						p.c = r["c"];
						p.Zs = r["Zs"];
						p.L = g.L;
						p.E = E;
						p.magnetic = g.magnetic;
						p.wound = g.wound;
						bend_reach[(size_t)i][(size_t)f] = grmg::bend_reach(g.L, f, tension[(size_t)i], EA);
					}
				}
				for (int f = 0; f < NUM_FRETS; ++f)
					action[(size_t)f] = action_network(strings[0].L, f);
			}
			solve_fingers();
			solve_losses();
			solve_pickup();

			// the amplifier: its preamps' curves are kept while their circuit stays
			amp_active = s.amp_active();
			if (amp_active)
				amp = amp_model(s.amp, previous && previous->amp_active ? &previous->amp : nullptr, sr);

			// Punch: kept while its amount and the rate stay
			if (previous && previous->punch.amount == std::clamp(s.punch, 0.0, 1.0) && previous->punch.sr == sr)
				punch = previous->punch;
			else
				punch = punch_network(s.punch, sr);

			if (s.feedback_amount > 1e-4 && s.is_magnetic_pickup())
			{
				if (previous && same_feedback(previous->s, s))
					feedback = previous->feedback;
				else
				{
					models::FeedbackSpec fbspec;
					fbspec.amount = s.feedback_amount;
					fbspec.distance = s.feedback_distance;
					fbspec.target = s.feedback_target;
					feedback = feedback_network(fbspec);
				}
			}
			else
			{
				feedback = {};
			}

			if (keep_strings && same_attack(previous->s, s))
			{
				y0 = previous->y0;
				tau = previous->tau;
			}
			else
			{
				for (int i = 0; i < NUM_STRINGS; ++i)
					for (int f = 0; f < NUM_FRETS; ++f)
					{
						const auto &sp = strings[(size_t)i];
						const auto a = pluck_network(sp.mu, sp.L, tension[(size_t)i], f, s.pluck, s.force, s.pick, s.pick_mm);
						y0[(size_t)i][(size_t)f] = a["y0"];
						tau[(size_t)i][(size_t)f] = a["tau"];
					}
			}
			if (previous && same_body(previous->s, s) && std::abs(previous->sample_rate - sr) < 1e-6)
			{
				body = previous->body;
				body_ir = previous->body_ir;
				body_id = previous->body_id;
			}
			else
			{
				body = body_network(body_spec());
				const auto ir = body_impulse(body, sr);
				body_ir.assign(ir.begin(), ir.end());
				body_id = next_id();
			}
			// (the room the previous networks hear, not the one they were asked: quick networks keep the old one)
			if (previous && previous->room.size == s.room_size && previous->room.material == s.room_material &&
				std::abs(previous->sample_rate - sr) < 1e-6 && !previous->room_ir[0].empty())
			{
				room = previous->room;
				room_ir = previous->room_ir;
				room_id = previous->room_id;
			}
			else if (with_palm)
			{
				const auto &size = ROOMS[s.room_size];
				room = room_network(size, s.room_material);
				room.size = s.room_size;
				room.material = s.room_material;
				for (int ear = 0; ear < 2; ++ear)
				{
					const auto h = room_reverb(room, size, EAR_SPACING * ear, sr, 3u + (unsigned)ear);
					room_ir[(size_t)ear].assign(h.begin(), h.end());
				}
				room_id = next_id();
			}
			else if (previous && std::abs(previous->sample_rate - sr) < 1e-6)
			{
				// the quick networks: the room heard until the new one is solved (it says which one it is)
				room = previous->room;
				room_ir = previous->room_ir;
				room_id = previous->room_id;
			}
			if (s.palm_intensity < PALM_OFF)
			{
				palm_ready = false;
			}
			else if (previous && previous->palm_ready && same_strings(previous->palm_settings, s) && same_palm(previous->palm_settings, s))
			{
				palm = previous->palm;
				palm_settings = previous->palm_settings;
				palm_ready = true;
			}
			else if (with_palm)
			{
				const auto [x, n] = palm_home();
				for (int i = 0; i < NUM_STRINGS; ++i)
					for (int f = 0; f < NUM_FRETS; ++f)
					{
						const auto &sp = strings[(size_t)i];
						palm[(size_t)i][(size_t)f] =
							std::make_shared<const models::Palm>(palm_network(sp.mu, sp.L, f, x, n, tension[(size_t)i]));
					}
				palm_settings = s;
				palm_ready = true;
			}
			else if (previous && previous->palm_ready && previous->s.palm_intensity >= PALM_OFF)
			{
				palm = previous->palm;
				palm_settings = previous->palm_settings;
				palm_ready = true;
			}
		}
	};

} // namespace grmg