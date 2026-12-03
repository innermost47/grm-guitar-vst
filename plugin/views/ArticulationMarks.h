// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// How a note of the roll shows its articulation, as a tablature does: its fret written <5> for a touched harmonic
// and 5 PH for a pinched one; a slur from the note before for a legato (h up, p down, t for a tap), a slash for a
// slide (/ up, \ down), an arrow and its amount for a bend, a wave for a vibrato.
#pragma once

#include <JuceHeader.h>

#include "../../models/core.hpp"

class ArticulationMarks
{
public:
	// the fret as the note writes it
	static juce::String fretLabel(const grmg::models::RollNote &n);

	// between the note before on its string (its fret, -1: none) and the note at `r`: the slur or the slash
	static void drawJoin(juce::Graphics &g, const grmg::models::RollNote &n, int previousFret, juce::Rectangle<float> r);

	// over the note at `r`: its bend and its vibrato
	static void drawOver(juce::Graphics &g, const grmg::models::RollNote &n, juce::Rectangle<float> r);

private:
	static juce::String bendLabel(double semitones); // 1/2, full, 1 1/2, 2 (tones)
};
