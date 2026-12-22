// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// The interface: on top, the presets, the transport and the guitars' + / -; on the left, the settings of every network
// by tabs over the networks' figures; on the right, the mixer (its guitars scroll, the master stays) and the neck
// (click a string to play it), and under them the guitar roll with its tools and its Feel lanes.
#pragma once

#include <memory>
#include <vector>

#include "CustomLookAndFeel.h"
#include "PluginProcessor.h"
#include "RollView.h"
#include "NeckView.h"
#include "MixerView.h"
#include "MasterStrip.h"
#include "NetworksView.h"
#include "TransportBar.h"
#include "ToolPalette.h"
#include "SideTabs.h"
#include "IconButton.h"
#include "Modal.h"
#include "PresetBar.h"
#include "TablatureFile.h"
#include "UpdateChecker.h"

class ParamPanel;
class StandaloneWindowState;

class GRMGuitarEditor : public juce::AudioProcessorEditor
{
public:
	explicit GRMGuitarEditor(GRMGuitarProcessor&);
	~GRMGuitarEditor() override;
	void paint(juce::Graphics&) override;
	void resized() override;
	void moved() override;
	void mouseEnter(const juce::MouseEvent& e) override;
	bool keyPressed(const juce::KeyPress& key) override;

	void showGestures(int lane);
	void openTablatureFile(const juce::File& file);

	void paintContent(juce::Graphics& g);
	void resizedContent();

	void toggleFullScreen();
	juce::PopupMenu songMenu(bool demosOnly = false);
	void applyContentRootTransform();
	void updateScreenLimits();

	void saveGuitarViewState(int guitarIndex);
	void restoreGuitarViewState(int guitarIndex);

	void savePatternViewState(int guitarIndex, int patternIndex);
	void restorePatternViewState(int guitarIndex, int patternIndex);

	void syncCurrentViewState();

private:
	GRMGuitarProcessor& processor;
	NeckView neck;
	MixerView mixer;
	RollView roll;
	ToolPalette tools; // the roll's articulations, in a column on its left
	TransportBar transport;
	MasterStrip master;
	NetworksView networks;
	juce::Viewport mixerScroll; // the guitars' strips, side by side

	CustomLookAndFeel customLookAndFeel;
	const ui::theme::AppTheme appTheme = ui::theme::AppTheme::fromScale(1.0f);

	juce::SharedResourcePointer<juce::TooltipWindow> tooltipWindow;

	SideTabs tabs;

	std::unique_ptr<juce::VBlankAttachment> vblank;

	using Icon = ui::IconId;
	using Behaviour = IconButton::Behaviour;

	IconButton takeButton{ Icon::arrowsClockwise, "New take: the player network plays the roll again, with new imprecisions" };
	IconButton exportButton{ Icon::exportFile, "Export WAV: render the whole roll with the body and the room to a WAV file" };
	IconButton openTabButton{ Icon::tablature, "Open a tablature (Guitar Pro): its guitars, their tunings and patterns take this session's place" };
	std::unique_ptr<juce::FileChooser> chooser;
	juce::Label status, networkTitle, mixerTitle, fillLabel;
	void layoutRollControls(juce::Rectangle<int> area);

	juce::ComboBox strumBox, arpBox, snapBox, barsBox, fillCount;
	juce::ComboBox keyBox, scaleBox;
	juce::Label keyLabel;
	IconButton fillStrums{ Icon::strum, "Fill strums: the selection (or the bars from the current one) strummed with the chord" };
	IconButton fillArp{ Icon::arpeggio, "Fill arpeggio: the selection (or the bars from the current one) picked string by string with the chord" };
	IconButton clearBar{ Icon::eraser, "Clear bar: remove every note of the current bar" };
	IconButton songButton{ Icon::musicNotes, "Song menu: start a new song, reset all patterns or load a demo" };
	juce::Label startTitle, startHint;
	juce::TextButton browseDemos{ "Browse demo songs" };
	juce::Label strumLabel, arpLabel, nextChord, snapLabel, songLabel, help;

	// the pattern's Feel: its preset (it draws the lanes again), its depth, and what writes its lanes for the player
	juce::ComboBox feelBox;
	juce::Label feelLabel;
	juce::Slider feelDepth;
	std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> feelDepthAttachment;
	IconButton cloneSteps{ Icon::stepsClone, "Clone: the Feel of the selected steps (or of the current bar) over the bars after it" };
	IconButton varySteps{ Icon::stepsVary, "Variation: the selected steps (or the current bar) played another way, the strong beats kept" };
	IconButton grooveSteps{ Icon::stepsGesture, "Generate a performance across the Feel lanes. Click a lane name for its own curves." };
	void feelRange(int& from, int& to) const; // the steps the Feel buttons act on

	juce::ComboBox patternBox, midiModeBox;
	IconButton newPattern{ Icon::filePlus, "New pattern: an empty pattern after this one" };
	IconButton duplicatePattern{ Icon::copySimple, "Duplicate pattern: a copy of this pattern after it" };
	IconButton deletePatternButton{ Icon::trash, "Delete this pattern" };
	IconButton copyPatternButton{ Icon::copy, "Copy this pattern (paste it into any guitar, or another instance)" };
	IconButton pastePatternButton{ Icon::clipboard, "Paste the copied pattern as a new pattern after this one" };

	IconButton addGuitarButton{ Icon::plus, "Add a guitar to this plugin (up to 8), with its own settings, patterns and mixer strip" };
	IconButton removeGuitarButton{ Icon::minus, "Remove the selected guitar (the ones after it move down)" };
	IconButton auditionButton{ Icon::tabSpeaker, "Hear notes and strums when writing in the roll", Behaviour::toggle };
	std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> auditionAttachment;
	IconButton ghostsButton{ Icon::ghost, "Other guitars: show their notes, faint, behind this guitar's roll", Behaviour::toggle };
	std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> ghostsAttachment;
	int shownGuitarVersion = -1;
	int activeGuitarIndex = 0;
	int activePatternIndex = 0;
	void rebuildGuitars();
	PresetBar presets; // the selected guitar's
	juce::Label patternLabel, midiLabel;
	std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> midiModeAttachment;
	int shownPatterns = -1, shownEditing = -1;
	void refreshPatterns();
	juce::Rectangle<int> sidebar() const; // the left column, all the window's height

	// the latest release, asked once per host process; shown in a dialog when it is newer
	juce::SharedResourcePointer<UpdateChecker> updates;
	// the dialog shown (one at a time); one replaced by another from its own button waits for the next frame to go
	std::unique_ptr<Modal> modal, retiredModal;
	void openDialog(std::unique_ptr<Modal> dialog);
	void showUpdate(const grmg::models::Release& release);

	void updateEditor();
	void refreshTools();

	class ContentRoot : public juce::Component
	{
	public:
		explicit ContentRoot(GRMGuitarEditor& owner) : editor(owner) {}

		void paint(juce::Graphics& g) override { editor.paintContent(g); }
		void resized() override { editor.resizedContent(); }

	private:
		GRMGuitarEditor& editor;
	};

	ContentRoot contentRoot{ *this };

	double nominalAspectRatio = 0.0;
	void refreshStandaloneWindow();
	std::unique_ptr<StandaloneWindowState> standaloneWindow;
	juce::Rectangle<int> lastKnownUserArea;

	std::vector<ParamPanel*> tabPanels;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GRMGuitarEditor)
};
