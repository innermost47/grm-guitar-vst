// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#include "TablatureFile.h"

#include <stdexcept>

#include "../../core/tab/tab_file.hpp"
#include "../../core/tab/tab_import.hpp"

TablatureFile::Opened TablatureFile::open(const juce::File &file)
{
    Opened opened;
    opened.name = file.getFileNameWithoutExtension();
    juce::MemoryBlock data;
    if (!file.loadFileAsData(data))
    {
        opened.error = "The file could not be opened.";
        return opened;
    }
    const auto *begin = static_cast<const std::uint8_t *>(data.getData());
    const std::vector<std::uint8_t> bytes(begin, begin + data.getSize());
    try
    {
        const auto score = grmg::TabFile::read(bytes, file.getFileExtension().toStdString(), opened.report);
        if (!score.title.empty())
            opened.name = juce::String::fromUTF8(score.title.c_str());
        opened.guitars = grmg::TabImport::guitars(score, opened.report);
    }
    catch (const std::exception &e)
    {
        opened.error = juce::String::fromUTF8(e.what());
    }
    return opened;
}

juce::String TablatureFile::patterns() { return grmg::TabFile::patterns(); }

juce::String TablatureFile::summary(const Opened &opened)
{
    if (opened.error.isNotEmpty())
        return "This tablature cannot be read: " + opened.error;
    if (opened.guitars.empty())
        return "There is no six-string guitar in this tablature.";
    const auto &first = opened.guitars.front();
    const int guitars = (int)opened.guitars.size(), patterns = (int)first.patterns.size();
    juce::String text;
    text << guitars << (guitars == 1 ? " guitar, " : " guitars, ") << patterns << (patterns == 1 ? " pattern" : " patterns");
    if (first.order.size() > first.patterns.size())
        text << " (the song plays " << (int)first.order.size() << " sections: the order is kept for the arrangement)";
    text << ". They take the place of this session's guitars and patterns: the guitars already here keep their sound "
            "and take their track's tuning.";
    if (!opened.report.lines.empty())
    {
        text << "\n";
        for (const auto &line : opened.report.lines)
            text << "\n- " << juce::String::fromUTF8(line.c_str());
    }
    return text;
}
