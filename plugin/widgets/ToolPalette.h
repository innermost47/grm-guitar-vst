// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// The roll's articulation palette: a column of tools (pick, legato, slide, bend, vibrato, harmonic, pinched
// harmonic). It shows what `shown` gives (the selected notes' articulation, or what the next note will have) and
// says what is clicked: a tool that is off is switched on, a tool that is on opens its menu of amounts (where it can
// be switched off). It knows nothing of the roll.
#pragma once

#include <array>
#include <functional>
#include <memory>

#include "IconButton.h"
#include "../../core/articulation_tool.hpp"

class ToolPalette : public juce::Component
{
public:
	using Tool = grmg::ArticulationTool::Tool;

	ToolPalette();

	std::function<grmg::models::ArticulationBrush()> shown;
	std::function<bool(Tool)> available;
	std::function<void(Tool, bool)> onSet;					   // a tool switched on or off
	std::function<void(Tool, double amount, int shape)> onChoose; // an amount chosen (the tool on)

	void resized() override;
	void paint(juce::Graphics &) override;

	// a click on a tool, as the mouse gives it (the tests call it)
	void click(Tool t);
	// the tool's button
	IconButton &button(Tool t) { return *buttons[(size_t)t]; }

	void refresh();

private:
	std::array<std::unique_ptr<IconButton>, grmg::ArticulationTool::TOOLS> buttons;
	std::unique_ptr<juce::VBlankAttachment> vblank;
	const ui::theme::AppTheme appTheme = ui::theme::AppTheme::fromScale(1.0f);

	void showAmounts(Tool t);

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ToolPalette)
};
