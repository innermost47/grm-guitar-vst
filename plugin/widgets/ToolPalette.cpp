// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#include "ToolPalette.h"

using grmg::ArticulationTool;

ToolPalette::ToolPalette()
{
	for (int k = 0; k < ArticulationTool::TOOLS; ++k)
	{
		const auto &spec = ui::ARTICULATION_TOOLS[(size_t)k];
		buttons[(size_t)k] = std::make_unique<IconButton>(spec.icon, spec.tooltip);
		buttons[(size_t)k]->onClick = [this, k]
		{ click((Tool)k); };
		addAndMakeVisible(*buttons[(size_t)k]);
	}
	vblank = std::make_unique<juce::VBlankAttachment>(this, [this]
													  { refresh(); });
}

void ToolPalette::refresh()
{
	if (!shown)
		return;
	const auto b = shown();
	for (int k = 0; k < ArticulationTool::TOOLS; ++k)
	{
		const auto tool = (Tool)k;
		const bool enabled = !available || available(tool);
		auto& button = *buttons[(size_t)k];
		if (enabled != button.isEnabled())
		{
			button.setEnabled(enabled);
			button.setTooltip(enabled ? ui::ARTICULATION_TOOLS[(size_t)k].tooltip :
				tool == ArticulationTool::legato ? "Needs a ringing note within reach. Try Tap or Slide." :
				"Select a fretted, sounding note.");
		}
		const bool on = ArticulationTool::on(b, tool);
		if (buttons[(size_t)k]->getToggleState() != on)
			buttons[(size_t)k]->setToggleState(on, juce::dontSendNotification);
	}
}

void ToolPalette::click(Tool t)
{
	if (available && !available(t)) return;
	const bool attack = t == ArticulationTool::tap || t == ArticulationTool::pick || t == ArticulationTool::legato || t == ArticulationTool::slide;
	const bool on = shown && ArticulationTool::on(shown(), t);
	if (attack || !on)
	{
		if (onSet)
			onSet(t, true);
	}
	else
		showAmounts(t);
}

void ToolPalette::showAmounts(Tool t)
{
	const auto b = shown ? shown() : grmg::models::ArticulationBrush{};
	juce::PopupMenu menu;
	std::vector<ui::AmountChoice> items; // item k + 1
	auto add = [&](const ui::AmountChoice &c, bool ticked)
	{
		items.push_back(c);
		menu.addItem((int)items.size(), c.label, true, ticked);
	};
	switch (t)
	{
	case ArticulationTool::bend:
		for (int shape = 0; shape < (int)std::size(ui::BEND_SHAPES); ++shape)
		{
			menu.addSectionHeader(ui::BEND_SHAPES[shape]);
			for (auto c : ui::BEND_AMOUNTS)
			{
				c.shape = shape;
				add(c, b.bend_shape == shape && std::abs(b.bend_semitones - c.amount) < 1e-9);
			}
		}
		break;
	case ArticulationTool::vibrato:
		for (const auto &c : ui::VIBRATO_AMOUNTS)
			add(c, std::abs(b.vibrato_semitones - c.amount) < 1e-9);
		break;
	case ArticulationTool::harmonic:
		for (const auto &c : ui::TOUCHED_HARMONICS)
			add(c, b.touched_n == (int)c.amount);
		break;
	case ArticulationTool::pinch:
		for (const auto &c : ui::PINCHED_HARMONICS)
			add(c, b.pinch_n == (int)c.amount);
		break;
	default:
		return;
	}
	menu.addSeparator();
	const int off = (int)items.size() + 1;
	menu.addItem(off, "Off");
	menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&button(t)),
					   [this, t, items, off](int id)
					   {
						   if (id == off)
						   {
							   if (onSet)
								   onSet(t, false);
						   }
						   else if (id > 0 && onChoose)
							   onChoose(t, items[(size_t)id - 1].amount, items[(size_t)id - 1].shape);
					   });
}

void ToolPalette::resized()
{
	const int n = ArticulationTool::TOOLS;
	const int size = std::max(1, std::min(appTheme.dimensions.iconButton, (getHeight() - (n + 1) * appTheme.spacing.xs) / n));
	const int gap = juce::jlimit(appTheme.spacing.xs, appTheme.spacing.xl, (getHeight() - n * size) / (n + 1));
	int y = gap;
	for (auto &b : buttons)
	{
		b->setBounds((getWidth() - size) / 2, y, size, size);
		y += size + gap;
	}
}

void ToolPalette::paint(juce::Graphics &g)
{
	g.setColour(ui::PANEL);
	g.fillRect(getLocalBounds());
}
