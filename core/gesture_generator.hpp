// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#pragma once

#include "feel_generator.hpp"

namespace grmg
{
    class GestureGenerator
    {
    public:
        static bool apply(Song &s, int rate, int from, int count, models::Gesture g, bool pick = true, bool reset = false)
        {
            Song result = s;
            if (!generate(result, rate, from, count, g, pick, reset, {}) || !result.zones.resolve(result.feel))
                return false;
            s = std::move(result);
            return true;
        }

    private:
        static bool generate(Song &s, int rate, int from, int count, models::Gesture g, bool pick, bool reset,
                             models::Gesture group)
        {
            if (rate <= 0 || FEEL_RESOLUTION % rate || from < 0 || count <= 0 || from >= s.max_beats() * rate)
                return false;
            count = std::min(count, (int)s.max_beats() * rate - from);
            if (g.profile >= 0)
            {
                if (g.profile >= (int)std::size(GESTURE_PARTS))
                    return false;
                const auto &profile = GESTURE_PARTS[g.profile];
                group = g;
                g.profile = -1;
                g.start = 0.05;
                g.end = 0.95;
                g.amount *= profile[4] / 100.0;
                g.variation *= profile[5] / 25.0;
                g.variation = std::min(1.0, g.variation);
                for (int k = 0; k < FEEL_LANES; ++k)
                {
                    g.lane = k;
                    g.shape = profile[k];
                    g.source = k == 2 && g.shape == 4 ? 0 : -1;
                    g.link = -0.8;
                    if (k == PICK_LANE && !pick)
                        continue;
                    if (!generate(s, rate, from, count, g, pick, reset, group))
                        return false;
                }
                return true;
            }
            if (g.lane < 0 || g.lane >= FEEL_LANES || (g.lane == PICK_LANE && !pick) ||
                g.shape < 0 || g.shape >= (int)std::size(GESTURE_SHAPES[0]))
                return false;
            const int stride = FeelGenerator::refine(s, rate);
            FeelGenerator::reach(s, (from + count) * stride);
            auto &dst = FeelGenerator::lane(s.feel, g.lane);
            if (g.source < -1 || g.source >= FEEL_LANES || g.source == g.lane)
                return false;
            models::GestureZone zone;
            zone.first = from * stride;
            zone.rate = rate;
            zone.recipe = g;
            zone.group = group;
            zone.limit = g.lane == 1 ? std::min(1.0, 0.4 * 60.0 /
                (std::max(1.0, s.tempo) * rate * FEEL_LANE_TIMING_S)) : 1.0;
            zone.points.reserve((size_t)count * stride);
            s.feel.motion.resize(std::max(s.feel.motion.size(), dst.size()));
            if (g.lane == 2)
                s.feel.pressure.resize(std::max(s.feel.pressure.size(), dst.size()));

            // First sounding string at each attack. Rests do not flip the pick.
            std::vector<int> strings((size_t)count, -1);
            auto mark = [&](double beat, int string)
            {
                const int i = (int)std::floor(beat * rate + 1e-9) - from;
                if (i >= 0 && i < count && strings[(size_t)i] < 0)
                    strings[(size_t)i] = string;
            };
            for (const auto &n : s.notes)
                if (n.attack == models::RollNote::picked)
                    mark(n.start, n.string);
            for (const auto &st : s.strums)
                for (int string = 0; string < NUM_STRINGS; ++string)
                    if (st.frets[(size_t)string] >= 0)
                        mark(st.start, string);

            const auto meter = s.meter();
            int attacks = 0, last = -1;
            for (int i = 0; i < count; ++i)
            {
                const int step = from + i;
                const int first = step * stride;
                const double beat = (double)step / rate;
                const double x = count == 1 ? 1.0 : (double)i / (count - 1);
                const double u = std::pow(x, std::exp2(2.0 * g.bend));
                const double ramp = g.start + (g.end - g.start) * u;
                const double fall = g.end + g.start - ramp;
                const double arc = g.start + (g.end - g.start) * 4 * u * (1 - u);
                const double wave = FeelGenerator::movement(beat * (2.0 - 1.65 * g.smooth), g.phase);
                const int level = FeelGenerator::level(s, meter, first);
                const double weight = METER_WEIGHTS[level];
                const int string = strings[(size_t)i];
                const int stroke = string < 0 ? i : attacks;
                const bool up = stroke % 2 != 0;
                const bool weak = stroke % 3 != 0;
                const double pulse = std::sin(6.283185307179586 * beat / s.beats_per_bar);
                const double force = s.feel.force[(size_t)first];
                // Triplets already place the swung offbeat. Preserve that placement.
                const double off = rate % 3 == 0 ? 0.0 : (step % 2 ? 1.0 : 0.0);
                const bool offbeat = rate % 3 == 0 ? step % 3 == 2 : level == 3;
                double v = 0.0;
                bool reverse = up;
                if (g.lane == 0)
                {
                    const double shapes[] = {ramp, fall, arc, weight, level == 2 ? 1.0 : 0.32,
                        weak ? 0.32 : 1.0, level >= 3 ? 0.08 : 0.88, 0.5 + 0.4 * wave,
                        0.9 - 0.5 * u + 0.1 * pulse, offbeat ? 0.95 : 0.28, level == 0 ? 1.0 : 0.34, 0.5};
                    v = 2.0 * shapes[g.shape] - 1.0;
                }
                else if (g.lane == 1)
                {
                    const double shapes[] = {0, 0.55, -0.48, off * 0.48, off * 0.85, -0.65 * u,
                        0.65 * u, 0.44 * pulse, 0.38 * wave, 0.7 * u * u * u, 2 * ramp - 1, 2 * fall - 1};
                    v = shapes[g.shape];
                }
                else if (g.lane == 2)
                {
                    const double shapes[] = {ramp, fall, arc, up ? 0.71 : 0.86, 0.5 - 0.46 * force,
                        0.5 + 0.3 * pulse, weak ? 0.84 : 0.18, stroke % 4 == 3 ? 0.0 : 0.95,
                        0.54 + 0.19 * wave - 0.14 * force, g.end - (g.end - g.start) * u * u, 0.14, 0.0};
                    v = shapes[g.shape];
                }
                else
                {
                    const double shapes[] = {PICK_LIGHT, 0.68, 0.56, 0.48, 0.5, 0.5, 0.38, ramp, fall,
                                             0.4 + 0.16 * wave, 0.64 - 0.32 * u, 0.0};
                    v = shapes[g.shape];
                    if (g.shape == 2 || g.shape == 3)
                        reverse = g.shape == 3;
                    if (g.shape == 4 || g.shape == 5)
                        reverse = stroke % 3 == (g.shape == 4 ? 2 : 1);
                    if (g.shape == 6 && last >= 0 && string >= 0 && string != last)
                        reverse = string < last;
                }
                if (string >= 0)
                {
                    ++attacks;
                    last = string;
                }
                const bool flat = (g.lane == 1 ? g.shape == 0 : g.shape == 11);
                if (!flat)
                    v += g.variation * 0.15 * wave;
                for (int j = first; j < first + stride; ++j)
                {
                    const auto k = (size_t)j;
                    const double raw = g.lane == PICK_LANE ? std::max(0.0, v) * (reverse ? -1.0 : 1.0) : v;
                    zone.points.push_back({raw, dst[k]});
                    s.feel.motion[k] = g.variation;
                    if (g.lane == 2)
                        s.feel.pressure[k] = 1.0;
                }
            }
            s.zones.replace(std::move(zone), reset);
            return true;
        }
    };
} // namespace grmg
