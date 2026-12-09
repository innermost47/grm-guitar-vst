// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#include "StructureStep.h"
#include "../PluginProcessor.h"

StructureStep::StructureStep(GRMGuitarProcessor &p) : processor(p), group(p.getHistory())
{
    if (processor.getHistory().enterStructure())
        before = processor.captureStructure();
}

StructureStep::~StructureStep()
{
    if (!processor.getHistory().leaveStructure() || !before)
        return;
    const auto after = processor.captureStructure();
    if (*before != after)
        processor.getHistory().recordStructure(*before, after);
}
