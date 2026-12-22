// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#include "PluginEditor.h"
#include "StandaloneWindowState.h"
#include "GesturePanel.h"
#include "ParamPanel.h"
#include "NetworksView.h"
#include "MixerView.h"
#include "TensionView.h"

using namespace grmg;
using namespace ui;

GRMGuitarEditor::GRMGuitarEditor(GRMGuitarProcessor& p)
	: AudioProcessorEditor(&p), processor(p), contentRoot(*this), neck(p), mixer(p), roll(p), transport(p, roll), master(p), networks(p)
{
	setWantsKeyboardFocus(true);
	juce::LookAndFeel::setDefaultLookAndFeel(&CustomLookAndFeel::getInstance());

	const int baseWidth = appTheme.dimensions.editorWidth;
	const int baseHeight = appTheme.dimensions.editorHeight;
	nominalAspectRatio = static_cast<double>(baseWidth) / static_cast<double>(baseHeight);

	contentRoot.setBounds(0, 0, baseWidth, baseHeight);
	addAndMakeVisible(contentRoot);

	setResizable(true, true);
	getConstrainer()->setFixedAspectRatio(nominalAspectRatio);

	updateScreenLimits();

	if (processor.wrapperType != juce::AudioProcessor::wrapperType_Standalone && processor.sessionViewState.windowWidth > 0 && processor.sessionViewState.windowHeight > 0)
		setSize(processor.sessionViewState.windowWidth, processor.sessionViewState.windowHeight);
	else
		setSize(baseWidth, baseHeight);

	applyContentRootTransform();

	contentRoot.addAndMakeVisible(neck);
	contentRoot.addAndMakeVisible(tools);
	tools.available = [this](ToolPalette::Tool t) { return roll.canUseTool(t); };
	tools.shown = [this]
		{ return roll.shownArticulation(); };
	tools.onSet = [this](ToolPalette::Tool t, bool on)
		{ roll.setTool(t, on); };
	tools.onChoose = [this](ToolPalette::Tool t, double amount, int shape)
		{ roll.chooseAmount(t, amount, shape); };
	mixerScroll.setViewedComponent(&mixer, false);
	mixerScroll.setScrollBarsShown(false, true);
	for (auto* c : std::initializer_list<juce::Component*>{ &mixerScroll, &master, &transport, &networks, &tabs })
		contentRoot.addAndMakeVisible(c);
	contentRoot.addAndMakeVisible(addGuitarButton);
	addGuitarButton.onClick = [this]
		{ processor.addGuitar(); };
	contentRoot.addAndMakeVisible(removeGuitarButton);
	removeGuitarButton.onClick = [this]
		{ processor.removeGuitar(processor.getSelectedGuitar()); };
	contentRoot.addAndMakeVisible(ghostsButton);
	ghostsAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.params, "ghosts", ghostsButton);
	presets.capture = [this](const std::string& name)
		{ return processor.capturePreset(processor.getSelectedGuitar(), name); };
	presets.apply = [this](const grmg::models::Preset& preset)
		{ processor.applyPreset(processor.getSelectedGuitar(), preset); };
	presets.currentName = [this]
		{ return processor.getPresetName(processor.getSelectedGuitar()); };
	presets.dirtyCheck = [this](const grmg::models::Preset& preset)
		{ return processor.presetDirtyCheck(processor.getSelectedGuitar(), preset); };
	presets.changeName = [this](const juce::String& oldName, const juce::String& newName)
	{
		for (int g = 0; g < processor.getGuitarCount(); ++g)
			if (processor.getPresetName(g) == oldName)
				processor.setPresetName(g, newName);
	};
	presets.showDialog = [this](std::unique_ptr<Modal> dialog)
		{ openDialog(std::move(dialog)); };
	contentRoot.addAndMakeVisible(presets);

	contentRoot.addAndMakeVisible(takeButton);
	takeButton.onClick = [this]
		{ processor.newTake(); };
	contentRoot.addAndMakeVisible(exportButton);
	exportButton.onClick = [this]
		{
			chooser = std::make_unique<juce::FileChooser>("Export the roll", juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("grm_guitar.wav"), "*.wav");
			chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
				[this](const juce::FileChooser& fc)
				{
					const auto f = fc.getResult();
					if (f != juce::File())
						processor.exportSong(f.withFileExtension("wav"));
				});
		};
	contentRoot.addAndMakeVisible(openTabButton);
	openTabButton.onClick = [this]
		{
			chooser = std::make_unique<juce::FileChooser>("Open a tablature", juce::File::getSpecialLocation(juce::File::userMusicDirectory),
				TablatureFile::patterns());
			chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
				[this](const juce::FileChooser& fc)
				{
					const auto f = fc.getResult();
					if (f != juce::File())
						openTablatureFile(f);
				});
		};
	for (auto* title : { &mixerTitle, &networkTitle })
	{
		contentRoot.addAndMakeVisible(title);
		title->setFont(brandFont(appTheme.typography.small));
		title->setColour(juce::Label::textColourId, BRIGHT);
	}
	mixerTitle.setText("MIXER", juce::dontSendNotification);
	networkTitle.setText("NETWORKS", juce::dontSendNotification);
	fillLabel.setText("Fill bars", juce::dontSendNotification);
	nextChord.setTooltip("The next strum or fill uses the last chord clicked or edited");
	nextChord.setJustificationType(juce::Justification::centredRight);
	contentRoot.addAndMakeVisible(auditionButton);
	auditionAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.params, "audition", auditionButton);
	status.setColour(juce::Label::textColourId, TEXT);
	status.setFont(font(12.0f));
	status.setJustificationType(juce::Justification::centredRight);
	contentRoot.addAndMakeVisible(status);

	for (int r = 0; r < 12; ++r)
		keyBox.addItem(grmg::ROOT_LABELS[r], r + 1);
	for (int k = 0; k < (int)grmg::scales().size(); ++k)
		scaleBox.addItem(grmg::scales()[(size_t)k].name, k + 1);
	keyBox.setTooltip("The key of this pattern: harmonizing (right click on notes) follows it");
	scaleBox.setTooltip("The scale of this pattern: harmonizing follows it");

	if (roll.getSong().key == 0 && processor.getPersistentSongKey() != 0)
		roll.edit([this](Song& s)
			{ s.key = processor.getPersistentSongKey(); }, false);
	if (roll.getSong().scale == 0 && processor.getPersistentSongScale() != 0)
		roll.edit([this](Song& s)
			{ s.scale = processor.getPersistentSongScale(); }, false);

	keyBox.setSelectedId(roll.getSong().key + 1, juce::dontSendNotification);
	scaleBox.setSelectedId(roll.getSong().scale + 1, juce::dontSendNotification);

	keyBox.onChange = [this]
		{
			const int k = keyBox.getSelectedId() - 1;
			if (k >= 0)
			{
				processor.setPersistentSongKey(k);
				if (k != roll.getSong().key)
					roll.edit([k](Song& s)
						{ s.key = k; }, false);
				roll.useKeyChord();
				neck.repaint();
				roll.repaint();
			}
		};

	scaleBox.onChange = [this]
		{
			const int k = scaleBox.getSelectedId() - 1;
			if (k >= 0)
			{
				processor.setPersistentSongScale(k);
				if (k != roll.getSong().scale)
					roll.edit([k](Song& s)
						{ s.scale = k; }, false);
				roll.useKeyChord();
				neck.repaint();
				roll.repaint();
			}
		};

	keyLabel.setText("Key", juce::dontSendNotification);

	for (int k = 0; k < NUM_STRUM_PATTERNS; ++k)
		strumBox.addItem(STRUM_PATTERNS[k].name, k + 1);
	strumBox.setSelectedId(processor.persistentStrumPattern.load(), juce::dontSendNotification);
	strumBox.onChange = [this]
		{ processor.persistentStrumPattern.store(strumBox.getSelectedId()); };

	for (int k = 0; k < NUM_ARPEGGIO_PATTERNS; ++k)
		arpBox.addItem(ARPEGGIO_PATTERNS[k].name, k + 1);
	arpBox.setSelectedId(processor.persistentArpPattern.load(), juce::dontSendNotification);
	arpBox.onChange = [this]
		{ processor.persistentArpPattern.store(arpBox.getSelectedId()); };

	const std::pair<const char*, double> snaps[] = { {"1/4", 1.0}, {"1/8", 0.5}, {"1/8 triplet", 1.0 / 3}, {"1/16", 0.25}, {"1/16 triplet", 1.0 / 6}, {"1/32", 0.125} };
	for (int k = 0; k < 6; ++k)
		snapBox.addItem(snaps[k].first, k + 1);
	snapBox.setSelectedId(processor.persistentSnapIndex.load(), juce::dontSendNotification);
	roll.setSnap(snaps[processor.persistentSnapIndex.load() - 1].second);
	snapBox.onChange = [this, snaps]
		{
			const int idx = snapBox.getSelectedId();
			processor.persistentSnapIndex.store(idx);
			roll.setSnap(snaps[idx - 1].second);
		};

	for (int b : {1, 2, 4, 8, 12, 16, 24, 32, 48, 64})
		barsBox.addItem(juce::String(b) + " bars", b);
	barsBox.onChange = [this]
		{
			const int b = barsBox.getSelectedId();
			if (b > 0 && b != roll.getSong().bars)
				roll.edit([b](Song& s)
					{ s.bars = b; s.extend_alternate_pick(); }, false);
		};

	for (int b : {1, 2, 4, 8})
		fillCount.addItem("x " + juce::String(b), b);
	fillCount.setSelectedId(processor.persistentFillCount.load(), juce::dontSendNotification);
	fillCount.onChange = [this]
		{ processor.persistentFillCount.store(fillCount.getSelectedId()); };

	auto fillRange = [this](double& from, double& to)
		{
			if (roll.selectionRange(from, to))
				return;
			const auto& s = roll.getSong();
			const int bar = roll.currentBar, count = std::max(1, fillCount.getSelectedId());
			from = bar * s.beats_per_bar;
			to = std::min(grmg::Song::MAX_BARS, bar + count) * s.beats_per_bar;
		};
	fillStrums.onClick = [this, fillRange]
		{
			double from, to;
			fillRange(from, to);
			const int pattern = strumBox.getSelectedId() - 1;
			const auto c = roll.currentChord();
			roll.edit([=](Song& s)
				{ s.fill_strums_range(from, to, pattern, c.frets, c.name, 2.0); });
		};
	fillArp.onClick = [this, fillRange]
		{
			double from, to;
			fillRange(from, to);
			const int pattern = arpBox.getSelectedId() - 1;
			const auto c = roll.currentChord();
			roll.edit([=](Song& s)
				{ s.fill_arpeggio_range(from, to, pattern, c.frets, 2.0); });
		};
	clearBar.onClick = [this]
		{
			const int bar = roll.currentBar;
			roll.edit([=](Song& s)
				{
					const double from = bar * s.beats_per_bar;
					FeelGenerator::erase_events(s, [&](const auto& event)
						{ return event.start >= from - 1e-9 && event.start < from + s.beats_per_bar - 1e-9; });
				});
		};
	songButton.onClick = [this]
	{
		songMenu().showMenuAsync(juce::PopupMenu::Options().withTargetComponent(songButton));
	};
	browseDemos.onClick = [this]
	{
		songMenu(true).showMenuAsync(juce::PopupMenu::Options().withTargetComponent(browseDemos));
	};
	startTitle.setText("START A SONG", juce::dontSendNotification);
	startTitle.setFont(brandFont(appTheme.typography.small));
	startTitle.setColour(juce::Label::textColourId, BRIGHT);
	startHint.setText("Click a string in the grid to add a note.\nUse the mouse wheel to change its fret.", juce::dontSendNotification);
	startHint.setFont(font(appTheme.typography.small));
	startHint.setColour(juce::Label::textColourId, TEXT);
	for (auto* label : { &startTitle, &startHint })
	{
		label->setJustificationType(juce::Justification::centred);
		contentRoot.addChildComponent(label);
	}
	contentRoot.addChildComponent(browseDemos);
	strumLabel.setText("Strum", juce::dontSendNotification);
	arpLabel.setText("Arpeggio", juce::dontSendNotification);
	snapLabel.setText("Snap", juce::dontSendNotification);
	songLabel.setText("Length", juce::dontSendNotification);
	for (auto* c : std::initializer_list<juce::Component*>{ &keyBox, &scaleBox, &keyLabel, &strumBox, &arpBox, &snapBox, &barsBox, &fillCount,
															&fillStrums, &fillArp, &clearBar, &fillLabel,
															&songButton, &strumLabel, &arpLabel, &snapLabel, &songLabel, &help })
		contentRoot.addAndMakeVisible(c);
	for (auto* l : { &strumLabel, &arpLabel, &snapLabel, &songLabel, &help })
	{
		l->setColour(juce::Label::textColourId, TEXT);
		l->setFont(font(12.0f));
	}
	help.setText("Click: new note / select.  Ctrl+click: add to selection.  Ctrl/Shift+drag: rectangle.  Ctrl+drag a note: "
		"copy.  Ctrl+A/C/X/V/D: all, copy, cut, paste, duplicate.  Arrows: move (Shift: bar, Shift+up/down: string).  "
		"Wheel or digits: fret.  +/-: transpose.  P: palm.  X: dead note.  Alt+click: hand stop.  Drag a note's top or bottom "
		"edge: more strings.  Del: delete.  Ctrl+wheel: zoom.  Space: play.",
		juce::dontSendNotification);
	help.setFont(font(11.0f));

	feelLabel.setText("Feel", juce::dontSendNotification);
	for (int k = 0; k < NUM_FEEL_PRESETS; ++k)
		feelBox.addItem(FEEL_PRESET_NAMES[k], k + 1);
	feelBox.setTooltip("The Feel of this pattern: its Force lane drawn again from this preset and its meter; the Timing "
		"and Palm lanes stay as written (undo brings the Force back)");
	feelBox.onChange = [this]
		{
			const int preset = feelBox.getSelectedId() - 1;
			if (preset >= 0 && preset != roll.getSong().feel_preset)
				roll.edit([preset](Song& s)
					{ FeelGenerator::apply_preset(s, preset); }, false);
		};
	feelDepth.setSliderStyle(juce::Slider::LinearHorizontal);
	feelDepth.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
	feelDepth.setTooltip("How much the Feel weighs (the accents and the timing of its lanes)");
	cloneSteps.onClick = [this]
		{
			int from, to;
			feelRange(from, to);
			roll.edit([=](Song& s)
				{
					const int stride = FeelGenerator::refine(s, roll.gridRate());
					FeelGenerator::clone(s, from * stride, (to - from) * stride);
				}, false);
		};
	varySteps.onClick = [this]
		{
			int from, to;
			feelRange(from, to);
			const int rate = roll.gridRate();
			roll.edit([=](Song& s)
				{
					const int stride = FeelGenerator::refine(s, rate);
					FeelGenerator::vary(s, from * stride, (to - from) * stride, from + 1);
				}, false);
		};
	grooveSteps.onClick = [this] { showGestures(-1); };
	roll.onGenerate = [this](int lane) { showGestures(lane); };
	for (auto* c : std::initializer_list<juce::Component*>{ &feelLabel, &feelBox, &feelDepth, &cloneSteps, &varySteps, &grooveSteps })
		contentRoot.addAndMakeVisible(c);
	feelLabel.setColour(juce::Label::textColourId, TEXT);
	feelLabel.setFont(font(12.0f));

	patternLabel.setText("Pattern", juce::dontSendNotification);
	midiLabel.setText("MIDI keys", juce::dontSendNotification);
	patternBox.onChange = [this]
		{
			const int k = patternBox.getSelectedId() - 1;
			if (k >= 0 && k != activePatternIndex)
			{
				savePatternViewState(activeGuitarIndex, activePatternIndex);
				activePatternIndex = k;
				processor.selectPattern(k);
				restorePatternViewState(activeGuitarIndex, k);
				refreshTools();
			}
		};
	newPattern.onClick = [this]
		{
			savePatternViewState(activeGuitarIndex, activePatternIndex);
			processor.addPattern(false);
			activePatternIndex = processor.getEditingPattern();
			restorePatternViewState(activeGuitarIndex, activePatternIndex);
			refreshPatterns();
			refreshTools();
		};

	duplicatePattern.onClick = [this]
		{
			savePatternViewState(activeGuitarIndex, activePatternIndex);
			processor.addPattern(true);
			activePatternIndex = processor.getEditingPattern();
			restorePatternViewState(activeGuitarIndex, activePatternIndex);
			refreshPatterns();
			refreshTools();
		};

	deletePatternButton.onClick = [this]
		{
			savePatternViewState(activeGuitarIndex, activePatternIndex);
			processor.deletePattern();
			activePatternIndex = processor.getEditingPattern();
			restorePatternViewState(activeGuitarIndex, activePatternIndex);
			refreshPatterns();
			refreshTools();
		};
	copyPatternButton.onClick = [this]
		{ processor.copyPattern(); };
	pastePatternButton.onClick = [this]
		{ processor.pastePattern(); };
	midiModeBox.addItemList({ "Play notes", "Play patterns" }, 1);
	midiModeBox.setTooltip("Play notes: a key plays a note on the guitar. Play patterns: a key plays a whole pattern "
		"(C1 pattern 1, C#1 pattern 2...), looped while the key is held");
	midiModeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.params, "midi_mode", midiModeBox);
	for (auto* c : std::initializer_list<juce::Component*>{ &patternLabel, &patternBox, &newPattern, &duplicatePattern,
															&deletePatternButton, &copyPatternButton, &pastePatternButton, &midiLabel, &midiModeBox, &nextChord })
		contentRoot.addAndMakeVisible(c);
	for (auto* l : { &patternLabel, &midiLabel, &nextChord, &fillLabel, &keyLabel })
	{
		l->setColour(juce::Label::textColourId, TEXT);
		l->setFont(font(12.0f));
	}

	roll.onChanged = [this]
		{ refreshTools(); };
	contentRoot.addAndMakeVisible(roll);

	rebuildGuitars();

	activeGuitarIndex = processor.getSelectedGuitar();
	activePatternIndex = processor.getEditingPattern();

	restoreGuitarViewState(activeGuitarIndex);
	restorePatternViewState(activeGuitarIndex, activePatternIndex);

	refreshPatterns();
	refreshTools();

	vblank = std::make_unique<juce::VBlankAttachment>(this, [this]
		{ updateEditor(); });
}

GRMGuitarEditor::~GRMGuitarEditor()
{
	if (modal)
		modal->dismiss();
	syncCurrentViewState();
	setLookAndFeel(nullptr);
}

void GRMGuitarEditor::moved()
{
	if (processor.wrapperType != juce::AudioProcessor::wrapperType_Standalone)
		updateScreenLimits();
}

void GRMGuitarEditor::mouseEnter(const juce::MouseEvent&)
{
	if (processor.wrapperType != juce::AudioProcessor::wrapperType_Standalone)
		updateScreenLimits();
}

void GRMGuitarEditor::updateScreenLimits()
{
	const auto& displays = juce::Desktop::getInstance().getDisplays();
	const auto* display = displays.getDisplayForPoint(getScreenBounds().getCentre());
	if (display == nullptr)
		display = displays.getPrimaryDisplay();

	if (display != nullptr)
	{
		lastKnownUserArea = display->userArea;
		auto usable = display->userArea;

		if (auto* window = findParentComponentOfClass<juce::DocumentWindow>())
		{
			const auto border = window->getContentComponentBorder();
			usable.removeFromTop(border.getTop());
			usable.removeFromBottom(border.getBottom());
			usable.removeFromLeft(border.getLeft());
			usable.removeFromRight(border.getRight());
		}

		const double ratio = nominalAspectRatio > 0.0
			? nominalAspectRatio
			: static_cast<double>(appTheme.dimensions.editorWidth) / static_cast<double>(appTheme.dimensions.editorHeight);

		const int minW = appTheme.dimensions.editorMinWidth;
		const int minH = juce::roundToInt(static_cast<double>(minW) / ratio);

		int maxW = usable.getWidth();
		int maxH = juce::roundToInt(static_cast<double>(maxW) / ratio);

		if (maxH > usable.getHeight())
		{
			maxH = usable.getHeight();
			maxW = juce::roundToInt(static_cast<double>(maxH) * ratio);
		}

		setResizeLimits(minW, minH, maxW, maxH);
	}
}

void GRMGuitarEditor::updateEditor()
{
	retiredModal.reset();
	if (modal != nullptr && modal->isDismissed())
		modal.reset();
	if (modal == nullptr)
		if (const auto release = updates->take())
			showUpdate(*release);
	const auto message = processor.getStatus();
	const bool solved = message == "Networks solved";
	status.setText(solved ? "Solved" : message, juce::dontSendNotification);
	status.setTooltip(message);
	status.setColour(juce::Label::textColourId, solved ? VU_GREEN : TEXT);
	const auto next = roll.currentChord();
	nextChord.setText("Next  " + (next.name.empty() ? juce::String("Custom") : juce::String(next.name)), juce::dontSendNotification);

	const int currentSelectedGuitar = processor.getSelectedGuitar();
	const int currentPattern = processor.getEditingPattern();

	if (currentSelectedGuitar != activeGuitarIndex)
	{
		saveGuitarViewState(activeGuitarIndex);
		savePatternViewState(activeGuitarIndex, activePatternIndex);

		activeGuitarIndex = currentSelectedGuitar;
		activePatternIndex = currentPattern;

		rebuildGuitars();
		restoreGuitarViewState(currentSelectedGuitar);
		restorePatternViewState(currentSelectedGuitar, currentPattern);
	}
	else if (currentPattern != activePatternIndex)
	{
		savePatternViewState(activeGuitarIndex, activePatternIndex);

		activePatternIndex = currentPattern;

		restorePatternViewState(activeGuitarIndex, currentPattern);
		refreshPatterns();
		refreshTools();
	}
	else if (processor.getGuitarVersion() != shownGuitarVersion)
	{
		rebuildGuitars();
	}

	refreshPatterns();
	presets.follow(processor.getSelectedGuitar());
	pastePatternButton.setEnabled(processor.hasCopiedPattern() || juce::SystemClipboard::getTextFromClipboard().startsWith("grm-guitar-roll"));
	exportButton.setEnabled(!processor.isExporting());

	if (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
		refreshStandaloneWindow();
	else
	{
		const auto& displays = juce::Desktop::getInstance().getDisplays();
		const auto* display = displays.getDisplayForPoint(getScreenBounds().getCentre());
		if (display == nullptr)
			display = displays.getPrimaryDisplay();

		if (display != nullptr && display->userArea != lastKnownUserArea)
		{
			updateScreenLimits();
		}
	}
}

juce::PopupMenu GRMGuitarEditor::songMenu(bool demosOnly)
{
	juce::PopupMenu menu;
	using Action = void (GRMGuitarProcessor::*)();
	auto add = [&menu, safe = juce::Component::SafePointer<GRMGuitarEditor>(this)](
		juce::String title, juce::String message, juce::String confirm, Action action)
	{
		menu.addItem(title, [safe, title, message, confirm, action]
		{
			if (!safe)
				return;
			auto dialog = std::make_unique<Modal>(title);
			dialog->setMessage(message + " Undo restores the previous song.");
			dialog->addButton("Cancel");
			dialog->addButton(confirm, [safe, action]
			{
				if (!safe)
					return;
				auto& editor = *safe;
				editor.roll.flushFeelClicks();
				(editor.processor.*action)();
				for (auto& guitar : editor.processor.sessionViewState.guitarViews)
					guitar.second.patternViews.clear();
				editor.activeGuitarIndex = editor.processor.getSelectedGuitar();
				editor.activePatternIndex = editor.processor.getEditingPattern();
				editor.restorePatternViewState(editor.activeGuitarIndex, editor.activePatternIndex);
				editor.refreshPatterns();
				editor.refreshTools();
			});
			safe->openDialog(std::move(dialog));
		});
	};
	if (!demosOnly)
	{
		menu.addSectionHeader("Song");
		add("New Song", "Replace all guitars, sounds and patterns with one default guitar and four empty bars in 4/4?",
			"New Song", &GRMGuitarProcessor::newSong);
		juce::String resetMessage = "Clear all patterns, Feel and arrangements? Each guitar gets four empty bars in 4/4";
		if (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
			resetMessage += " at " + juce::String(NEW_SONG_TEMPO) + " BPM";
		add("Reset All Patterns", resetMessage + ". Sounds and mix stay.",
			"Reset", &GRMGuitarProcessor::resetAllPatterns);
		menu.addSeparator();
	}
	menu.addSectionHeader("Demo songs");
	add("Patio de luz  /  Flamenco", "Replace the current guitars, patterns and tempo with a nylon-string duet in a church?",
		"Load demo", &GRMGuitarProcessor::loadIntro);
	return menu;
}

void GRMGuitarEditor::refreshStandaloneWindow()
{
	// JUCE positions the outer window after creating the editor. Restore on
	// the first frame with an attached window, after that initial placement.
	if (standaloneWindow)
		standaloneWindow->refresh();
	else if (auto* window = findParentComponentOfClass<juce::DocumentWindow>())
		if (auto* limits = getConstrainer())
			standaloneWindow = std::make_unique<StandaloneWindowState>(*window, *limits,
				nominalAspectRatio, appTheme.dimensions.editorMinWidth);
}

void GRMGuitarEditor::toggleFullScreen()
{
	if (processor.wrapperType != juce::AudioProcessor::wrapperType_Standalone)
		return;
	refreshStandaloneWindow();
	if (standaloneWindow)
		standaloneWindow->toggle();
}

void GRMGuitarEditor::applyContentRootTransform()
{
	if (appTheme.dimensions.editorWidth <= 0 || appTheme.dimensions.editorHeight <= 0)
		return;

	const float scaleX = static_cast<float>(getWidth()) / static_cast<float>(appTheme.dimensions.editorWidth);
	const float scaleY = static_cast<float>(getHeight()) / static_cast<float>(appTheme.dimensions.editorHeight);

	contentRoot.setBounds(0, 0, appTheme.dimensions.editorWidth, appTheme.dimensions.editorHeight);
	contentRoot.setTransform(juce::AffineTransform::scale(scaleX, scaleY));
}

bool GRMGuitarEditor::keyPressed(const juce::KeyPress& key)
{
	if (key == juce::KeyPress::spaceKey && !key.getModifiers().isAnyModifierKeyDown() && modal == nullptr)
		return transport.togglePlay();
	bool redo = false;
	if (!EditHistory::isHistoryKey(key, redo))
		return false;
	redo ? roll.redo() : roll.undo();
	return true;
}

void GRMGuitarEditor::feelRange(int& from, int& to) const
{
	if (roll.feelSelection(from, to))
		return;
	const int perBar = roll.getSong().beats_per_bar * roll.gridRate();
	from = roll.currentBar * perBar;
	to = from + perBar;
}

void GRMGuitarEditor::refreshTools()
{
	const bool welcome = processor.getGuitarCount() == 1 && processor.getPatternCount() == 1 &&
		roll.getSong().notes.empty() && roll.getSong().strums.empty();
	startTitle.setVisible(welcome);
	startHint.setVisible(welcome);
	browseDemos.setVisible(welcome);
	feelBox.setSelectedId(roll.getSong().feel_preset + 1, juce::dontSendNotification);
	keyBox.setSelectedId(roll.getSong().key + 1, juce::dontSendNotification);
	scaleBox.setSelectedId(roll.getSong().scale + 1, juce::dontSendNotification);
	const int bars = roll.getSong().bars;
	if (barsBox.indexOfItemId(bars) < 0)
		barsBox.addItem(juce::String(bars) + " bars", bars);
	barsBox.setSelectedId(bars, juce::dontSendNotification);
}

void GRMGuitarEditor::rebuildGuitars()
{
	using namespace ui;
	shownGuitarVersion = processor.getGuitarVersion();
	const int count = processor.getGuitarCount();
	feelDepthAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.params, processor.paramId("feel_depth"), feelDepth);
	addGuitarButton.setEnabled(count < GRMGuitarProcessor::MAX_GUITARS);
	removeGuitarButton.setEnabled(count > 1);
	presets.refresh();

	int targetTab = 0;
	const int currentGuitar = processor.getSelectedGuitar();
	const auto it = processor.sessionViewState.guitarViews.find(currentGuitar);
	if (it != processor.sessionViewState.guitarViews.end())
		targetTab = it->second.sidebarTab;
	else
		targetTab = juce::jmax(0, tabs.getCurrentTabIndex());

	tabs.clearTabs();
	tabPanels.clear();

	auto withTunables = [](std::vector<juce::String> ids, const auto& tunables)
		{
			for (const auto& t : tunables)
				ids.push_back(t.id);
			return ids;
		};
	auto addTab = [&](Icon icon, const char* name, std::vector<juce::String> ids, bool ownGuitar = true,
		std::function<void(ParamPanel&)> setup = nullptr)
		{
			std::vector<juce::String> full;
			for (const auto& id : ids)
				full.push_back(ownGuitar ? processor.paramId(id) : id);
			auto panel = std::make_unique<ParamPanel>(processor.params, full);
			if (setup)
				setup(*panel);

			tabPanels.push_back(panel.get());
			tabs.addTab(icon, name, std::move(panel));
		};

	std::vector<juce::String> strings = { "tuning" };
	for (int i = NUM_STRINGS - 1; i >= 0; --i)
		strings.push_back(OPEN_NOTE_PARAMS[i]);
	for (const char* id : { "string_set", "scale_mm", "string_age", "brightness", "core", "stiff" })
		strings.push_back(id);
	addTab(Icon::tabStrings, "Strings", strings, true,
		[this](ParamPanel& panel)
		{
			for (const char* id : OPEN_NOTE_PARAMS)
				panel.showOnlyWhen(processor.paramId(id), processor.paramId("tuning"), { CUSTOM_TUNING });
			std::vector<int> steelCores = { STRING_SET_AUTOMATIC };
			for (int k = 0; k < NUM_STRING_SETS; ++k)
				if (STRING_MATERIALS[STRING_SETS[k].wound_material].core_ratio <= 0.0)
					steelCores.push_back(k + 1);
			panel.showOnlyWhen(processor.paramId("core"), processor.paramId("string_set"), steelCores);
			panel.setFooter(std::make_unique<TensionView>(processor), appTheme.dimensions.tensionViewHeight);
		});
	addTab(Icon::tabAttack, "Attack & palm", withTunables({ "attack", "pluck", "force", "pick", "palm_mm", "palm_intensity", "live_palm", "bend_range", "legato_velocity" }, VOICE_TUNABLES));
	addTab(Icon::tabBody, "Body", { "hollow", "wood", "density_pct", "body_size", "top_mm", "braces_g", "body_q", "coupling", "body_amount", "sympathy" });
	addTab(Icon::tabSensor, "Sensor",
		withTunables({ "sensor", "pickup_mm", "pickup_height_mm", "pickup_type", "cable_pf",
					  "pickup_bridge_on", "pickup_middle_on", "pickup_neck_on",
					  "pickup_bridge_split",
					  "pickup_bridge_type", "pickup_middle_type", "pickup_neck_type" },
			KNOB_TUNABLES),
		true,
		[this](ParamPanel& panel)
		{
			for (const auto& t : KNOB_TUNABLES)
				panel.showOnlyWhen(processor.paramId(t.id), processor.paramId("sensor"), { 1, 3 });
			panel.showOnlyWhen(processor.paramId("pickup_mm"), processor.paramId("sensor"), { 1 });
			panel.showOnlyWhen(processor.paramId("pickup_type"), processor.paramId("sensor"), { 1 });
			panel.showOnlyWhen(processor.paramId("pickup_height_mm"), processor.paramId("sensor"), { 1, 3 });
			panel.showOnlyWhen(processor.paramId("cable_pf"), processor.paramId("sensor"), { 1, 3 });
			panel.showOnlyWhen(processor.paramId("pickup_bridge_on"), processor.paramId("sensor"), { 3 });
			panel.showOnlyWhen(processor.paramId("pickup_middle_on"), processor.paramId("sensor"), { 3 });
			panel.showOnlyWhen(processor.paramId("pickup_neck_on"), processor.paramId("sensor"), { 3 });
			panel.showOnlyWhen(processor.paramId("pickup_bridge_split"), processor.paramId("sensor"), { 3 });
			panel.showOnlyWhen(processor.paramId("pickup_bridge_type"), processor.paramId("sensor"), { 3 });
			panel.showOnlyWhen(processor.paramId("pickup_middle_type"), processor.paramId("sensor"), { 3 });
			panel.showOnlyWhen(processor.paramId("pickup_neck_type"), processor.paramId("sensor"), { 3 });
		});

	auto amp = withTunables({ "amp_on" }, AMP_TUNABLES);
	for (const auto& channel : AMP_CHANNELS)
	{
		amp.push_back(channel.voicing);
		for (const auto& t : AMP_CHANNEL_TUNABLES)
			amp.push_back(juce::String(amp_channel_id(channel, t.id)));
	}
	amp.push_back("amp_od_on");
	amp = withTunables(amp, OVERDRIVE_TUNABLES);
	amp.push_back("amp_cab");
	amp = withTunables(amp, CABINET_TUNABLES);
	for (const char* id : { "feedback_amount", "feedback_distance", "feedback_target" })
		amp.push_back(id);
	addTab(Icon::tabAmp, "Amp & Feedback", amp, true,
		[this, amp](ParamPanel& panel)
		{
			for (const auto& id : amp)
				panel.showOnlyWhen(processor.paramId(id), processor.paramId("sensor"), { 1, 3 });
		});
	addTab(Icon::tabRoom, "Room & output", { "room_on", "room_size", "room_material", "room_distance", "punch" });
	addTab(Icon::tabPlayer, "Player", withTunables({ "human", "human_amount", "swing_cm", "feel_depth", "imperfection", "palm_coupling", "finger_noises", "finger_force" }, HAND_TUNABLES));
	addTab(Icon::tabPlayback, "Playback", { "follow_host", "loop", "tempo", "midi_strings", "midi_route", "audition" }, false);

	tabs.setCurrentTabIndex(juce::jlimit(0, tabs.getNumTabs() - 1, targetTab));

	if (it != processor.sessionViewState.guitarViews.end())
	{
		for (size_t t = 0; t < tabPanels.size(); ++t)
		{
			if (tabPanels[t] != nullptr)
			{
				auto scrollIt = it->second.tabScrolls.find((int)t);
				if (scrollIt != it->second.tabScrolls.end())
					tabPanels[t]->setScrollY(scrollIt->second);
			}
		}
	}

	contentRoot.resized();
}

void GRMGuitarEditor::syncCurrentViewState()
{
	if (processor.wrapperType != juce::AudioProcessor::wrapperType_Standalone)
	{
		processor.sessionViewState.windowWidth = getWidth();
		processor.sessionViewState.windowHeight = getHeight();
	}
	processor.sessionViewState.selectedGuitar = processor.getSelectedGuitar();
	saveGuitarViewState(processor.getSelectedGuitar());
	savePatternViewState(processor.getSelectedGuitar(), processor.getEditingPattern());
}

void GRMGuitarEditor::saveGuitarViewState(int guitarIndex)
{
	if (guitarIndex < 0 || guitarIndex >= GRMGuitarProcessor::MAX_GUITARS)
		return;

	auto& gView = processor.sessionViewState.guitarViews[guitarIndex];

	if (tabs.getNumTabs() > 0)
		gView.sidebarTab = tabs.getCurrentTabIndex();

	for (size_t t = 0; t < tabPanels.size(); ++t)
	{
		if (tabPanels[t] != nullptr)
			gView.tabScrolls[static_cast<int>(t)] = tabPanels[t]->getScrollY();
	}
}

void GRMGuitarEditor::restoreGuitarViewState(int guitarIndex)
{
	if (guitarIndex < 0 || guitarIndex >= GRMGuitarProcessor::MAX_GUITARS)
		return;

	activeGuitarIndex = guitarIndex;

	const auto it = processor.sessionViewState.guitarViews.find(guitarIndex);
	if (it == processor.sessionViewState.guitarViews.end())
	{
		if (tabs.getNumTabs() > 0)
			tabs.setCurrentTabIndex(0);
		return;
	}

	const auto& gView = it->second;

	if (tabs.getNumTabs() > 0)
		tabs.setCurrentTabIndex(juce::jlimit(0, tabs.getNumTabs() - 1, gView.sidebarTab));

	for (size_t t = 0; t < tabPanels.size(); ++t)
	{
		if (tabPanels[t] != nullptr)
		{
			auto scrollIt = gView.tabScrolls.find(static_cast<int>(t));
			if (scrollIt != gView.tabScrolls.end())
				tabPanels[t]->setScrollY(scrollIt->second);
		}
	}
}

void GRMGuitarEditor::savePatternViewState(int guitarIndex, int patternIndex)
{
	if (guitarIndex < 0 || guitarIndex >= GRMGuitarProcessor::MAX_GUITARS || patternIndex < 0)
		return;

	auto& gView = processor.sessionViewState.guitarViews[guitarIndex];
	auto& pView = gView.patternViews[patternIndex];

	pView.rollViewBeat = roll.getViewBeat();
	pView.rollPpb = roll.getPixelsPerBeat();
	pView.rollBar = roll.currentBar;
}

void GRMGuitarEditor::restorePatternViewState(int guitarIndex, int patternIndex)
{
	if (guitarIndex < 0 || guitarIndex >= GRMGuitarProcessor::MAX_GUITARS || patternIndex < 0)
		return;

	activePatternIndex = patternIndex;

	roll.reload();

	const auto gIt = processor.sessionViewState.guitarViews.find(guitarIndex);
	if (gIt == processor.sessionViewState.guitarViews.end())
	{
		roll.setViewBeat(0.0);
		roll.currentBar = 0;
		roll.repaint();
		return;
	}

	const auto pIt = gIt->second.patternViews.find(patternIndex);
	if (pIt == gIt->second.patternViews.end())
	{
		roll.setViewBeat(0.0);
		roll.currentBar = 0;
		roll.repaint();
		return;
	}

	const auto& pView = pIt->second;

	if (pView.rollPpb > 1.0)
		roll.setPixelsPerBeat(pView.rollPpb);

	roll.setViewBeat(pView.rollViewBeat);
	roll.currentBar = pView.rollBar;
	roll.repaint();
}

void GRMGuitarEditor::refreshPatterns()
{
	const int count = processor.getPatternCount(), k = processor.getEditingPattern();
	if (count != shownPatterns)
	{
		patternBox.clear(juce::dontSendNotification);
		for (int i = 0; i < count; ++i)
			patternBox.addItem(juce::String(i + 1) + "   (key " + GRMGuitarProcessor::patternKeyName(i) + ")", i + 1);
		shownPatterns = count;
		shownEditing = -1;
	}
	if (k != shownEditing)
	{
		patternBox.setSelectedId(k + 1, juce::dontSendNotification);
		shownEditing = k;
	}
	deletePatternButton.setEnabled(count > 1);
	newPattern.setEnabled(count < GRMGuitarProcessor::MAX_PATTERNS);
	duplicatePattern.setEnabled(count < GRMGuitarProcessor::MAX_PATTERNS);

}

void GRMGuitarEditor::showGestures(int lane)
{
	roll.flushFeelClicks();
	auto dialog = std::make_unique<Modal>(lane < 0 ? "Feel  /  Performance" :
		juce::String("Feel  /  ") + GESTURE_LANES[lane]);
	auto panel = std::make_unique<GesturePanel>(processor, roll, lane);
	auto* body = panel.get();
	dialog->setBody(std::move(panel), appTheme.dimensions.gestureHeight);
	dialog->addButton("Cancel");
	auto& apply = dialog->addButton("Apply", [body] { body->apply(); });
	body->validity = [&apply](bool valid) { apply.setEnabled(valid); };
	dialog->onDismiss = [body] { body->stop(); };
	openDialog(std::move(dialog));
}

void GRMGuitarEditor::showUpdate(const grmg::models::Release& release)
{
	const juce::String version(release.version);
	auto dialog = std::make_unique<Modal>("A new GRM Guitar is out");
	dialog->setMessage("GRM Guitar " + version + " is available (this one is " + juce::String(UpdateChecker::currentVersion()) +
		"). Its release page tells what is new and has the downloads for every system.");
	dialog->addLink("Get GRM Guitar " + version, juce::URL(release.url));
	auto& again = dialog->addCheckbox("Don't ask me again for this version");
	dialog->addButton("Close");
	dialog->onDismiss = [this, &again, version]
		{
			if (again.getToggleState())
				updates->skip(version.toStdString());
		};
	openDialog(std::move(dialog));
}

void GRMGuitarEditor::openTablatureFile(const juce::File& file)
{
	const auto opened = TablatureFile::open(file);
	auto dialog = std::make_unique<Modal>(opened.name);
	dialog->setMessage(TablatureFile::summary(opened));
	if (opened.error.isEmpty() && !opened.guitars.empty())
	{
		auto guitars = std::make_shared<std::vector<grmg::models::TabGuitar>>(opened.guitars);
		dialog->addButton("Open", [this, guitars]
			{ processor.openTablature(*guitars); });
		dialog->addButton("Cancel");
	}
	else
		dialog->addButton("Close");
	openDialog(std::move(dialog));
}

void GRMGuitarEditor::openDialog(std::unique_ptr<Modal> dialog)
{
	retiredModal = std::move(modal);
	if (retiredModal != nullptr)
		retiredModal->dismiss();
	modal = std::move(dialog);
	modal->show(contentRoot);
}

juce::Rectangle<int> GRMGuitarEditor::sidebar() const
{
	return contentRoot.getLocalBounds().removeFromLeft(contentRoot.getWidth() * appTheme.dimensions.sidebarPercent / 100);
}

void GRMGuitarEditor::paint(juce::Graphics& g)
{
	using namespace ui;
	g.fillAll(BG);
}

void GRMGuitarEditor::paintContent(juce::Graphics& g)
{
	using namespace ui;
	g.fillAll(BG);
	const auto side = sidebar();
	g.setColour(PANEL);
	g.fillRect(side);
	g.setColour(GRID);
	g.drawVerticalLine(side.getRight() - 1, 0.0f, (float)appTheme.dimensions.editorHeight);
	const auto title = contentRoot.getLocalBounds().removeFromTop(appTheme.dimensions.topLineHeight).removeFromRight(appTheme.dimensions.titleWidth).reduced(appTheme.spacing.lg, 0);
	g.setColour(BRIGHT);
	g.setFont(brandFont(appTheme.typography.xl));
	g.drawText("GRM GUITAR", title.withTrimmedBottom(appTheme.dimensions.topLineHeight / 2 - 4), juce::Justification::bottomRight);
	g.setColour(TEXT);
	g.setFont(font(11.0f));
	g.drawText("from string to amp and room: all solved by GRM", title.withTrimmedTop(appTheme.dimensions.topLineHeight / 2 + 2), juce::Justification::topRight);
}

void GRMGuitarEditor::resized()
{
	applyContentRootTransform();
}

void GRMGuitarEditor::resizedContent()
{
	if (modal != nullptr)
		modal->setBounds(contentRoot.getLocalBounds());

	const int iconSize = appTheme.dimensions.iconButton;
	const int iconGap = appTheme.spacing.md;
	auto placeIcon = [iconSize](juce::Component& button, juce::Rectangle<int> slot)
		{ button.setBounds(slot.withSizeKeepingCentre(iconSize, iconSize)); };

	const auto fullSide = sidebar().withTrimmedRight(1);
	auto side = fullSide.reduced(appTheme.spacing.lg, appTheme.spacing.base);
	{
		auto line = side.removeFromTop(appTheme.dimensions.topLineHeight - 2 * appTheme.spacing.base);
		placeIcon(takeButton, line.removeFromLeft(iconSize));
		line.removeFromLeft(iconGap);
		placeIcon(exportButton, line.removeFromLeft(iconSize));
		line.removeFromLeft(iconGap);
		placeIcon(openTabButton, line.removeFromLeft(iconSize));
		line.removeFromLeft(appTheme.spacing.xl);
		presets.setBounds(line.withSizeKeepingCentre(line.getWidth(), iconSize));
	}
	side.removeFromTop(appTheme.spacing.base);
	const auto netSlot = side.removeFromBottom(appTheme.dimensions.networksHeight);
	auto heading = netSlot;
	auto header = heading.removeFromTop(iconSize);
	networkTitle.setBounds(header.removeFromLeft(appTheme.dimensions.mixerStripWidth));
	status.setBounds(header);
	networks.setBounds(fullSide.getX(), heading.getY(), fullSide.getWidth(), heading.getHeight());
	side.removeFromBottom(appTheme.spacing.base);
	tabs.setBounds(side);

	auto area = contentRoot.getLocalBounds().withTrimmedLeft(sidebar().getWidth());
	{
		auto line = area.removeFromTop(appTheme.dimensions.topLineHeight).reduced(appTheme.spacing.lg, appTheme.spacing.base);
		line.removeFromRight(appTheme.dimensions.titleWidth);
		transport.setBounds(line.removeFromLeft(juce::jmin(transport.preferredWidth(), line.getWidth())));
	}

	auto top = area.removeFromTop(area.getHeight() * appTheme.dimensions.mixerPercent / 100).reduced(appTheme.spacing.lg, appTheme.spacing.base);
	auto neckArea = top.removeFromRight(top.getWidth() * appTheme.dimensions.neckPercent / 100);
	auto options = neckArea.removeFromBottom(iconSize);
	neck.setBounds(neckArea.withTrimmedBottom(iconGap));
	juce::Grid neckGrid;
	using Fr = juce::Grid::Fr;
	using Px = juce::Grid::Px;
	neckGrid.templateColumns = { Px(32), Fr(3), Fr(5), Px(64), Fr(5), Px(iconSize), Fr(4) };
	neckGrid.templateRows = { Fr(1) };
	neckGrid.columnGap = Px(appTheme.spacing.base);
	for (auto* control : std::initializer_list<juce::Component*>{ &keyLabel, &keyBox, &scaleBox, &midiLabel, &midiModeBox, &auditionButton, &nextChord })
		neckGrid.items.add(juce::GridItem(*control));
	neckGrid.performLayout(options);

	top.removeFromRight(appTheme.spacing.lg);
	auto stripHeader = top.removeFromTop(iconSize);
	mixerTitle.setBounds(stripHeader.removeFromLeft(appTheme.dimensions.mixerStripWidth));
	placeIcon(removeGuitarButton, stripHeader.removeFromLeft(iconSize));
	stripHeader.removeFromLeft(appTheme.spacing.base);
	placeIcon(addGuitarButton, stripHeader.removeFromLeft(iconSize));
	master.setBounds(top.removeFromRight(appTheme.dimensions.mixerStripWidth));
	mixerScroll.setBounds(top);
	auto welcome = top.withTrimmedLeft(appTheme.dimensions.mixerStripWidth + appTheme.spacing.lg);
	welcome = welcome.withSizeKeepingCentre(welcome.getWidth(), 4 * iconSize + appTheme.spacing.lg);
	startTitle.setBounds(welcome.removeFromTop(iconSize));
	startHint.setBounds(welcome.removeFromTop(2 * iconSize));
	browseDemos.setBounds(welcome.removeFromBottom(iconSize).withSizeKeepingCentre(2 * appTheme.dimensions.mixerStripWidth, iconSize));
	mixer.setSize(mixer.preferredWidth(), top.getHeight() - (mixer.preferredWidth() > top.getWidth() ? mixerScroll.getScrollBarThickness() : 0));

	layoutRollControls(area.removeFromTop(2 * (iconSize + appTheme.spacing.lg)).reduced(appTheme.spacing.lg, appTheme.spacing.base));
	help.setBounds(area.removeFromBottom(20).reduced(10, 0));
	area = area.reduced(8, 2);
	const auto palette = area.removeFromLeft(ui::TOOL_PALETTE_WIDTH);
	roll.setBounds(area.withTrimmedLeft(2));
	const auto rows = roll.stringRows();
	tools.setBounds(palette.getX(), roll.getY() + rows.getStart(), palette.getWidth(), rows.getLength());
}
// Both toolbars share column boundaries. The last three tracks are fixed squares.
void GRMGuitarEditor::layoutRollControls(juce::Rectangle<int> area)
{
	using Fr = juce::Grid::Fr;
	using Px = juce::Grid::Px;
	const Px icon(appTheme.dimensions.iconButton);
	const Px gap(appTheme.spacing.md);
	juce::Grid grid;
	grid.templateColumns = { Fr(4), Fr(3), Fr(3), icon, icon, icon };
	grid.templateRows = { icon, icon };
	grid.columnGap = gap;
	grid.rowGap = Px(appTheme.spacing.lg);
	auto addRow = [&](IconButton& left, IconButton& middle, IconButton& right)
		{
			for (int k = 0; k < 3; ++k)
				grid.items.add(juce::GridItem());
			for (auto* action : { &left, &middle, &right })
				grid.items.add(juce::GridItem(*action));
		};
	addRow(cloneSteps, varySteps, grooveSteps);
	addRow(clearBar, songButton, ghostsButton);
	grid.performLayout(area);
	auto group = [&](int slot, juce::Array<juce::Grid::TrackInfo> widths, std::initializer_list<juce::Component*> controls)
		{
			juce::Grid fields;
			fields.templateColumns = widths;
			fields.templateRows = { icon };
			fields.columnGap = gap;
			for (auto* c : controls)
				fields.items.add(juce::GridItem(*c));
			fields.performLayout(grid.items[slot].currentBounds.toNearestInt().withTrimmedRight(appTheme.spacing.lg));
		};
	group(0, { Px(54), Fr(1), icon, icon, icon, icon, icon },
		  { &patternLabel, &patternBox, &newPattern, &duplicatePattern, &deletePatternButton, &copyPatternButton, &pastePatternButton });
	group(1, { Px(52), Fr(1) }, { &songLabel, &barsBox });
	group(2, { Px(34), Fr(5), Fr(4) }, { &feelLabel, &feelBox, &feelDepth });
	group(6, { Px(40), Fr(2), Px(44), Fr(3), icon }, { &snapLabel, &snapBox, &strumLabel, &strumBox, &fillStrums });
	group(7, { Px(66), Fr(1), icon }, { &arpLabel, &arpBox, &fillArp });
	group(8, { Px(60), Fr(1) }, { &fillLabel, &fillCount });
}
