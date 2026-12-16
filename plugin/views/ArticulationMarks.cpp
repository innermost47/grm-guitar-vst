// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#include "ArticulationMarks.h"

#include <algorithm>
#include <cmath>

#include "../../constants/ui.hpp"

using grmg::models::RollNote;

using namespace ui::marks;

juce::String ArticulationMarks::fretLabel(const RollNote &n)
{
	const juce::String fret = n.dead ? juce::String("x") : juce::String(n.fret);
	if (n.harmonic == RollNote::touched)
		return "<" + fret + ">";
	if (n.harmonic == RollNote::pinch)
		return fret + " PH";
	return fret;
}

void ArticulationMarks::drawJoin(juce::Graphics &g, const RollNote &n, int previousFret, juce::Rectangle<float> r)
{
	if (n.attack == RollNote::picked)
		return;
	const float x = r.getX(), reach = std::min(JOIN_REACH, r.getWidth() * 0.5f);
	g.setColour(BETWEEN);
	if (n.attack == RollNote::tap)
	{
		g.setFont(ui::font(LABEL_SIZE, true));
		g.drawText("T", r.withHeight(12).translated(0, -13), juce::Justification::centred, false);
		return;
	}
	if (n.attack == RollNote::legato)
	{ // a slur over the note's start, its letter above it
		juce::Path slur;
		const float y = r.getY() - 2.0f;
		slur.startNewSubPath(x - JOIN_REACH, y);
		slur.quadraticTo(x, y - 9.0f, x + reach, y);
		g.strokePath(slur, juce::PathStrokeType(STROKE));
		const juce::String letter = previousFret < 0 ? "t" : (n.fret >= previousFret ? "h" : "p");
		g.setFont(ui::font(LABEL_SIZE, true));
		g.drawText(letter, juce::Rectangle<float>(x - 8.0f, y - 19.0f, 16.0f, 11.0f), juce::Justification::centred, false);
		return;
	}
	// a slide: a slash across the note's start, rising when it goes up the neck
	const bool up = previousFret < 0 || n.fret >= previousFret;
	const float top = r.getY() + 3.0f, bottom = r.getBottom() - 3.0f;
	g.drawLine(x - JOIN_REACH * 0.6f, up ? bottom : top, x + reach * 0.6f, up ? top : bottom, STROKE + 0.5f);
}

void ArticulationMarks::drawOver(juce::Graphics &g, const RollNote &n, juce::Rectangle<float> r)
{
	g.setColour(ON_NOTE);
	double top = 0.0;
	for (const auto &p : n.bend)
		top = std::max(top, p.semitones);
	if (top > 0.0 && r.getWidth() > BEND_WIDTH + 18.0f)
	{ // an arrow rising at the note's right end, its amount before it
		const float x1 = r.getRight() - 5.0f, x0 = x1 - BEND_WIDTH;
		const float y0 = r.getBottom() - 4.0f, y1 = r.getY() + 5.0f;
		juce::Path arrow;
		arrow.startNewSubPath(x0, y0);
		arrow.quadraticTo(x1, y0, x1, y1 + 3.0f);
		g.strokePath(arrow, juce::PathStrokeType(STROKE));
		juce::Path head;
		head.addTriangle(x1 - 3.5f, y1 + 4.0f, x1 + 3.5f, y1 + 4.0f, x1, y1 - 1.0f);
		g.fillPath(head);
		if (r.getWidth() > BEND_WIDTH + 52.0f)
		{
			g.setFont(ui::font(LABEL_SIZE, true));
			g.drawText(bendLabel(top), juce::Rectangle<float>(x0 - 30.0f, r.getY(), 28.0f, r.getHeight() * 0.5f),
					   juce::Justification::centredRight, false);
		}
	}
	if (n.vibrato > 0.0)
	{ // a wave along the bottom, after the fret
		const float x0 = r.getX() + 22.0f, x1 = r.getRight() - (top > 0.0 ? BEND_WIDTH + 8.0f : 4.0f);
		const float y = r.getBottom() - 4.0f, h = WAVE_HEIGHT * (float)std::min(2.0, 0.6 + n.vibrato);
		if (x1 > x0 + WAVE_PERIOD)
		{
			juce::Path wave;
			wave.startNewSubPath(x0, y);
			for (float x = x0; x <= x1; x += 1.0f)
				wave.lineTo(x, y - h * std::sin(juce::MathConstants<float>::twoPi * (x - x0) / WAVE_PERIOD));
			g.strokePath(wave, juce::PathStrokeType(STROKE));
		}
	}
}

juce::String ArticulationMarks::bendLabel(double semitones)
{
	const double tones = semitones / 2.0;
	if (std::abs(tones - 1.0) < 1e-9)
		return "full";
	const int whole = (int)std::floor(tones + 1e-9);
	const bool half = tones - whole > 0.25;
	return (whole > 0 ? juce::String(whole) : juce::String()) + (half ? juce::String::fromUTF8("\xc2\xbd") : juce::String());
}
