// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// cone_field.hpp
//
// What a close microphone hears of a guitar speaker's cone, off the audio thread:
//   - the cone is rigid at low frequencies, then breaks up into bending modes (Zollner, Physics of the Electric
//     Guitar 11.3): standing waves from the voice coil, which holds them, to the soft rim, where they swing the most
//     ("the rim vibrates more strongly"). Its breathing modes (no nodal diameter) are stiffened by the paper's
//     membrane stiffness up to the cone's ring frequency, the 2.5-3 kHz peak of guitar speakers; the modes with nodal
//     diameters start low (350 Hz on a 12" Celestion) and are only driven by the cone's small asymmetries;
//   - each point of the cone moves with the coil plus its modes; the dust cap rides on the coil;
//   - the microphone, an inch in front of the grille somewhere between the dust cap and the edge, hears every point
//     of the cone and of the cap through the Rayleigh integral (each a little source, delayed and weakened by its
//     distance): on the cap it hears the cap and the cone's breathing modes in phase; towards the edge it hears the
//     rim close by and the modes with nodal diameters, and the far side of the cone late.
// The result is the pressure at the microphone for the cone's acceleration, frequency by frequency.
#pragma once

#include <algorithm>
#include <cmath>
#include <complex>
#include <utility>
#include <vector>

#include "../../constants/core.hpp"
#include "../../models/amp.hpp"

namespace grmg
{
    class ConeField
    {
    public:
        using cplx = std::complex<double>;

        // the speed of bending-free waves in the cone's paper, and its ring frequency c / (2 pi R), R the distance
        // from the cone to its axis across the cone (its mean radius over the cosine of its half angle)
        static double paper_speed() { return std::sqrt(CONE_PAPER_E / (CONE_PAPER_RHO * (1.0 - CONE_PAPER_NU * CONE_PAPER_NU))); }
        static double ring_hz(double speed)
        {
            const double half_angle = std::atan((CONE_RADIUS - COIL_RADIUS) / CONE_DEPTH);
            const double across = 0.5 * (CONE_RADIUS + COIL_RADIUS) / std::cos(half_angle);
            return speed / (2.0 * PI * across);
        }

        // the cone's modes: bending frequencies as a clamped plate's, lambda_mn ~ pi (n + m / 2) (Leissa's
        // asymptote), set by the lowest one (two nodal diameters, one ring); the breathing modes stiffened up to the
        // ring frequency
        static std::vector<models::ConeMode> modes(double ring)
        {
            std::vector<models::ConeMode> out;
            const double lowest = std::pow(1.0 + 2.0 / 2.0, 2.0); // (n + m / 2)^2 of the (2, 1) mode
            for (int m = 0; m <= CONE_MAX_DIAMETERS; ++m)
                for (int n = 1; n <= CONE_MAX_RINGS; ++n)
                {
                    const double bending = CONE_LOWEST_MODE_HZ * std::pow(n + 0.5 * m, 2.0) / lowest;
                    const double hz = m == 0 ? std::sqrt(ring * ring + bending * bending) : bending;
                    // below its lowest mode the cone stays rigid (Zollner: up to about 300 Hz)
                    if (hz < 0.9 * CONE_LOWEST_MODE_HZ || hz > CONE_TOP_MODE_HZ)
                        continue;
                    out.push_back({m, n, hz, 0.0});
                }
            return out;
        }

        // mic: 0 on the dust cap, 1 near the cone's edge; modes: as `modes` gave them (their shares are filled in)
        ConeField(double mic, std::vector<models::ConeMode> modes) : modes_(std::move(modes))
        {
            mic_x_ = std::clamp(mic, 0.0, 1.0) * CAB_MIC_REACH * CONE_RADIUS;
            build_grid();
            for (auto &mode : modes_)
            {
                std::vector<double> along_cone;
                for (const auto &r : rings_)
                    along_cone.push_back(r.on_cap ? 0.0 : shape(mode, r.radius));
                shapes_.push_back(std::move(along_cone));
                mode.share = participation(shapes_.back(), mode.m);
                // the share of the cone's mass the mode carries along the axis: only the breathing modes push back
                // on the coil (the others' sides cancel)
                masses_.push_back(mode.m == 0 ? mode.share * moment(shapes_.back()) / moment(std::vector<double>(rings_.size(), 1.0)) : 0.0);
            }
        }

        const std::vector<models::ConeMode> &solved_modes() const { return modes_; }

        // the pressure at the microphone (arbitrary units) per frequency, for a unit acceleration of the coil
        // (hz: an evenly spaced grid from 0, step hz[1])
        std::vector<cplx> pressure(const std::vector<double> &hz) const
        {
            const size_t bins = hz.size();
            const double step = bins > 1 ? hz[1] - hz[0] : 0.0;
            const int harmonics = CONE_MAX_DIAMETERS + 1;
            // the field of each ring, split by angular harmonic: sum over the ring of cos(m theta) e^{-jkR} / R dA
            // the microphone is a cardioid: half the pressure, half the air's velocity along its axis (rho c u). Near
            // a source the velocity carries an extra 1 / (jkR) (the proximity effect: the lows of a close microphone)
            std::vector<cplx> near(bins, 0.0);
            for (size_t b = 1; b < bins; ++b)
                near[b] = 1.0 / cplx(0.0, 2.0 * PI * hz[b] / C_AIR_DEFAULT);
            std::vector<std::vector<cplx>> field((size_t)(rings_.size() * harmonics), std::vector<cplx>(bins));
            for (size_t i = 0; i < rings_.size(); ++i)
                for (const auto &p : rings_[i].points)
                {
                    const cplx turn = std::polar(1.0, -2.0 * PI * step * p.distance / C_AIR_DEFAULT);
                    const double pressure = 0.5 + 0.5 * p.axis, velocity = 0.5 * p.axis / p.distance;
                    cplx e = p.area / p.distance;
                    for (size_t b = 0; b < bins; ++b)
                    {
                        const cplx heard = (pressure + velocity * near[b]) * e;
                        for (int m = 0; m < harmonics; ++m)
                            field[i * harmonics + (size_t)m][b] += p.cos_m[(size_t)m] * heard;
                        e *= turn;
                    }
                }
            std::vector<cplx> out(bins);
            const double wc = 2.0 * PI * DUST_CAP_HZ;
            for (size_t b = 0; b < bins; ++b)
            {
                const double w = 2.0 * PI * hz[b];
                const cplx s(0.0, w);
                const cplx cap = wc * wc / (s * s + s * wc / DUST_CAP_Q + wc * wc);
                // the coil's motion against the mass it still carries: the cone's apparent mass (each breathing
                // mode's mass follows w_n^2 / (w_n^2 - w^2), the rest moves rigidly) and the air's, which falls away
                // above ka = 1
                cplx cone_mass = 1.0;
                for (size_t k = 0; k < modes_.size(); ++k)
                {
                    const double wn = 2.0 * PI * modes_[k].hz;
                    cone_mass += masses_[k] * ((wn * wn) / (wn * wn - w * w + s * wn / CONE_MODE_Q) - 1.0);
                }
                const double ka = w / C_AIR_DEFAULT * CONE_RADIUS;
                const cplx carried = (1.0 - CONE_MASS_SHARE - AIR_MASS_SHARE) + CONE_MASS_SHARE * cone_mass + AIR_MASS_SHARE / (1.0 + ka * ka);
                const cplx coil = 1.0 / carried;
                cplx p = 0.0;
                // the rigid motion: the cap on the coil, the cone with it
                for (size_t i = 0; i < rings_.size(); ++i)
                    p += (rings_[i].on_cap ? cap : cplx(1.0)) * field[i * harmonics][b];
                // each mode's swing relative to the coil (base excitation: w^2 / (wn^2 - w^2 + j w wn / Q))
                for (size_t k = 0; k < modes_.size(); ++k)
                {
                    const auto &mode = modes_[k];
                    const double wn = 2.0 * PI * mode.hz;
                    const cplx swing = mode.share * (w * w) / (wn * wn - w * w + s * wn / CONE_MODE_Q);
                    cplx heard = 0.0;
                    for (size_t i = 0; i < rings_.size(); ++i)
                        if (!rings_[i].on_cap)
                            heard += shapes_[k][i] * field[i * harmonics + (size_t)mode.m][b];
                    p += swing * heard;
                }
                out[b] = coil * p;
            }
            return out;
        }

    private:
        struct Point
        {
            double distance = 1.0, area = 0.0;
            double axis = 1.0; // the cosine of the angle it is heard at, off the microphone's axis
            std::vector<double> cos_m;
        };
        struct Ring
        {
            double radius = 0.0;
            bool on_cap = false;
            std::vector<Point> points;
        };

        std::vector<models::ConeMode> modes_;
        std::vector<std::vector<double>> shapes_; // each mode's shape on each ring (0 on the cap)
        std::vector<double> masses_;              // each mode's effective share of the cone's mass
        double mic_x_ = 0.0;
        std::vector<Ring> rings_;

        // the cone's surface: from the coil (CONE_DEPTH deep) to the rim (in the baffle's plane); the dust cap's dome
        static double depth_at(double r)
        {
            const double cone = -CONE_DEPTH * (CONE_RADIUS - r) / (CONE_RADIUS - COIL_RADIUS);
            if (r >= DUST_CAP_RADIUS)
                return cone;
            const double edge = -CONE_DEPTH * (CONE_RADIUS - DUST_CAP_RADIUS) / (CONE_RADIUS - COIL_RADIUS);
            return edge + DUST_CAP_DOME * (1.0 - (r / DUST_CAP_RADIUS) * (r / DUST_CAP_RADIUS));
        }

        // how far along the cone a radius is: 0 at the dust cap's glue line (the coil holds it), 1 at the rim
        static double along(double r) { return (r - DUST_CAP_RADIUS) / (CONE_RADIUS - DUST_CAP_RADIUS); }

        // a mode's shape along the cone: held at the coil, swinging at the soft rim
        static double shape(const models::ConeMode &mode, double r) { return std::sin((mode.n - 0.5) * PI * along(r)); }

        void build_grid()
        {
            const int cap_rings = std::max(2, (int)std::lround(CONE_GRID_RINGS * DUST_CAP_RADIUS / CONE_RADIUS));
            const int cone_rings = CONE_GRID_RINGS - cap_rings;
            auto add = [&](double r, double dr, bool on_cap)
            {
                Ring ring;
                ring.radius = r;
                ring.on_cap = on_cap;
                const double dtheta = 2.0 * PI / CONE_GRID_ANGLES;
                const double z = depth_at(r);
                for (int j = 0; j < CONE_GRID_ANGLES; ++j)
                {
                    const double theta = (j + 0.5) * dtheta;
                    const double x = r * std::cos(theta), y = r * std::sin(theta);
                    const double dz = CAB_MIC_DISTANCE - z;
                    Point p;
                    p.distance = std::sqrt((x - mic_x_) * (x - mic_x_) + y * y + dz * dz);
                    p.axis = dz / p.distance;
                    p.area = r * dr * dtheta; // projected on the baffle: the cone moves along its axis
                    for (int m = 0; m <= CONE_MAX_DIAMETERS; ++m)
                        p.cos_m.push_back(std::cos(m * theta));
                    ring.points.push_back(std::move(p));
                }
                rings_.push_back(std::move(ring));
            };
            const double dr_cap = DUST_CAP_RADIUS / cap_rings;
            for (int i = 0; i < cap_rings; ++i)
                add((i + 0.5) * dr_cap, dr_cap, true);
            const double dr_cone = (CONE_RADIUS - DUST_CAP_RADIUS) / cone_rings;
            for (int i = 0; i < cone_rings; ++i)
                add(DUST_CAP_RADIUS + (i + 0.5) * dr_cone, dr_cone, false);
        }

        // how much of the coil's motion a mode takes: the expansion of the rigid motion (1 everywhere on the cone)
        // on the mode, its mass spread with the cone's area (r dr); the modes with nodal diameters get the
        // asymmetries' share of it
        // a shape's sum over the cone's mass (r dr: the rings are evenly spaced)
        double moment(const std::vector<double> &phi) const
        {
            double sum = 0.0;
            for (size_t i = 0; i < rings_.size(); ++i)
                if (!rings_[i].on_cap)
                    sum += phi[i] * rings_[i].radius;
            return sum;
        }

        double participation(const std::vector<double> &phi, int m) const
        {
            double num = 0.0, den = 0.0;
            for (size_t i = 0; i < rings_.size(); ++i)
            {
                if (rings_[i].on_cap)
                    continue;
                num += phi[i] * rings_[i].radius;
                den += phi[i] * phi[i] * rings_[i].radius;
            }
            const double share = den > 0.0 ? num / den : 0.0;
            return m == 0 ? share : CONE_ASYMMETRY * share;
        }
    };
}
