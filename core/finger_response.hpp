// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#pragma once

#include <algorithm>
#include <cmath>
#include "grm.hpp"
#include "../constants/core.hpp"

namespace grmg
{
    // One pad loading two outgoing transverse waves. Solve the finger's travel, the
    // force split and the available friction together, outside the audio callback.
    inline models::FingerResponse finger_response(double force, double impedance, double tension, double pressure)
    {
        grm::Network net;
        net.add_node("grip", force, false, true);
        net.add_node("Zs", impedance, false, true);
        net.add_node("T", tension, false, true);
        net.add_node("drive", 1.0);
        net.add_node("contact", TAU_LAND);
        net.add_node("recovery", 0.06);
        net.add_node("speed", SLIDE_SPEED);
        net.add_node("pad", 1.0);
        net.add_node("waves", 0.02);
        net.add_node("slope", 0.003);
        net.add_node("transfer", 0.2);
        net.add_sum("contact energy split", {{"pad", 1}, {"transfer", 1}}, 1, 1e-8, {{"pad", 2}, {"transfer", 2}});
        net.add_log("work over action", {{"drive", 2}, {"grip", -1}}, -std::log10(GRIP_REF), 1e-8);
        net.add_log("rise time", {{"contact", 1}, {"drive", 1}}, std::log10(TAU_LAND), 1e-8);
        net.add_log("return over one finger spacing", {{"recovery", 2}, {"grip", 1}},
                    std::log10(2 * HAND_MASS * FINGER_SPREAD), 1e-8);
        net.add_log("travel speed", {{"speed", 1}, {"drive", -1}}, std::log10(SLIDE_SPEED), 1e-8);
        net.add_sum("incident amplitude", {{"pad", 1}, {"waves", 1}}, 1, 1e-8);
        net.add_log("pad and string impedance", {{"waves", 1}, {"pad", -1}, {"contact", -1}, {"Zs", -1}},
                    std::log10(2 / HAND_MASS), 1e-8);
        net.add_log("transverse friction", {{"slope", 1}, {"T", 1}, {"grip", -1}, {"pad", -1}},
                    std::log10(MU_FRICTION), 1e-8);
        // The pad presses the short span between adjacent wires. In the
        // small-slope limit h = (P/T) a b / (a + b). Only the transferred
        // share of that deflection enters the moving string.
        net.add_node("press", pressure, false, true);
        net.add_node("deflection", 0.01);
        net.add_log("transferred finger slope", {{"deflection", 1}, {"T", 1}, {"press", -1}, {"transfer", -1}}, 0, 1e-8);
        const auto r = net.solve();
        return {r["drive"], r["contact"], r["slope"], r["pad"], r["recovery"], r["speed"], r["transfer"], r["deflection"]};
    }
}
