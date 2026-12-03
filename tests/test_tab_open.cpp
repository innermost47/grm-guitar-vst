// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// A tablature opened in the plugin (Anthony, 03/12/2026: open Guitar Pro tabs in the roll): the file read, what
// opening it does said before (its guitars, patterns, the song's sections, what it leaves out), then its guitars in
// place of the session's: as many as it has, the first ones keeping their sound, each with its track's tuning (the
// list's when it has one, Custom otherwise), its patterns and their arrangement. A file it cannot read says why.
#include <cstdio>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../plugin/PluginProcessor.h"
#include "../plugin/services/TablatureFile.h"

static int failures = 0, checks = 0;
static void check(bool ok, const char *what)
{
    ++checks;
    if (!ok)
    {
        ++failures;
        std::printf("FAIL  %s\n", what);
    }
}

static juce::File fixture(const char *name) { return juce::File(GRMG_TAB_FIXTURES).getChildFile(name); }

static float plain(GRMGuitarProcessor &p, int g, const char *id)
{
    auto *param = p.params.getParameter(GuitarTrack::paramId(g, id));
    return param->convertFrom0to1(param->getValue());
}

static void set(GRMGuitarProcessor &p, int g, const char *id, float value)
{
    auto *param = p.params.getParameter(GuitarTrack::paramId(g, id));
    param->setValueNotifyingHost(param->convertTo0to1(value));
}

static grmg::models::TabGuitar guitar(std::array<int, 6> open, int patterns)
{
    grmg::models::TabGuitar g;
    g.open = open;
    for (int k = 0; k < patterns; ++k)
    {
        grmg::Song s;
        s.bars = k + 1;
        g.patterns.push_back(s);
    }
    for (int k = patterns; k-- > 0;)
        g.order.push_back(k);
    return g;
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;

    // ---- the file, read and said
    const auto opened = TablatureFile::open(fixture("RSE.gp5"));
    check(opened.error.isEmpty() && opened.guitars.size() == 2, "a Guitar Pro 5 file: its two guitars");
    const auto said = TablatureFile::summary(opened);
    check(said.contains("2 guitars") && said.contains("take the place"), "what opening it does is said before");
    const auto repeated = TablatureFile::open(fixture("Measure Header.gp5"));
    check(TablatureFile::summary(repeated).contains("plays 4 sections"), "a song that plays a pattern again says so");
    const auto broken = TablatureFile::open(fixture("README.md"));
    check(broken.error.isNotEmpty() && TablatureFile::summary(broken).contains("cannot be read"), "a file it does not read says why");
    check(TablatureFile::patterns() == "*.gp3;*.gp4;*.gp5", "the file picker shows the formats read");

    // ---- opened in place of the session's guitars
    GRMGuitarProcessor processor;
    set(processor, 0, "force", 2.5f);
    processor.openTablature(opened.guitars);
    check(processor.getGuitarCount() == 2 && processor.getSelectedGuitar() == 0, "as many guitars as the tablature has");
    check(std::abs(plain(processor, 0, "force") - 2.5f) < 1e-4f, "the guitar already there keeps its sound");
    check(processor.guitar(1).getPatterns().size() == opened.guitars[1].patterns.size() &&
              processor.guitar(1).getArrangement().order == opened.guitars[1].order,
          "each guitar its patterns and their arrangement");

    // tunings: one of the list, one of its own; fewer guitars than before
    processor.openTablature({guitar({38, 45, 50, 55, 59, 64}, 2), guitar({36, 43, 48, 53, 57, 62}, 1)});
    processor.openTablature({guitar({38, 45, 50, 55, 59, 64}, 3)});
    check(processor.getGuitarCount() == 1, "fewer guitars: the ones past them go");
    check((int)std::lround(plain(processor, 0, "tuning")) == 2 && processor.guitar(0).openNotes()[0] == 38, "a tuning of the list: Drop D");
    check(processor.guitar(0).getPatterns().size() == 3 && processor.guitar(0).getArrangement().order == std::vector<int>({2, 1, 0}),
          "its three patterns, in the order it plays them");
    processor.openTablature({guitar({40, 45, 50, 55, 59, 64}, 1), guitar({36, 43, 48, 53, 57, 62}, 1)});
    check((int)std::lround(plain(processor, 1, "tuning")) == grmg::CUSTOM_TUNING &&
              processor.guitar(1).openNotes() == std::array<int, 6>({36, 43, 48, 53, 57, 62}),
          "a tuning not in the list: Custom, its own notes");

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
