// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// feel_generator.hpp
//
// Edits in musical time. The stored subdivision grows on demand, independently of zoom and snap.
#pragma once

#include <algorithm>
#include <cmath>
#include <numeric>

#include "song.hpp"

namespace grmg
{
    class FeelGenerator
    {
    public:
        // a lane value on its notches: force and timing from -1 to 1, palm from 0 to 1
        static double notch(double v, bool signed_lane = true)
        {
            const double lo = signed_lane ? -1.0 : 0.0;
            return lo + std::round((std::clamp(v, lo, 1.0) - lo) / (1.0 - lo) * FEEL_NOTCHES) / FEEL_NOTCHES * (1.0 - lo);
        }

        // the pattern's lanes, written out from its preset when it has none, and over the whole pattern when it grew
        // (lanes written past the pattern's end are kept, as notes are)
        static void ensure_lanes(Song &song)
        {
            if ((int)song.feel.force.size() < song.steps())
                song.feel = resized(song);
            if (song.feel.pick.size() < song.feel.force.size())
                song.feel.pick.resize(song.feel.force.size());
        }

        // A step belongs to all notes and strums sounding there. Erasing one string of a
        // chord must keep the gesture of the others. An empty roll starts over everywhere.
        template <typename Predicate>
        static void erase_events(Song &song, Predicate erase)
        {
            const int limit = max_steps(song);
            std::vector<bool> reset((size_t)limit);
            int end = song.steps();
            auto mark = [&](const auto &event, bool value)
            {
                const int first = std::clamp(song.feel_step(event.start), 0, limit);
                const int last = std::clamp((int)std::ceil((event.start + event.length) * song.feel_rate - 1e-9),
                                            std::min(first + 1, limit), limit);
                std::fill(reset.begin() + first, reset.begin() + last, value);
                if (value)
                    end = std::max(end, last);
            };
            auto remove = [&](auto &events)
            {
                events.erase(std::remove_if(events.begin(), events.end(), [&](const auto &event)
                {
                    if (!erase(event))
                        return false;
                    mark(event, true);
                    return true;
                }), events.end());
            };
            remove(song.notes);
            remove(song.strums);
            if (std::none_of(reset.begin(), reset.end(), [](bool v) { return v; }))
                return;
            if (song.notes.empty() && song.strums.empty())
            {
                song.zones.clear();
                song.feel = {};
                song.extend_alternate_pick();
                song.feel.force.resize((size_t)song.steps());
                song.feel.timing.resize((size_t)song.steps());
                song.feel.palm.resize((size_t)song.steps());
                return;
            }
            for (const auto &n : song.notes)
                mark(n, false);
            for (const auto &s : song.strums)
                mark(s, false);
            reach(song, end);
            for (int i = 0; i < end; )
            {
                if (!reset[(size_t)i]) { ++i; continue; }
                const int first = i;
                while (i < end && reset[(size_t)i]) ++i;
                song.zones.remove(-1, first, i);
            }
            for (int i = 0; i < end; ++i)
                if (reset[(size_t)i])
                {
                    song.feel.force[(size_t)i] = song.feel.timing[(size_t)i] = song.feel.palm[(size_t)i] = 0.0;
                    song.feel.pick[(size_t)i] = PickStroke::alternate(i);
                    for (auto *extra : {&song.feel.motion, &song.feel.pressure, &song.feel.technique})
                        if (i < (int)extra->size())
                            (*extra)[(size_t)i] = 0.0;
                }
        }

        static std::vector<double> &lane(models::FeelLanes &l, int k)
        {
            return GestureZones::lane(l, k);
        }

        // Promote only on writing. Exact old knots survive changes of viewing grid.
        static int refine(Song &song, int rate)
        {
            const int next = std::lcm(rate, song.feel_rate);
            if (next != song.feel_rate)
            {
                if (song.feel.empty())
                    ensure_lanes(song);
                const int factor = next / song.feel_rate;
                for (int k = 0; k < FEEL_STORAGE_LANES; ++k)
                {
                    auto &v = lane(song.feel, k);
                    const auto old = v;
                    v.resize(old.size() * factor);
                    for (size_t i = 0; i < v.size(); ++i)
                    {
                        const size_t j = i / factor;
                        const double t = (double)(i % factor) / factor;
                        v[i] = old[j];
                        if (k < PICK_LANE && t > 0)
                            v[i] += t * (old[(j + 1) % old.size()] - old[j]);
                    }
                }
                song.feel_rate = next;
                song.zones.refine(factor);
                song.zones.resolve(song.feel);
            }
            return next / rate;
        }

        static void technique(Song &song, int rate, int first, int end, int mode)
        {
            if (first < 0 || first >= end || end > song.max_beats() * rate) return;
            const int stride = refine(song, rate);
            auto &values = song.feel.technique;
            values.resize(std::max(values.size(), (size_t)(end * stride)));
            std::fill(values.begin() + first * stride, values.begin() + end * stride, std::clamp(mode, -1, 1));
            if (std::all_of(values.begin(), values.end(), [](double v) { return v == 0; }))
                values.clear();
        }

        static models::FeelLanes display(const Song &source, int rate)
        {
            Song s = source;
            s.zones.clear();
            const int stride = refine(s, rate);
            reach(s, max_steps(s));
            for (int k = 0; k < FEEL_LANES && stride > 1; ++k)
            {
                auto &v = lane(s.feel, k);
                for (size_t i = 0; i < v.size() / stride; ++i)
                    v[i] = v[i * stride];
                v.resize(v.size() / stride);
            }
            return std::move(s.feel);
        }

        static void draw(Song &s, int rate, int k, int end, const std::vector<double> &shown,
                         const std::vector<double> &changed)
        {
            const int stride = refine(s, rate);
            end = std::min({end, (int)shown.size(), (int)changed.size()});
            if (k != PICK_LANE)
                reach(s, end * stride);
            auto &v = lane(s.feel, k);
            for (int i = 0; i < end; ++i)
                if (shown[(size_t)i] != changed[(size_t)i])
                {
                    const size_t last = (size_t)(i + 1) * stride;
                    if (last > v.size())
                        v.resize(last);
                    std::fill(v.begin() + last - stride, v.begin() + last, changed[(size_t)i]);
                    if (k == 2)
                    {
                        auto &mask = s.feel.pressure;
                        mask.resize(std::max(mask.size(), last));
                        std::fill(mask.begin() + last - stride, mask.begin() + last, 1.0);
                    }
                }
            s.zones.resolve(s.feel, true);
        }

        // the most steps a lane holds: as far as notes can be written
        static int max_steps(const Song &song) { return (int)std::lround(song.max_beats() * song.feel_rate); }

        // the lanes made to reach step `upto` (an edit past the pattern's end): the new steps carry on the pattern's
        // feel, as it would play there
        static void reach(Song &song, int upto)
        {
            ensure_lanes(song);
            upto = std::min(upto, max_steps(song));
            const int period = song.steps();
            auto grow = [&](std::vector<double> &lane)
            {
                for (int s = (int)lane.size(); s < upto; ++s)
                    lane.push_back(lane[(size_t)(s % period)]);
            };
            grow(song.feel.force);
            grow(song.feel.timing);
            grow(song.feel.palm);
            grow(song.feel.pick);
            for (auto *extra : {&song.feel.motion, &song.feel.pressure, &song.feel.technique})
                if (!extra->empty())
                {
                    extra->resize(std::max(extra->size(), (size_t)period));
                    grow(*extra);
                }
        }

        // the lanes as they play over `steps` steps (what is written, then the pattern's feel carried on, as `reach`
        // would write it): what the lanes show, past the pattern's end too
        static models::FeelLanes shown(const Song &song, int steps)
        {
            Song s = song;
            reach(s, steps);
            return s.feel;
        }

        // the lanes over steps [from, from + count), as they play there (to copy them with the notes above them)
        static models::FeelLanes span(const Song &song, int from, int count)
        {
            const auto all = shown(song, from + count);
            models::FeelLanes part;
            auto cut = [&](const std::vector<double> &lane, std::vector<double> &out)
            {
                for (int s = std::max(0, from); s < std::min(from + count, (int)lane.size()); ++s)
                    out.push_back(lane[(size_t)s]);
            };
            cut(all.force, part.force);
            cut(all.timing, part.timing);
            cut(all.palm, part.palm);
            cut(all.pick, part.pick);
            cut(all.motion, part.motion);
            cut(all.pressure, part.pressure);
            cut(all.technique, part.technique);
            return part;
        }

        // `part` written from step `at` (as far as a lane can be written)
        static void write(Song &song, int at, const models::FeelLanes &part)
        {
            if (part.empty() || at < 0 || at >= max_steps(song))
                return;
            reach(song, at + (int)part.force.size());
            song.zones.remove(-1, at, at + (int)part.force.size());
            auto put = [&](const std::vector<double> &in, std::vector<double> &lane)
            {
                for (size_t k = 0; k < in.size() && at + k < lane.size(); ++k)
                    lane[at + k] = in[k];
            };
            put(part.force, song.feel.force);
            put(part.timing, song.feel.timing);
            put(part.palm, song.feel.palm);
            put(part.pick, song.feel.pick);
            for (int k = FEEL_LANES; k < FEEL_STORAGE_LANES; ++k)
            {
                auto &dst = lane(song.feel, k);
                const auto &src = k == TECHNIQUE_LANE ? part.technique : k == FEEL_LANES ? part.motion : part.pressure;
                if (!dst.empty() || !src.empty())
                {
                    dst.resize(song.feel.force.size());
                    std::fill_n(dst.begin() + at, std::min(part.force.size(), dst.size() - at), 0.0);
                    put(src, dst);
                }
            }
        }

        // another preset for the pattern: a preset only says which strokes hit harder, so it draws the Force lane again
        // and keeps the Timing and Palm lanes as written (a pattern with no lanes written simply follows the preset)
        static void apply_preset(Song &song, int preset)
        {
            if (song.feel.empty())
            {
                song.feel_preset = preset;
                return;
            }
            ensure_lanes(song);
            song.feel_preset = preset;
            const auto drawn = FeelCurve::preset_lanes(preset, song.meter(), (int)song.feel.force.size(), song.feel_rate);
            for (size_t s = 0; s < song.feel.force.size(); ++s)
                song.feel.force[s] = notch(drawn.force[s]);
        }

        static void clone(Song &song, int from, int count)
        {
            ensure_lanes(song);
            if (count <= 0)
                return;
            for (int s = from + count; s < song.steps(); ++s)
            {
                const int src = from + (s - from) % count;
                copy_step(song.feel, src, s);
            }
        }

        // Smooth, incommensurate cycles in musical time. A phase moves along the same gesture.
        static double movement(double beat, double phase = 0.0)
        {
            const double x = beat + phase;
            return 0.50 * std::sin(0.73 * x) + 0.32 * std::sin(1.619 * x + 0.4) +
                   0.18 * std::sin(3.117 * x + std::sin(0.33 * x));
        }

        static int level(const Song &s, const Meter &meter, int i)
        {
            if (i % s.feel_rate == 0)
                return meter.level(i / s.feel_rate * FEEL_BASE);
            return (2 * i) % s.feel_rate == 0 ? 3 : 4;
        }

        static void vary(Song &song, int from, int count, unsigned phase)
        {
            ensure_lanes(song);
            const Meter meter = song.meter();
            for (int i = from; i < std::min(from + count, song.steps()); ++i)
            {
                if (level(song, meter, i) <= 1)
                    continue;
                const double beat = song.step_beat(i);
                auto &f = song.feel.force[(size_t)i];
                f = notch(f + 0.23 * movement(beat, phase));
                auto &t = song.feel.timing[(size_t)i];
                t = notch(t + 0.12 * movement(beat, phase + 1.0));
                auto &p = song.feel.pick[(size_t)i];
                if (p != 0.0)
                    p = std::copysign(std::clamp(std::abs(p) + 0.08 * movement(beat, phase), 0.01, 1.0), p);
            }
        }

        static void groove(Song &song, int from, int count, unsigned phase)
        {
            ensure_lanes(song);
            const Meter meter = song.meter();
            for (int i = from; i < std::min(from + count, song.steps()); ++i)
            {
                const int l = level(song, meter, i);
                const double breath = movement(song.step_beat(i), phase);
                const double accent = l == 0 ? 1.0 : std::clamp(METER_WEIGHTS[l] + breath * 0.18, 0.0, 0.95);
                song.feel.force[(size_t)i] = notch((accent - 0.4) / FEEL_WEIGHT_SPAN);
                song.feel.timing[(size_t)i] = notch(0.16 * breath);
                song.feel.palm[(size_t)i] = notch(0.75 * (1.0 - accent), false);
            }
        }

    private:
        // the lanes over the pattern's steps: the preset's, with what is written played over them (a pattern grown or
        // cut keeps the curve it had)
        static models::FeelLanes resized(const Song &song)
        {
            auto lanes = FeelCurve::preset_lanes(song.feel_preset, song.meter(), song.steps(), song.feel_rate);
            const FeelCurve written = song.feel_curve();
            if (!song.feel.empty())
                for (int s = 0; s < song.steps(); ++s)
                {
                    lanes.force[(size_t)s] = written.force(song.step_beat(s));
                    lanes.timing[(size_t)s] = written.timing(song.step_beat(s));
                    lanes.palm[(size_t)s] = written.palm(song.step_beat(s));
                }
            // written out to be edited: on the notches
            for (size_t s = 0; s < lanes.force.size(); ++s)
            {
                lanes.force[s] = notch(lanes.force[s]);
                lanes.timing[s] = notch(lanes.timing[s]);
                lanes.palm[s] = notch(lanes.palm[s], false);
            }
            lanes.pick = song.feel.pick;
            lanes.motion = song.feel.motion;
            lanes.pressure = song.feel.pressure;
            lanes.technique = song.feel.technique;
            return lanes;
        }

        static void copy_step(models::FeelLanes &l, int from, int to)
        {
            l.force[(size_t)to] = l.force[(size_t)from];
            l.timing[(size_t)to] = l.timing[(size_t)from];
            l.palm[(size_t)to] = l.palm[(size_t)from];
            l.pick[(size_t)to] = l.pick[(size_t)from];
            for (auto *extra : {&l.motion, &l.pressure, &l.technique})
                if (!extra->empty())
                {
                    extra->resize(l.force.size());
                    (*extra)[(size_t)to] = (*extra)[(size_t)from];
                }
        }

    };

} // namespace grmg
