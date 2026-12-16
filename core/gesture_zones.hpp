// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#pragma once
#include <istream>
#include <ostream>
#include "../constants/core.hpp"

namespace grmg
{
    // Disjoint spans on each lane, in the pattern's storage grid. The audio thread only
    // sees the resolved values. Each point remembers the input to Add/Blend and any pencil edit.
    class GestureZones
    {
        using Zone = models::GestureZone;
        using Gesture = models::Gesture;
        std::vector<Zone> spans;

        static void writeRecipe(std::ostream &o, const Gesture &g)
        {
            o << g.lane << " " << g.shape << " " << g.source << " " << g.mode << " " << g.profile
              << " " << g.start << " " << g.end << " " << g.bend << " " << g.variation << " " << g.smooth
              << " " << g.link << " " << g.amount << " " << g.phase << " ";
        }

        static bool readRecipe(std::istream &in, Gesture &g)
        {
            return (in >> g.lane >> g.shape >> g.source >> g.mode >> g.profile >> g.start >> g.end >>
                    g.bend >> g.variation >> g.smooth >> g.link >> g.amount >> g.phase) &&
                   g.source >= -1 && g.source < FEEL_LANES && g.mode >= 0 && g.mode <= 2 &&
                   g.profile >= -1 && g.profile < (int)std::size(GESTURE_PROFILES) &&
                   std::isfinite(g.phase) && std::abs(g.link) <= 1 && g.amount >= 0 && g.amount <= 1;
        }

    public:
        const auto &all() const { return spans; }
        void clear() { spans.clear(); }
        static auto &lane(models::FeelLanes &l, int k)
        {
            if (k == TECHNIQUE_LANE) return l.technique;
            return k == 4 ? l.motion : k == 5 ? l.pressure : k == PICK_LANE ? l.pick : k == 0 ? l.force : k == 1 ? l.timing : l.palm;
        }

        const Zone *find(int k, int step = -1) const
        {
            for (auto it = spans.rbegin(); it != spans.rend(); ++it)
                if ((k < 0 ? it->group.profile >= 0 : it->recipe.lane == k) &&
                    (step < 0 || (step >= it->first && step < it->end())))
                    return &*it;
            return nullptr;
        }

        void refine(int factor)
        {
            for (auto &z : spans)
            {
                z.first *= factor;
                auto old = std::move(z.points);
                z.points.clear();
                for (const auto &p : old)
                    z.points.insert(z.points.end(), factor, p);
            }
        }

        // Splitting retains the actual gesture on both sides of the replacement.
        void remove(int laneIndex, int from, int to)
        {
            std::vector<Zone> kept;
            for (auto &z : spans)
            {
                if ((laneIndex >= 0 && z.recipe.lane != laneIndex) || z.end() <= from || z.first >= to)
                {
                    kept.push_back(std::move(z));
                    continue;
                }
                if (z.first < from)
                {
                    kept.push_back(z);
                    kept.back().points.resize((size_t)(from - z.first));
                }
                if (z.end() > to)
                {
                    z.points.erase(z.points.begin(), z.points.begin() + (to - z.first));
                    z.first = to;
                    kept.push_back(std::move(z));
                }
            }
            spans = std::move(kept);
        }

        void replace(Zone z, bool reset)
        {
            for (const auto &old : spans)
                if (old.recipe.lane == z.recipe.lane)
                    for (int i = std::max(z.first, old.first); i < std::min(z.end(), old.end()); ++i)
                    {
                        const auto &p = old.points[(size_t)(i - old.first)];
                        auto &q = z.points[(size_t)(i - z.first)];
                        if (!reset)
                            q.edit = p.edit;
                        if (z.first == old.first && z.end() == old.end())
                            q.under = p.under;
                    }
            remove(z.recipe.lane, z.first, z.end());
            spans.push_back(std::move(z));
        }

        // Resolve sources before dependants at each instant. Opposite links in disjoint
        // ranges are independent. Detect cycles even when an edit masks their output.
        bool resolve(models::FeelLanes &l, bool capture = false)
        {
            if (spans.empty())
                return true;
            int end = 0;
            for (const auto &z : spans)
                end = std::max(end, z.end());
            std::vector<std::array<Zone *, FEEL_LANES>> timeline((size_t)end);
            for (auto &z : spans)
            {
                const int k = z.recipe.lane;
                auto &dst = lane(l, k);
                if (z.end() > (int)dst.size())
                    return false;
                for (int i = z.first; i < z.end(); ++i)
                {
                    auto &slot = timeline[(size_t)i][(size_t)k];
                    if (slot)
                        return false;
                    slot = &z;
                    auto &p = z.points[(size_t)(i - z.first)];
                    if (capture && std::abs(dst[(size_t)i] - p.last) > 1e-8)
                        p.edit = dst[(size_t)i];
                }
            }
            for (size_t i = 0; i < timeline.size(); ++i)
            {
                auto &row = timeline[i];
                auto visit = [&](auto &self, int k, int path) -> bool
                {
                    auto *&zone = row[(size_t)k];
                    if (!zone)
                        return true;
                    if (path & (1 << k))
                        return false;
                    const auto &g = zone->recipe;
                    auto &p = zone->points[i - zone->first];
                    double v = k == PICK_LANE ? std::abs(p.raw) : p.raw;
                    if (g.source >= 0)
                    {
                        if (!self(self, g.source, path | (1 << k)))
                            return false;
                        const auto &source = lane(l, g.source);
                        double x = i < source.size() ? source[i] : 0;
                        x = g.source < 2 ? 0.5 + 0.5 * x : std::abs(x);
                        if (g.link < 0)
                            x = 1 - x;
                        v += std::abs(g.link) * ((k < 2 ? 2 * x - 1 : x) - v);
                    }
                    if (k == PICK_LANE)
                        v = std::copysign(v, p.raw);
                    v *= g.amount;
                    if (g.mode)
                        v = (p.under + v) * (g.mode == 1 ? 0.5 : 1.0);
                    p.last = p.edit <= 1 ? p.edit : std::clamp(v, k == 2 ? 0.0 : -zone->limit, zone->limit);
                    lane(l, k)[i] = p.last;
                    zone = nullptr;
                    return true;
                };
                for (int k = 0; k < FEEL_LANES; ++k)
                    if (!visit(visit, k, 0))
                        return false;
            }
            return true;
        }

        void resetEdits(models::FeelLanes &l, int k, int from, int to)
        {
            for (auto &z : spans)
                if (k < 0 || k == z.recipe.lane)
                    for (int i = std::max(from, z.first); i < std::min(to, z.end()); ++i)
                        z.points[(size_t)(i - z.first)].edit = 2;
            resolve(l);
        }

        void write(std::ostream &o) const
        {
            for (const auto &z : spans)
            {
                o << "feel_zone " << z.first << " " << z.rate << " " << z.limit << " " << z.points.size() << " ";
                writeRecipe(o, z.recipe);
                writeRecipe(o, z.group);
                for (const auto &p : z.points)
                    o << p.raw << " " << p.under << " " << p.edit << " ";
                o << "\n";
            }
        }

        bool read(std::istream &in, int maxSteps, int rate)
        {
            Zone z;
            int n;
            if (!(in >> z.first >> z.rate >> z.limit >> n) || z.first < 0 || n <= 0 ||
                n > maxSteps - z.first || z.rate <= 0 || rate % z.rate || z.limit <= 0 || z.limit > 1 ||
                !readRecipe(in, z.recipe) || !readRecipe(in, z.group) || z.recipe.lane < 0 ||
                z.recipe.lane >= FEEL_LANES || z.recipe.shape < 0 ||
                z.recipe.shape >= (int)std::size(GESTURE_SHAPES[0]))
                return false;
            z.points.resize((size_t)n);
            for (auto &p : z.points)
                if (!(in >> p.raw >> p.under >> p.edit) || !std::isfinite(p.raw) || !std::isfinite(p.under) ||
                    (p.edit != 2 && !(p.edit >= -1 && p.edit <= 1)))
                    return false;
            spans.push_back(std::move(z));
            return true;
        }
    };
} // namespace grmg
