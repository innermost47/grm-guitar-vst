// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// A change of structure, as one step of the global history: made while a StructureStep lives, it is one StructureEdit
// (the structure from before to after) and every setting it moves, one step with them. Steps nest (opening a tablature
// adds and removes guitars): only the outermost records. Nothing is recorded when the structure did not change.
// Message thread only.
#pragma once

#include <optional>

#include "EditHistory.h"
#include "../../models/structure.hpp"

class GRMGuitarProcessor;

class StructureStep
{
public:
    explicit StructureStep(GRMGuitarProcessor &processor);
    ~StructureStep();

    StructureStep(const StructureStep &) = delete;
    StructureStep &operator=(const StructureStep &) = delete;

private:
    GRMGuitarProcessor &processor;
    EditHistory::Group group; // declared first: closes last, after the structure's edit is recorded
    std::optional<grmg::models::Structure> before; // the outermost step only
};
