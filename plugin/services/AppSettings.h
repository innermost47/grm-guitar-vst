// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#pragma once

#include <JuceHeader.h>
#include "../../constants/ui.hpp"

namespace ui
{
    inline juce::PropertiesFile::Options appSettings(const juce::String &suffix = ".settings")
    {
        juce::PropertiesFile::Options options;
        options.applicationName = SETTINGS_NAME;
        options.folderName = SETTINGS_NAME;
        options.filenameSuffix = suffix;
        options.osxLibrarySubFolder = "Application Support";
        return options;
    }
}
