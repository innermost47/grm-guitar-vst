// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// Types shared by the interface.
#pragma once

#include <array>
#include <cstddef>
#include <vector>

#include "../constants/core.hpp"
#include "core.hpp"

namespace ui
{
	// One complete preview crosses the audio FIFO in a single slot.
	struct Preview
	{
		std::array<int, grmg::NUM_STRINGS> frets{{-1, -1, -1, -1, -1, -1}};
		double velocity = 0.0, secondsPerString = 0.0;
		bool up = false;
		double pickDepth = 0.0;
		std::array<grmg::models::PreviewAttack, grmg::NUM_STRINGS> attacks{};
		bool tap = false;
	};

	// Every icon of the interface, named after what it draws (not after the button using it), so that one
	// glyph can serve several buttons.
	enum class IconId
	{
		play,
		stop,
		arrowsClockwise,
		exportFile,
		strum,
		arpeggio,
		eraser,
		arrowCounterClockwise,
		arrowClockwise,
		musicNotes,
		filePlus,
		copySimple,
		copy,
		clipboard,
		trash,
		plus,
		minus,
		ghost,
		crosshair,
		speakerSlash,
		headphones,
		caretUp,
		caretDown,
		caretLeft,
		caretRight,
		floppyDisk,
		stepsClone,
		stepsVary,
		stepsGesture,
		loop,
		cornersOut,
		pick,
		tap,
		legato,
		slide,
		bend,
		vibrato,
		harmonic,
		pinchHarmonic,
		tablature,
		tabStrings,
		tabAttack,
		tabBody,
		tabSensor,
		tabAmp,
		tabRoom,
		tabPlayer,
		tabPlayback,
		tabSpeaker,
		count
	};

	inline constexpr std::size_t ICON_COUNT = static_cast<std::size_t>(IconId::count);

	// An icon and the SVG file (in assets/icons, embedded as binary data) it is drawn from.
	struct IconFile
	{
		IconId id;
		const char* file;
	};

	// A tool of the roll's articulation palette: its icon and what it does (its tooltip)
	struct ToolSpec
	{
		IconId icon;
		const char* tooltip;
	};

	// One entry of a tool's menu of amounts: its name, the amount (semitones, or a harmonic's rank) and, for a bend,
	// its shape
	struct AmountChoice
	{
		const char* label;
		double amount;
		int shape = 0;
	};

	// What Ctrl+C took in a lane of steps (StepLane): the values from its first selected step to its last, and which
	// of them were selected (a paste writes only those)
	struct StepClip
	{
		std::vector<double> values;
		std::vector<bool> taken;
		bool empty() const { return values.empty(); }
	};
}
