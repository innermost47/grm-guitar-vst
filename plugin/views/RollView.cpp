// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#include "RollView.h"
#include "ArticulationMarks.h"

using namespace grmg;
using namespace ui;

RollView::RollView(GRMGuitarProcessor& p) : processor(p)
{
	stateVersion = -1;
	patternVersion = p.getPatternVersion();
	songVersion = p.getSongVersion();
	setWantsKeyboardFocus(true);
	addAndMakeVisible(scroll);
	scroll.addListener(this);
	scroll.setAutoHide(false);
	// the Feel lanes: each edits its lane of the pattern (written out from the preset at the first change), one undo
	// per gesture
	const auto& names = GESTURE_LANES;
	const juce::Colour colours[FEEL_LANES] = { ui::FEEL_FORCE, ui::FEEL_TIMING, ui::FEEL_PALM, ui::PICK_DOWN };
	for (int k = 0; k < FEEL_LANES; ++k)
	{
		StepLane::Host host;
		host.stepBeats = [this] { return snap; };
		host.zones = [this]() -> const auto& { return song.zones.all(); };
		host.storageRate = [this] { return song.feel_rate; };
		host.laneIndex = k;
		host.noteRange = [this](int& first, int& end) { return noteSteps(first, end); };
		host.technique = [this](int i) { return (int)song.control(song.feel.technique, i * snap); };
		host.picked = [this](int i) { return song.uses_pick(i * snap, problemsPick); };
		host.setTechnique = [this](int first, int end, int mode)
		{
			edit([&](Song& s) { FeelGenerator::technique(s, gridRate(), first, end, mode); });
		};
		host.reopen = [this, k](int tick)
		{
			const juce::ScopedValueSetter<int> open(openedStep, tick);
			if (onGenerate) onGenerate(k);
		};
		host.generate = [this, k] { if (onGenerate) onGenerate(k); };
		host.values = [this, k]() -> const std::vector<double> &
			{ return FeelGenerator::lane(shownFeel, k); };
		host.beatToX = [this](double b)
			{ return beatToX(b); };
		host.xToBeat = [this](float x)
			{ return xToBeat(x); };
		host.beatsPerBar = [this]
			{ return song.beats_per_bar; };
		host.maxSteps = [this]
			{ return (int)song.max_beats() * gridRate(); };
		host.patternSteps = [this]
			{ return (int)song.length_beats() * gridRate(); };
		if (k == PICK_LANE)
		{
			host.pickAngle = [this](double value)
				{
					const double angle = processor.current().param(value < 0 ? "attack_angle_up" : "attack_angle_down");
					return PickStroke::angle(angle, std::abs(value));
				};
		}
		host.edit = [this, k](const std::function<void(std::vector<double>&)>& change, int upto, bool gesture)
			{
				if (gesture)
					pushUndo();
				const auto& original = FeelGenerator::lane(shownFeel, k);
				auto values = original;
				change(values);
				if (k == PICK_LANE)
					for (int i = 0; i < upto && i < (int)values.size() && i < (int)original.size(); ++i)
						if (!song.uses_pick(i * snap, problemsPick)) values[(size_t)i] = original[(size_t)i];
				FeelGenerator::draw(song, gridRate(), k, upto, original, values);
				commit(false, false);
			};
		host.undo = [this]
			{ undo(); };
		host.redo = [this]
			{ redo(); };
		feelLanes[(size_t)k] = std::make_unique<StepLane>(names[k], colours[k], k != 2, GUTTER, host);
		addAndMakeVisible(*feelLanes[(size_t)k]);
	}
	reload();
	vblank = std::make_unique<juce::VBlankAttachment>(this, [this]
		{ updateView(); });
}

RollView::~RollView() { scroll.removeListener(this); }

void RollView::reload()
{
	for (auto& lane : feelLanes)
		lane->resetGrid();
	if (stateVersion != processor.getStateVersion())
	{
		lastChordShape.reset();
		chordRoot = processor.getPersistentChordRoot();
		chordQuality = processor.getPersistentChordQuality();
	}
	song = processor.getSong();
	patternVersion = processor.getPatternVersion();
	songVersion = processor.getSongVersion();
	stateVersion = processor.getStateVersion();

	for (int i = 0; i < 6; ++i)
		brushFret[i] = 0;
	brush = {};
	sel = {};
	findProblems();
	refreshFeel();
	updateScroll();
	repaint();
}

// ------------------------------------------------------------------ geometry
juce::Rectangle<int> RollView::lanesArea() const
{
	return getLocalBounds().withTrimmedLeft(GUTTER).withTrimmedTop(RULER).withTrimmedBottom(STRUM_LANE + feelHeight() + SCROLL);
}
float RollView::laneHeight() const { return (float)lanesArea().getHeight() / 6.0f; }
float RollView::laneTop(int row) const
{
	if (row == 6)
		return (float)(getHeight() - SCROLL - feelHeight() - STRUM_LANE);
	return (float)RULER + row * laneHeight();
}
int RollView::rowAt(float y) const
{
	if (y < RULER)
		return -1;
	if (y >= getHeight() - SCROLL - feelHeight() - STRUM_LANE)
		return 6;
	return juce::jlimit(0, 5, (int)((y - RULER) / laneHeight()));
}

juce::Rectangle<float> RollView::noteRect(const models::RollNote& n) const
{
	const float y = laneTop(rowOfString(n.string)) + 3.0f, h = laneHeight() - 6.0f;
	const float x0 = beatToX(n.start), x1 = beatToX(n.start + n.length);
	return { x0, y, std::max(6.0f, x1 - x0), h };
}
juce::Rectangle<float> RollView::strumRect(const models::RollStrum& s) const
{
	const float y = laneTop(6) + 4.0f;
	const float x0 = beatToX(s.start), x1 = beatToX(s.start + s.length);
	return { x0, y, std::max(8.0f, x1 - x0), (float)STRUM_LANE - 8.0f };
}

RollView::Selection RollView::hitTest(juce::Point<float> p, bool& nearRightEdge) const
{
	nearRightEdge = false;
	hitLeftEdge = false;
	hitStackEdge = 0;
	for (int k = (int)song.notes.size() - 1; k >= 0; --k)
	{
		const auto r = noteRect(song.notes[(size_t)k]);
		if (r.contains(p))
		{
			nearRightEdge = p.x > r.getRight() - 7.0f;
			hitLeftEdge = !nearRightEdge && r.getWidth() > 18.0f && p.x < r.getX() + 6.0f;
			hitStackEdge = !nearRightEdge && !hitLeftEdge ? (p.y < r.getY() + 4.0f ? 1 : p.y > r.getBottom() - 4.0f ? -1
				: 0)
				: 0;
			return { false, k };
		}
	}
	for (int k = (int)song.strums.size() - 1; k >= 0; --k)
	{
		const auto r = strumRect(song.strums[(size_t)k]);
		if (r.contains(p))
		{
			nearRightEdge = p.x > r.getRight() - 7.0f;
			hitLeftEdge = !nearRightEdge && r.getWidth() > 18.0f && p.x < r.getX() + 6.0f;
			return { true, k };
		}
	}
	return {};
}

double RollView::nextPluck(int lane, double after) const
{
	double next = 1e30;
	auto consider = [&](const auto& item)
		{
			if (item.start > after + 1e-9)
				next = std::min(next, item.start);
		};
	song.visit_lane(lane, consider);
	if (lane != STRUM_ROW)
		for (const auto& s : song.strums)
			if (s.frets[(size_t)lane] >= 0)
				consider(s);
	return next;
}

// ------------------------------------------------------------------ drawing
void RollView::paint(juce::Graphics& g)
{
	using namespace ui;
	g.fillAll(BG);
	const float lh = laneHeight();
	const int right = getWidth();
	const double len = song.length_beats();
	// lanes
	for (int row = 0; row < 6; ++row)
	{
		const float y = laneTop(row);
		g.setColour(row % 2 ? PANEL : BG);
		g.fillRect((float)GUTTER, y, (float)(right - GUTTER), lh);
		const int i = stringOfRow(row);
		g.setColour(STRING_COLOURS[i].withAlpha(0.35f));
		g.drawHorizontalLine((int)(y + lh / 2), (float)GUTTER, (float)right);
	}
	g.setColour(PANEL.brighter(0.05f));
	g.fillRect((float)GUTTER, laneTop(6), (float)(right - GUTTER), (float)STRUM_LANE);
	// beyond the end of the song (still open: writing there makes the song longer)
	const float xEnd = beatToX(len);
	TimeGrid::paintPastEnd(g, xEnd, (float)right, (float)RULER, (float)(getHeight() - SCROLL));
	// outside the loop (when the roll loops): a lighter shade, still editable
	const bool looping = processor.params.getRawParameterValue("loop")->load() > 0.5f;
	const auto [loopA, loopB] = song.loop_range();
	if (looping)
	{
		g.setColour(juce::Colours::black.withAlpha(0.2f));
		const float xa = beatToX(loopA), xb = beatToX(loopB);
		if (xa > GUTTER)
			g.fillRect((float)GUTTER, (float)RULER, xa - GUTTER, (float)(getHeight() - RULER - SCROLL));
		if (xb < xEnd)
			g.fillRect(xb, (float)RULER, std::min(xEnd, (float)right) - xb, (float)(getHeight() - RULER - SCROLL));
	}
	// the bar Fill writes to
	{
		const float a = beatToX(currentBar * song.beats_per_bar), b = beatToX((currentBar + 1) * song.beats_per_bar);
		g.setColour(WAVE.withAlpha(0.06f));
		g.fillRect(a, (float)RULER, b - a, (float)(getHeight() - RULER - SCROLL));
	}
	// grid: snap, beats, bars
	TimeGrid::paint(g, [this](double b)
		{ return beatToX(b); }, [this](float x)
		{ return xToBeat(x); }, snap, song.beats_per_bar, (float)GUTTER, (float)right, (float)RULER, (float)(getHeight() - SCROLL));
	// ruler
	g.setColour(PANEL);
	g.fillRect(0, 0, right, RULER);
	g.setFont(font(11.0f));
	for (int bar = std::max(0, (int)(viewBeat / song.beats_per_bar)); beatToX(bar * song.beats_per_bar) < right; ++bar)
	{
		const float x = beatToX(bar * song.beats_per_bar);
		if (x < GUTTER - 1)
			continue;
		g.setColour(bar == currentBar ? WAVE : TEXT);
		g.drawText(juce::String(bar + 1), (int)x + 3, 2, 40, RULER - 4, juce::Justification::centredLeft);
		g.drawVerticalLine((int)x, 0.0f, (float)RULER);
	}
	// the loop: a band in the ruler between two flags (drag them)
	{
		const float xa = beatToX(loopA), xb = beatToX(loopB);
		const auto c = looping ? ACCENT : TEXT.withAlpha(0.6f);
		g.setColour(c.withAlpha(0.25f));
		g.fillRect(juce::jmax((float)GUTTER, xa), (float)RULER - 6.0f, juce::jmax(0.0f, xb - juce::jmax((float)GUTTER, xa)), 6.0f);
		for (int k = 0; k < 2; ++k)
		{
			const float x = k == 0 ? xa : xb;
			if (x < GUTTER - 1 || x > right)
				continue;
			juce::Path flag;
			const float d = k == 0 ? 1.0f : -1.0f; // the start flag points right, the end flag left
			flag.addTriangle(x, 2.0f, x, (float)RULER - 2.0f, x + d * 9.0f, 2.0f + 5.0f);
			g.setColour(c);
			g.fillPath(flag);
			g.drawVerticalLine((int)x, 0.0f, (float)RULER);
		}
	}
	// where Ctrl+V pastes: the last place clicked
	if (const float x = beatToX(pasteBeat); x >= GUTTER && x <= right)
		TimeGrid::paintPasteMarker(g, x, 2.0f, (float)RULER);
	// strums, and the strings they reach (ghosts in the string lanes)
	for (size_t k = 0; k < song.strums.size(); ++k)
	{
		const auto& s = song.strums[k];
		const auto r = strumRect(s);
		if (r.getRight() < GUTTER || r.getX() > right)
			continue;
		const bool selected = s.selected;
		g.setColour((s.palm ? ACCENT.darker(0.6f) : WAVE.darker(0.9f)).withAlpha(0.35f + 0.6f * (float)s.velocity));
		g.fillRoundedRectangle(r, 4.0f);
		g.setColour(selected ? juce::Colours::white : WAVE.withAlpha(0.8f));
		g.drawRoundedRectangle(r, 4.0f, selected ? 2.0f : 1.0f);
		g.setColour(BRIGHT);
		g.setFont(font(13.0f, true));
		juce::String label = juce::String::fromUTF8(song.up_at(s.start) ? "\xe2\x86\x91" : "\xe2\x86\x93");
		if (r.getWidth() > 40)
			label << " " << juce::String(s.chord);
		if (s.palm && r.getWidth() > 60)
			label << "  PM";
		else if (s.palm)
			label = "x";
		g.drawText(label, r.reduced(4, 0).toNearestInt(), juce::Justification::centredLeft, false);
		g.setFont(font(10.0f));
		for (int i = 0; i < 6; ++i)
		{
			if (s.frets[(size_t)i] < 0)
				continue;
			const float y = laneTop(rowOfString(i));
			const float end = std::min((float)beatToX(std::min(s.start + s.length, nextPluck(i, s.start))), r.getRight());
			g.setColour(STRING_COLOURS[i].withAlpha(0.18f));
			g.fillRect(r.getX(), y + lh * 0.5f - 2.0f, std::max(2.0f, end - r.getX()), 4.0f);
			if (r.getWidth() >= 18 && (k == 0 || song.strums[k - 1].chord != s.chord))
			{ // the shape when it changes
				g.setColour(STRING_COLOURS[i].withAlpha(0.8f));
				g.drawText(juce::String(s.frets[(size_t)i]), (int)r.getX() + 2, (int)(y + 1), 24, 12, juce::Justification::left);
			}
		}
	}
	// the hand stops: a hand flat on every string
	for (double t : song.stops)
	{
		const float x = beatToX(t);
		if (x < GUTTER || x > right)
			continue;
		const float top = (float)RULER, bottom = laneTop(6);
		g.setColour(TEXT.withAlpha(0.85f));
		for (float y = top; y < bottom; y += 6.0f)
			g.fillRect(x - 1.0f, y, 2.0f, 3.0f);
		g.fillRoundedRectangle(x - 7.0f, top + 1.0f, 14.0f, 5.0f, 2.0f); // the hand, flat
	}
	// where the hands cannot reach with the brush's fret
	refreshBlocked();
	g.setColour(juce::Colours::black.withAlpha(0.42f));
	for (const auto& r : blocked)
		g.fillRect(r);
	refreshGhosts();
	// the other guitars, faint, with the name of each note (they may be tuned otherwise: the pitch is what matters)
	// The other guitars, faint, with the name of each note (they may be tuned otherwise: the pitch is what matters).
	// In a loop each guitar repeats its own loop, whatever its length: a 4-bar guitar is drawn twice under an 8-bar
	// one, where it really plays (at beat t it plays its beat a + (t - a) mod its length).
	{
		const double visible = (getWidth() - GUTTER) / ppb;
		const double from = std::max(0.0, viewBeat) - 1.0, to = viewBeat + visible + 1.0;
		for (const auto& gh : ghosts)
		{
			const auto c = GUITAR_COLOURS[gh.guitar % 8];
			const auto& open = gh.open;
			double a = 0.0, b = gh.song.length_beats();
			if (looping)
				std::tie(a, b) = gh.song.loop_range();
			const double len = b - a;
			if (len <= 1e-9)
				continue;
			// the repeats that reach the view (once only when the roll does not loop)
			int k0 = 0, k1 = 0;
			if (looping)
			{
				k0 = (int)std::floor((from - b) / len);
				k1 = (int)std::ceil((to - a) / len);
				k0 = std::max(k0, (int)std::floor(-a / len));
			}
			for (int k = k0; k <= k1; ++k)
			{
				const double shift = k * len;
				for (auto n : gh.song.notes)
				{
					if (looping && (n.start < a - 1e-9 || n.start >= b - 1e-9))
						continue; // not in its loop: not played
					n.start += shift;
					if (n.start < -1e-9)
						continue;
					const auto r = noteRect(n).reduced(0.0f, laneHeight() * 0.18f);
					if (r.getRight() < GUTTER || r.getX() > right)
						continue;
					g.setColour(c.withAlpha(0.13f));
					g.fillRoundedRectangle(r, 3.0f);
					g.setColour(c.withAlpha(0.4f));
					g.drawRoundedRectangle(r, 3.0f, 1.0f);
					if (r.getWidth() > 22)
					{
						g.setFont(font(10.0f));
						g.drawText(n.dead ? juce::String("x") : juce::MidiMessage::getMidiNoteName(open[(size_t)n.string] + n.fret, true, true, 3),
							r.reduced(3.0f, 0.0f).toNearestInt(), juce::Justification::centredRight);
					}
				}
				std::string lastChord;
				for (auto t : gh.song.strums)
				{
					if (looping && (t.start < a - 1e-9 || t.start >= b - 1e-9))
						continue;
					t.start += shift;
					const bool changes = t.chord != lastChord;
					lastChord = t.chord;
					if (t.start < -1e-9)
						continue;
					const auto r = strumRect(t).reduced(0.0f, 6.0f);
					if (r.getRight() < GUTTER || r.getX() > right)
						continue;
					g.setColour(c.withAlpha(0.12f));
					g.fillRoundedRectangle(r, 3.0f);
					g.setColour(c.withAlpha(0.35f));
					g.drawRoundedRectangle(r, 3.0f, 1.0f);
					if (changes && !t.chord.empty())
					{ // the other guitar's chord, where it changes
						g.setColour(c.withAlpha(0.75f));
						g.setFont(font(10.0f));
						g.drawText(juce::String(t.chord), juce::Rectangle<float>(r.getX() + 2.0f, r.getBottom() - 1.0f, 60.0f, 11.0f).toNearestInt(),
							juce::Justification::centredLeft, false);
					}
				}
				// where the other guitar's loop starts again: a faint mark of its colour in the ruler
				const float xr = beatToX(a + shift);
				if (looping && k > k0 && xr > GUTTER && xr < right)
				{
					g.setColour(c.withAlpha(0.6f));
					g.fillRect(xr - 1.0f, (float)RULER - 4.0f, 2.0f, 4.0f);
				}
			}
		}
	}
	// notes
	{ // how long the notes ring: computed again only when the song changes
		const std::string key = song.to_text() + (looping ? "L" : "-");
		if (key != ringKey)
		{
			ringKey = key;
			ringCache = grmg::ringing(song, song.length_beats(), looping);
		}
	}
	const auto& rings = ringCache;
	for (size_t k = 0; k < song.notes.size(); ++k)
	{
		const auto& n = song.notes[k];
		const auto r = noteRect(n);
		if (r.getRight() < GUTTER || r.getX() > right)
			continue;
		const auto c = STRING_COLOURS[n.string];
		const bool selected = n.selected;
		// the note itself, then what it rings after it (as long as the hands let it: ringing.hpp), fading
		const float cut = beatToX(std::min(n.start + n.length, nextPluck(n.string, n.start)));
		auto ringing = r.withRight(std::max(r.getX() + 6.0f, cut));
		if (k < rings.note_end.size() && n.end == models::RollNote::ring)
		{
			const float tail = std::min((float)right, beatToX(std::min(rings.note_end[k], nextPluck(n.string, n.start))));
			if (tail > ringing.getRight() + 1.0f)
			{
				juce::ColourGradient fade(c.withAlpha(0.32f), ringing.getRight(), 0.0f, c.withAlpha(0.04f), tail, 0.0f, false);
				g.setGradientFill(fade);
				g.fillRect(juce::Rectangle<float>(ringing.getRight() - 3.0f, r.getY() + r.getHeight() * 0.3f,
					tail - ringing.getRight() + 3.0f, r.getHeight() * 0.4f));
			}
		}
		g.setColour(c.withAlpha(0.25f));
		g.fillRoundedRectangle(r, 4.0f);
		g.setColour(c.withAlpha(0.45f + 0.5f * (float)n.velocity));
		g.fillRoundedRectangle(ringing, 4.0f);
		if (n.end != models::RollNote::ring)
		{ // how it stops: a bar (finger lifts) or a flat hand (wider)
			g.setColour(TEXT.withAlpha(0.8f));
			const float w = n.end == models::RollNote::hand ? 3.0f : 1.5f;
			g.fillRect(ringing.getRight() - w, r.getY() + 2.0f, w, r.getHeight() - 4.0f);
		}
		if (n.palm)
		{
			g.setColour(juce::Colours::black.withAlpha(0.35f));
			for (float x = r.getX() - r.getHeight(); x < ringing.getRight(); x += 6.0f)
				g.drawLine(std::max(x, r.getX()), r.getBottom() - std::max(0.0f, r.getX() - x),
					std::min(x + r.getHeight(), ringing.getRight()),
					r.getY() + std::max(0.0f, x + r.getHeight() - ringing.getRight()), 1.0f);
		}
		g.setColour(selected ? juce::Colours::white : c.brighter(0.4f));
		g.drawRoundedRectangle(r, 4.0f, selected ? 2.0f : 1.0f);
		g.setColour(juce::Colours::black);
		g.setFont(font(juce::jlimit(10.0f, 15.0f, r.getHeight() * 0.6f), true));
		g.drawText(ArticulationMarks::fretLabel(n) + (n.palm ? " PM" : ""), r.reduced(4, 0).toNearestInt(),
			juce::Justification::centredLeft, true);
		ArticulationMarks::drawOver(g, n, r);
		if (n.attack != models::RollNote::picked)
		{
			const int previous = contact_before(song, rings, k, song.length_beats(), looping, 60.0 / processor.getTempo()).fret;
			ArticulationMarks::drawJoin(g, n, previous, r);
		}
	}
	// gutter: the strings
	g.setColour(PANEL);
	g.fillRect(0, RULER, GUTTER, getHeight() - RULER);
	const auto open = openNotes();

	for (int row = 0; row < 6; ++row)
	{
		const int i = stringOfRow(row);
		const int openMidi = open[(size_t)i];
		const int pitchClass = ((openMidi % 12) + 12) % 12;
		const bool isRoot = (pitchClass == ((song.key % 12) + 12) % 12);
		const bool inScale = isRoot || (grmg::scale_step(openMidi, song.key, song.scale, 0) == openMidi);

		const float y = laneTop(row);

		if (isRoot)
		{
			g.setColour(ACCENT.withAlpha(0.20f));
			g.fillRect(0.0f, y + 1.0f, (float)GUTTER, lh - 2.0f);
			g.setColour(ACCENT);
			g.fillRect(0.0f, y + 2.0f, 3.0f, lh - 4.0f);
		}
		else if (inScale)
		{
			g.setColour(STRING_COLOURS[i].withAlpha(0.08f));
			g.fillRect(0.0f, y + 1.0f, (float)GUTTER, lh - 2.0f);
		}

		juce::String label = juce::String(6 - row) + "  " + NOTE_NAMES[pitchClass];
		if (isRoot)
			label += " *";

		g.setFont(font(12.0f, isRoot || inScale));
		if (isRoot)
			g.setColour(ACCENT);
		else if (inScale)
			g.setColour(STRING_COLOURS[i]);
		else
			g.setColour(STRING_COLOURS[i].withAlpha(0.40f));

		g.drawText(label, 8, (int)y, GUTTER - 10, (int)lh, juce::Justification::centredLeft);
	}
	g.setColour(ui::TEXT);
	g.setFont(font(12.0f, true));
	g.drawText("Strums", 8, (int)laneTop(6), GUTTER - 10, STRUM_LANE, juce::Justification::centredLeft);
	// moments one guitarist cannot play (a song loaded or written before the check, or pick/fingers changed)
	for (const auto& p : problems)
	{
		const float x = beatToX(p.beat);
		if (x < GUTTER || x > right)
			continue;
		g.setColour(juce::Colour(0xffe5534b).withAlpha(0.18f));
		g.fillRect(x - 2.0f, (float)RULER, 4.0f, (float)(getHeight() - RULER - SCROLL));
		g.setColour(juce::Colour(0xffe5534b));
		juce::Path tri;
		tri.addTriangle(x - 5.0f, 2.0f, x + 5.0f, 2.0f, x, (float)RULER - 4.0f);
		g.fillPath(tri);
	}
	// the rectangle of selection
	if (drag == Drag::rect)
	{
		TimeGrid::paintLasso(g, juce::Rectangle<float>(rectFrom, rectTo));
	}
	// why the last change was refused
	if (refusal.isNotEmpty())
	{
		g.setFont(font(13.0f, true));
		const int w = std::min(right - GUTTER - 20, (int)juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), refusal) + 28);
		const juce::Rectangle<float> box((float)(GUTTER + 10), (float)RULER + 8.0f, (float)w, 26.0f);
		g.setColour(juce::Colour(0xff3d1d20).withAlpha(0.95f));
		g.fillRoundedRectangle(box, 5.0f);
		g.setColour(juce::Colour(0xffe5534b));
		g.drawRoundedRectangle(box, 5.0f, 1.2f);
		g.setColour(BRIGHT);
		g.drawText(refusal, box.reduced(12, 0).toNearestInt(), juce::Justification::centredLeft, true);
	}
	// playhead
	const double ph = playhead();
	if (ph >= 0)
	{
		const float x = beatToX(ph);
		if (x >= GUTTER && x < right)
		{
			g.setColour(juce::Colours::white.withAlpha(0.85f));
			g.drawVerticalLine((int)x, 0.0f, (float)(getHeight() - SCROLL));
		}
	}
	if (hasKeyboardFocus(false))
	{
		g.setColour(WAVE.withAlpha(0.4f));
		g.drawRect(getLocalBounds().withTrimmedBottom(SCROLL), 1);
	}
}

int RollView::feelHeight() const { return FEEL_LANES * ui::theme::AppTheme::fromScale(1.0f).dimensions.feelLaneHeight; }

void RollView::setSnap(double value)
{
	snap = value;
	for (auto& lane : feelLanes)
		lane->resetGrid();
	refreshFeel();
	repaint();
}

void RollView::refreshFeel()
{
	// as far as notes can be written: past the pattern's end, what would play there
	shownFeel = FeelGenerator::display(song, gridRate());
	for (auto& l : feelLanes)
		if (l)
			l->repaint();
}

bool RollView::noteSteps(int& first, int& end) const
{
	double left, right;
	if (!selectionRange(left, right)) return false;
	first = (int)std::floor(left * gridRate() + 1e-9);
	end = (int)std::ceil(right * gridRate() - 1e-9);
	return true;
}

bool RollView::feelSelection(int& from, int& to, int lane) const
{
	if (lane >= 0)
		return feelLanes[(size_t)lane]->selection(from, to);
	for (const auto& l : feelLanes)
		if (l && l->selection(from, to))
			return true;
	return false;
}

void RollView::resized()
{
	scroll.setBounds(GUTTER, getHeight() - SCROLL, getWidth() - GUTTER, SCROLL);
	const int laneH = feelHeight() / FEEL_LANES;
	for (int k = 0; k < FEEL_LANES; ++k)
		feelLanes[(size_t)k]->setBounds(0, getHeight() - SCROLL - feelHeight() + k * laneH, getWidth(), laneH);
	updateScroll();
}

void RollView::updateScroll()
{
	const double visible = (getWidth() - GUTTER) / ppb;
	const double total = std::max(song.length_beats() + 4.0, visible);
	viewBeat = juce::jlimit(0.0, std::max(0.0, total - visible), viewBeat);
	scroll.setRangeLimits(0.0, total, juce::dontSendNotification);
	scroll.setCurrentRange(viewBeat, visible, juce::dontSendNotification);
}

void RollView::scrollBarMoved(juce::ScrollBar*, double start)
{
	viewBeat = start;
	repaint();
}

void RollView::zoom(double factor, double around)
{
	const float x = beatToX(around);
	ppb = juce::jlimit(12.0, 400.0, ppb * factor);
	viewBeat = around - (x - GUTTER) / ppb;
	updateScroll();
	repaint();
}

void RollView::flushFeelClicks()
{
	for (auto& lane : feelLanes)
		lane->flushClick(true);
}

void RollView::updateView()
{
	if (processor.getStateVersion() != stateVersion)
	{ // the host loaded a session
		patternVersion = processor.getPatternVersion();
		songVersion = processor.getSongVersion();
		reload();
		if (onChanged)
			onChanged();
	}
	else if (processor.getPatternVersion() != patternVersion)
	{ // another pattern to edit
		patternVersion = processor.getPatternVersion();
		songVersion = processor.getSongVersion();
		reload();
		if (onChanged)
			onChanged();
	}
	else if (processor.getSongVersion() != songVersion)
	{ // the pattern shown was written by someone else (the history: an undo, a redo): shown as it is, where it is
		songVersion = processor.getSongVersion();
		reload();
		if (onChanged)
			onChanged();
	}
	for (auto& lane : feelLanes)
		lane->flushClick();
	refreshGhosts();
	const auto curOpen = openNotes();
	if (curOpen != shownOpenNotes)
	{
		shownOpenNotes = curOpen;
		findProblems();
		repaint();
	}
	const auto settings = processor.readSettings();
	if (settings.pick != problemsPick || settings.scale_mm != reachScale || processor.getTempo() != reachTempo)
	{ // pick or fingers: other limits for the right hand
		findProblems();
		repaint();
	}
	if (refusal.isNotEmpty() && juce::Time::getMillisecondCounter() - refusalAt > 4000)
	{
		refusal = {};
		repaint();
	}
	const double ph = playhead();
	if (std::abs(ph - lastPlayhead) > 1e-4)
	{
		// follow the playhead when it leaves the view (unless the player turned it off: composing while it plays)
		const double visible = (getWidth() - GUTTER) / ppb;
		const bool follow = processor.params.getRawParameterValue("follow_playhead")->load() > 0.5f;
		if (follow && ph >= 0 && drag == Drag::none && (ph < viewBeat || ph > viewBeat + visible * 0.95))
		{
			viewBeat = std::max(0.0, ph - visible * 0.05);
			updateScroll();
		}
		lastPlayhead = ph;
		repaint();
	}
}

void RollView::refreshGhosts()
{
	const bool on = processor.params.getRawParameterValue("ghosts")->load() > 0.5f;
	const int curPattern = processor.getEditingPattern();
	long key = on ? processor.getGuitarVersion() * 7919L + processor.getSelectedGuitar() * 131L + (long)curPattern * 17L : -2;
	if (on)
		for (int g = 0; g < processor.getGuitarCount(); ++g)
			key = key * 31 + processor.guitar(g).songVersion.load() * 17 + processor.guitar(g).patternVersion.load();
	if (key == ghostKey)
		return;
	ghostKey = key;
	ghosts.clear();
	if (on)
	{
		for (int g = 0; g < processor.getGuitarCount(); ++g)
		{
			if (g != processor.getSelectedGuitar())
			{
				const auto patSong = processor.guitar(g).getPattern(curPattern);
				if (!patSong.notes.empty() || !patSong.strums.empty())
				{
					ghosts.push_back({ g, processor.guitar(g).openNotes(), patSong });
				}
			}
		}
	}
	repaint();
}

double RollView::fittedLength(int lane, double start) const
{
	const double room = nextPluck(lane, start) - start;
	return std::max(std::min(newLength, room), std::min(snap, 0.125));
}

void RollView::refreshBlocked()
{
	const bool pick = processor.readSettings().pick;
	const double visible = (getWidth() - GUTTER) / ppb;
	const double from = std::max(0.0, std::floor(viewBeat / snap) * snap), to = viewBeat + visible;
	std::string key = song.to_text();
	key += "|" + std::to_string(from) + "|" + std::to_string(to) + "|" + std::to_string(snap) + "|" + std::to_string(newLength) + "|" + std::to_string(pick) + "|" + std::to_string(getWidth()) + "|" + std::to_string(getHeight());
	for (int i = 0; i < 6; ++i)
		key += "|" + std::to_string(brushFret[i]);
	if (key == blockedKey)
		return;
	blockedKey = key;
	blocked.clear();
	int steps = 0;
	for (double t = from; t < to && steps < 400; t += snap, ++steps)
		for (int i = 0; i < 6; ++i)
		{
			bool occupied = false;
			for (const auto& n : song.notes)
				occupied |= n.string == i && n.start <= t + 1e-9 && t < n.start + n.length - 1e-9;
			if (occupied)
				continue;
			models::RollNote c;
			c.string = i;
			c.fret = brushFret[i];
			c.start = t;
			c.length = fittedLength(i, t);
			if (!grmg::playable_with(song, c, pick))
			{
				const float x = beatToX(t);
				blocked.push_back({ x, laneTop(rowOfString(i)), (float)(snap * ppb), laneHeight() });
			}
		}
}

// ------------------------------------------------------------------ hand stops
double RollView::stopBeat(float x) const
{
	const double half = snap / 2.0;
	return std::max(0.0, std::round(xToBeat(x) / half) * half);
}

void RollView::toggleStop(double beat)
{
	edit([&](Song& s)
		{
			const double tolerance = 4.0 / ppb;
			auto it = std::find_if(s.stops.begin(), s.stops.end(), [&](double t) { return std::abs(t - beat) < tolerance; });
			if (it != s.stops.end()) s.stops.erase(it);
			else s.stops.push_back(beat); }, false);
}

// ------------------------------------------------------------------ chords, transposing, harmonizing
std::array<int, NUM_STRINGS> RollView::openNotes() const { return processor.current().openNotes(); }

models::Chord RollView::currentChord() const
{
	const auto tuning = openNotes();
	if (lastChordShape && chordTuning == tuning)
		return *lastChordShape;
	return grmg::chord_for(chordRoot, juce::jlimit(0, (int)chord_qualities().size() - 1, chordQuality), tuning);
}

void RollView::rememberChord(const models::RollStrum& strum)
{
	lastChordShape = models::Chord{strum.chord, strum.frets};
	chordTuning = openNotes();
	const auto [root, quality] = grmg::parse_chord(strum.chord);
	if (root >= 0)
	{
		chordRoot = root;
		chordQuality = quality;
		processor.setPersistentChord(root, quality);
	}
}

void RollView::useKeyChord()
{
	const auto& steps = grmg::scales()[(size_t)juce::jlimit(0, (int)scales().size() - 1, song.scale)].steps;
	chordRoot = song.key;
	chordQuality = std::find(steps.begin(), steps.end(), 3) != steps.end() ? 1 : 0;
	lastChordShape.reset();
	processor.setPersistentChord(chordRoot, chordQuality);
}

bool RollView::selectionRange(double& from, double& to) const
{
	from = 1e300;
	to = -1e300;
	for (const auto& n : song.notes)
		if (n.selected)
		{
			from = std::min(from, n.start);
			to = std::max(to, n.start + n.length);
		}
	for (const auto& t : song.strums)
		if (t.selected)
		{
			from = std::min(from, t.start);
			to = std::max(to, t.start + t.length);
		}
	return to > from;
}

void RollView::transposeSelected(int semitones)
{
	const auto open = openNotes();
	changeSelected([semitones](models::RollNote& n)
		{ n.fret = juce::jlimit(0, NUM_FRETS_UI - 1, n.fret + semitones); },
		[semitones, open](models::RollStrum& t)
		{
			const auto rq = grmg::parse_chord(t.chord);
			if (rq.first >= 0)
			{ // a named chord: the same chord, a semitone away
				const auto c = grmg::chord_for(rq.first + semitones, rq.second, open);
				t.frets = c.frets;
				t.chord = c.name;
			}
			else
			{ // a shape of its own: every fret moves
				for (auto& f : t.frets)
					if (f >= 0)
						f = juce::jlimit(0, NUM_FRETS_UI - 1, f + semitones);
			}
		});
}

void RollView::harmonizeSelected(int degrees)
{
	const auto open = openNotes();
	const bool pick = processor.readSettings().pick;
	edit([&](Song& s)
		{
			std::vector<models::RollNote> added;
			for (const auto& n : s.notes) {
				if (!n.selected || n.dead) continue;
				const int target = grmg::scale_step(open[n.string] + n.fret, s.key, s.scale, degrees);
				// the place on the neck for it: a string where the hand can play it with what sounds there, nearest
				// to the note it harmonizes
				models::RollNote best;
				double bestCost = 1e300;
				for (int i = 0; i < 6; ++i) {
					const int f = target - open[i];
					if (f < 0 || f >= NUM_FRETS_UI || i == n.string) continue;
					models::RollNote c = n;
					c.string = i;
					c.fret = f;
					c.selected = false;
					Song with = s;
					for (const auto& a : added) with.notes.push_back(a);
					if (!with.string_free(i, c.start, c.length) || !grmg::playable_with(with, c, pick)) continue;
					const double cost = std::abs(f - n.fret) + 0.3 * std::abs(i - n.string);
					if (cost < bestCost) {
						bestCost = cost;
						best = c;
					}
				}
				if (bestCost < 1e299) added.push_back(best);
			}
			for (auto& a : added) {
				a.selected = true;
				s.notes.push_back(a);
			} });
}

void RollView::copySelectedToGuitar(int target)
{
	Song items;
	items.feel_rate = song.feel_rate;
	items.feel.pick = song.feel.pick;
	items.feel.technique = song.feel.technique;
	for (const auto& n : song.notes)
		if (n.selected)
			items.notes.push_back(n);
	for (const auto& t : song.strums)
		if (t.selected)
			items.strums.push_back(t);
	if (items.notes.empty() && items.strums.empty())
		return;
	for (int g = 0; g < processor.getGuitarCount(); ++g)
		if (g != processor.getSelectedGuitar() && (target < 0 || g == target))
			processor.addToGuitar(g, items);
}

double RollView::playhead() const
{
	const int playing = processor.getPlayingPattern();
	return playing == processor.getEditingPattern() ? processor.getShownBeat() : -1.0;
}

// ------------------------------------------------------------------ editing
// an edit begins: the history gets a new step, which goes back to the pattern as it is now
void RollView::pushUndo()
{
	before = song.to_text();
	processor.getHistory().beginStep();
}

void RollView::findProblems()
{
	const auto settings = processor.readSettings();
	problemsPick = settings.pick;
	reachScale = settings.scale_mm;
	reachTempo = processor.getTempo();
	feelLanes[PICK_LANE]->setEnabled(song.has_pick(problemsPick));
	problems = grmg::impossible_moments(song, problemsPick, true);
	const double length = song.max_beats();
	const auto contacts = ringing(song, length, false);
	canJoin.assign(song.notes.size(), false);
	for (size_t k = 0; k < song.notes.size(); ++k)
	{
		const auto& n = song.notes[k];
		const auto previous = contact_before(song, contacts, k, length, false, 60.0 / reachTempo);
		canJoin[k] = !n.dead && legato_reachable(n.string, previous, n.fret, reachScale / 1000.0);
		if (n.attack == models::RollNote::tap && (n.dead || n.fret <= 0))
			problems.push_back({n.start, "a tap needs a fretted note"});
		if (n.attack == models::RollNote::legato && previous.fret > 0 && n.fret > 0 &&
			n.fret != previous.fret && !canJoin[k])
			problems.push_back({n.start, "legato stretch too wide, use Slide or Tap"});
	}
	overlaps = song.overlaps();
}

// the first problem a change added to those there were (none when it added no more)
static const models::Problem* addedProblem(const std::vector<models::Problem>& now, const std::vector<models::Problem>& before)
{
	if (now.size() <= before.size())
		return nullptr;
	for (const auto& p : now)
	{
		const bool known = std::any_of(before.begin(), before.end(), [&](const models::Problem& q)
			{ return std::abs(q.beat - p.beat) < 1e-9 && q.why == p.why; });
		if (!known)
			return &p;
	}
	return &now.front();
}

void RollView::commit(bool checkPlayable, bool fit)
{
	song.zones.resolve(song.feel, true);
	song.sort();
	(void)fit; // writing past the end does not change the song's length: the end flag does
	const auto problemsBefore = problems, overlapsBefore = overlaps;
	findProblems();
	const models::Problem* added = checkPlayable ? addedProblem(overlaps, overlapsBefore) : nullptr;
	const bool overlap = added != nullptr;
	if (!added && checkPlayable)
		added = addedProblem(problems, problemsBefore);
	if (added && !before.empty())
	{
		// the change asks for something no guitarist can play, or notes over notes: say why and go back
		refusal = juce::String(overlap ? "Not allowed" : "Not playable") + " at bar " + juce::String((int)(added->beat / song.beats_per_bar) + 1) + ": " + juce::String(added->why);
		refusalAt = juce::Time::getMillisecondCounter();
		song.from_text(before);
		sel = {};
		song.sort();
		findProblems();
	}
	processor.setSong(song);
	songVersion = processor.getSongVersion(); // written by the view itself: nothing to reload
	processor.getHistory().recordPatternEdit(processor.getSelectedGuitar(), processor.getEditingPattern(), before, song.to_text());
	refreshFeel();
	updateScroll();
	repaint();
	if (onChanged)
		onChanged();
}

void RollView::edit(const std::function<void(Song&)>& change, bool fit)
{
	pushUndo();
	change(song);
	sel = {};
	commit(true, fit);
}

// the history is the plugin's, not the roll's: it undoes the last thing done, on whatever pattern it was done, and the
// roll then shows that pattern
void RollView::undo()
{
	if (processor.getHistory().undo())
		updateView();
}

void RollView::redo()
{
	if (processor.getHistory().redo())
		updateView();
}

void RollView::changeSelected(const std::function<void(models::RollNote&)>& note, const std::function<void(models::RollStrum&)>& strum)
{
	if (!anySelected())
		return;
	pushUndo();
	for (auto& t : song.strums)
		if (t.selected && strum)
		{
			strum(t);
			if (sel.strum && sel.index >= 0 && sel.index < (int)song.strums.size() && &t == &song.strums[(size_t)sel.index])
				rememberChord(t);
		}
	for (auto& n : song.notes)
		if (n.selected && note)
		{
			note(n);
			n.fret = juce::jlimit(0, NUM_FRETS_UI - 1, n.fret);
			brushFret[n.string] = n.fret;
		}
	song.sort();
	primaryFromFlags();
	commit();
}

models::ArticulationBrush RollView::shownArticulation() const
{
	for (const auto& n : song.notes)
		if (n.selected)
			return ArticulationTool::of(n, brush);
	return brush;
}

bool RollView::canUseTool(ArticulationTool::Tool tool) const
{
	if (tool != ArticulationTool::tap && tool != ArticulationTool::legato && tool != ArticulationTool::slide)
		return true;
	for (size_t k = 0; k < song.notes.size(); ++k)
	{
		const auto& n = song.notes[k];
		if (!n.selected) continue;
		if (n.dead || (tool == ArticulationTool::legato ? k >= canJoin.size() || !canJoin[k] : n.fret <= 0))
			return false;
	}
	return true;
}

void RollView::setTool(ArticulationTool::Tool tool, bool on)
{
	if (on && !canUseTool(tool)) return;
	if (!anySelected())
		ArticulationTool::set(brush, tool, on);
	changeSelected([&](models::RollNote& n)
		{
			auto b = ArticulationTool::of(n, brush);
			ArticulationTool::set(b, tool, on);
			ArticulationTool::apply(b, tool, n); },
		nullptr);
	repaint();
}

void RollView::chooseAmount(ArticulationTool::Tool tool, double amount, int shape)
{
	if (!anySelected())
		ArticulationTool::choose(brush, tool, amount, shape);
	changeSelected([&](models::RollNote& n)
		{
			auto b = ArticulationTool::of(n, brush);
			ArticulationTool::choose(b, tool, amount, shape);
			ArticulationTool::apply(b, tool, n); },
		nullptr);
	repaint();
}

juce::Range<int> RollView::stringRows() const
{
	return { (int)laneTop(0), (int)laneTop(6) + STRUM_LANE };
}

void RollView::deleteSelected()
{
	if (!anySelected())
		return;
	pushUndo();
	FeelGenerator::erase_events(song, [](const auto& event) { return event.selected; });
	sel = {};
	commit();
}

// ------------------------------------------------------------------ selection, clipboard
bool RollView::anySelected() const
{
	return std::any_of(song.notes.begin(), song.notes.end(), [](const models::RollNote& n)
		{ return n.selected; }) ||
		std::any_of(song.strums.begin(), song.strums.end(), [](const models::RollStrum& t)
			{ return t.selected; });
}

void RollView::clearSelection()
{
	for (auto& n : song.notes)
		n.selected = false;
	for (auto& t : song.strums)
		t.selected = false;
	sel = {};
}

bool RollView::isSelected(const Selection& s) const
{
	if (s.index < 0)
		return false;
	return s.strum ? song.strums[(size_t)s.index].selected : song.notes[(size_t)s.index].selected;
}

void RollView::setSelected(const Selection& s, bool on)
{
	if (s.index < 0)
		return;
	if (s.strum)
		song.strums[(size_t)s.index].selected = on;
	else
		song.notes[(size_t)s.index].selected = on;
}

void RollView::selectOnly(const Selection& s)
{
	clearSelection();
	setSelected(s, true);
	sel = s;
}

void RollView::primaryFromFlags()
{
	sel = {};
	for (size_t k = 0; k < song.notes.size() && sel.index < 0; ++k)
		if (song.notes[k].selected)
			sel = { false, (int)k };
	for (size_t k = 0; k < song.strums.size() && sel.index < 0; ++k)
		if (song.strums[k].selected)
			sel = { true, (int)k };
}

void RollView::selectAll()
{
	for (auto& n : song.notes)
		n.selected = true;
	for (auto& t : song.strums)
		t.selected = true;
	primaryFromFlags();
	repaint();
}

std::string RollView::selectionText() const
{
	Song clip;
	clip.bars = song.bars;
	clip.beats_per_bar = song.beats_per_bar;
	clip.tempo = song.tempo;
	double first = 1e300, last = -1e300;
	for (const auto& n : song.notes)
		if (n.selected)
		{
			first = std::min(first, n.start);
			last = std::max(last, n.start + n.length);
		}
	for (const auto& t : song.strums)
		if (t.selected)
		{
			first = std::min(first, t.start);
			last = std::max(last, t.start + t.length);
		}
	if (first > 1e299)
		return {};
	// the Feel steps under them go with them (from the step the first one starts on)
	clip.feel_rate = song.feel_rate;
	const int fromStep = song.feel_step(first);
	const int toStep = (int)std::ceil(last * song.feel_rate - 1e-9);
	clip.feel = FeelGenerator::span(song, fromStep, std::max(1, toStep - fromStep));
	first = song.step_beat(fromStep);
	for (auto n : song.notes)
		if (n.selected)
		{
			n.start -= first;
			clip.notes.push_back(n);
		}
	for (auto t : song.strums)
		if (t.selected)
		{
			t.start -= first;
			clip.strums.push_back(t);
		}
	return clip.to_text();
}

void RollView::copySelection()
{
	const auto text = selectionText();
	if (!text.empty())
		juce::SystemClipboard::copyTextToClipboard(juce::String(text));
}

void RollView::paste(double at)
{
	Song clip;
	if (!clip.from_text(juce::SystemClipboard::getTextFromClipboard().toStdString()))
		return;
	if (clip.notes.empty() && clip.strums.empty())
		return;
	pushUndo();
	clearSelection();
	FeelGenerator::refine(song, gridRate());
	FeelGenerator::refine(song, clip.feel_rate);
	FeelGenerator::refine(clip, song.feel_rate);
	FeelGenerator::write(song, (int)std::lround(at * song.feel_rate), clip.feel);
	const double len = song.max_beats();
	for (auto n : clip.notes)
	{
		n.start += at;
		if (n.start >= len - 1e-9)
			continue;
		n.selected = true;
		song.notes.push_back(n);
	}
	for (auto t : clip.strums)
	{
		t.start += at;
		if (t.start >= len - 1e-9)
			continue;
		t.selected = true;
		song.strums.push_back(t);
	}
	// one string plays one note at a time: a pasted note replaces a note that started at the same place
	song.sort();
	for (size_t k = 1; k < song.notes.size(); ++k)
	{
		auto& a = song.notes[k - 1];
		auto& b = song.notes[k];
		if (a.string == b.string && std::abs(a.start - b.start) < 1e-9 && a.selected != b.selected)
			(a.selected ? b : a).start = -1;
	}
	song.notes.erase(std::remove_if(song.notes.begin(), song.notes.end(), [](const models::RollNote& n)
		{ return n.start < 0; }),
		song.notes.end());
	for (size_t k = 1; k < song.strums.size(); ++k)
	{
		auto& a = song.strums[k - 1];
		auto& b = song.strums[k];
		if (std::abs(a.start - b.start) < 1e-9 && a.selected != b.selected)
			(a.selected ? b : a).start = -1;
	}
	song.strums.erase(std::remove_if(song.strums.begin(), song.strums.end(), [](const models::RollStrum& t)
		{ return t.start < 0; }),
		song.strums.end());
	primaryFromFlags();
	commit();
}

void RollView::duplicateSelection()
{
	double first = 1e300, last = -1e300;
	for (const auto& n : song.notes)
		if (n.selected)
		{
			first = std::min(first, n.start);
			last = std::max(last, n.start + n.length);
		}
	for (const auto& t : song.strums)
		if (t.selected)
		{
			first = std::min(first, t.start);
			last = std::max(last, t.start + t.length);
		}
	if (first > 1e299)
		return;
	first = song.step_beat(song.feel_step(first)); // where the copy starts
	copySelection();
	// right after the selection, on the grid (a whole bar when the selection is whole bars)
	double span = std::ceil((last - first) / snap - 1e-9) * snap;
	if (std::abs(std::fmod(first, (double)song.beats_per_bar)) < 1e-9)
		span = std::ceil(span / song.beats_per_bar - 1e-9) * song.beats_per_bar;
	paste(first + span);
}

void RollView::showEmptyMenu()
{
	juce::PopupMenu menu;
	menu.addItem(10, "Paste (Ctrl+V)", juce::SystemClipboard::getTextFromClipboard().startsWith("grm-guitar-roll"));
	menu.addItem(11, "Select all (Ctrl+A)");
	menu.addItem(12, "Hand stop here: stop every string (Alt+click)");
	menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition(), [this](int id)
		{
			if (id == 10) paste(pasteBeat);
			else if (id == 11) selectAll();
			else if (id == 12) toggleStop(stopAt); });
}

void RollView::showMenu(const Selection& s)
{
	if (!isSelected(s))
		selectOnly(s);
	sel = s;
	juce::PopupMenu menu;
	const double velocities[5] = { 0.3, 0.5, 0.7, 0.85, 1.0 };
	const char* dyn[5] = { "pp", "p", "mf", "f", "ff" };
	juce::PopupMenu vel;
	if (!s.strum)
	{
		const auto& n = song.notes[(size_t)s.index];
		juce::PopupMenu frets;
		for (int f = 0; f < NUM_FRETS_UI; ++f)
			frets.addItem(100 + f, juce::String(f), true, n.fret == f);
		menu.addSubMenu("Fret", frets);
		menu.addItem(2, "Palm mute (P)", true, n.palm);
		menu.addItem(10, "Dead note (X)", true, n.dead);
		juce::PopupMenu ends;
		ends.addItem(400, "Let it ring (as long as the hands allow)", true, n.end == models::RollNote::ring);
		ends.addItem(401, "Stop at its end (the finger lifts)", true, n.end == models::RollNote::stop);
		ends.addItem(402, "Mute with the hand (and the strings beside)", true, n.end == models::RollNote::hand);
		menu.addSubMenu("Ending", ends);
		for (int k = 0; k < 5; ++k)
			vel.addItem(200 + k, dyn[k], true, std::abs(n.velocity - velocities[k]) < 0.01);
	}
	else
	{
		const auto& t = song.strums[(size_t)s.index];
		menu.addItem(3, juce::String::fromUTF8("Down \xe2\x86\x93"), true, !song.up_at(t.start));
		menu.addItem(4, juce::String::fromUTF8("Up \xe2\x86\x91"), true, song.up_at(t.start));
		menu.addItem(2, "Palm mute (P)", true, t.palm);
		juce::PopupMenu chords;
		const auto now = grmg::parse_chord(t.chord);
		for (int r = 0; r < 12; ++r)
		{
			juce::PopupMenu kinds;
			for (int q = 0; q < (int)grmg::chord_qualities().size(); ++q)
				kinds.addItem(1000 + r * 32 + q, grmg::chord_name(r, q), true, now.first == r && now.second == q);
			chords.addSubMenu(grmg::ROOT_LABELS[r], kinds, true, nullptr, now.first == r);
		}
		menu.addSubMenu("Chord", chords);
		for (int k = 0; k < 5; ++k)
			vel.addItem(200 + k, dyn[k], true, std::abs(t.velocity - velocities[k]) < 0.01);
	}
	menu.addSubMenu("Dynamics", vel);
	menu.addItem(4001, "Transpose up (+)");
	menu.addItem(4002, "Transpose down (-)");
	{
		juce::PopupMenu harm;
		const char* names[] = { "a third above", "a fourth above", "a fifth above", "a sixth above", "an octave above",
							   "a third below", "a sixth below" };
		const int degrees[] = { 2, 3, 4, 5, 7, -2, -5 };
		for (int k = 0; k < 7; ++k)
			harm.addItem(3000 + 50 + degrees[k], names[k]);
		menu.addSubMenu("Harmonize (in " + juce::String(grmg::ROOT_NAMES[song.key]) + " " + grmg::scales()[(size_t)song.scale].name + ")",
			harm, !s.strum);
		juce::PopupMenu to;
		for (int g = 0; g < processor.getGuitarCount(); ++g)
			if (g != processor.getSelectedGuitar())
				to.addItem(2000 + g, processor.getGuitarName(g));
		to.addSeparator();
		to.addItem(2099, "All the other guitars");
		menu.addSubMenu("Copy to guitar", to, processor.getGuitarCount() > 1);
	}
	menu.addSeparator();
	menu.addItem(5, "Copy (Ctrl+C)");
	menu.addItem(6, "Cut (Ctrl+X)");
	menu.addItem(7, "Paste (Ctrl+V)", juce::SystemClipboard::getTextFromClipboard().startsWith("grm-guitar-roll"));
	menu.addItem(8, "Duplicate (Ctrl+D)");
	menu.addItem(9, "Select all (Ctrl+A)");
	menu.addSeparator();
	menu.addItem(1, "Delete (Del)");
	repaint();
	menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition(),
		[this, velocities](int id)
		{
			if (id == 0)
				return;
			if (id == 1)
				deleteSelected();
			else if (id == 5)
				copySelection();
			else if (id == 6)
			{
				copySelection();
				deleteSelected();
			}
			else if (id == 7)
				paste(pasteBeat);
			else if (id == 8)
				duplicateSelection();
			else if (id == 9)
				selectAll();
			else if (id == 2)
				changeSelected([](models::RollNote& n)
					{ n.palm = !n.palm; }, [](models::RollStrum& t)
					{ t.palm = !t.palm; });
			else if (id == 3 || id == 4)
				changeSelected(nullptr, [this, id](models::RollStrum& t)
					{ song.direct_strum(t.start, id == 4); });
			else if (id == 10)
				changeSelected([](models::RollNote& n)
					{ n.dead = !n.dead; }, nullptr);
			else if (id == 4001 || id == 4002)
				transposeSelected(id == 4001 ? 1 : -1);
			else if (id >= 3000 && id < 3100)
				harmonizeSelected(id - 3050);
			else if (id >= 2000 && id < 2100)
				copySelectedToGuitar(id == 2099 ? -1 : id - 2000);
			else if (id >= 1000 && id < 2000)
			{
				const auto c = grmg::chord_for((id - 1000) / 32, (id - 1000) % 32, openNotes());
				changeSelected(nullptr, [c](models::RollStrum& t)
					{
						t.frets = c.frets;
						t.chord = c.name; });
			}
			else if (id >= 400 && id <= 402)
				changeSelected([id](models::RollNote& n)
					{ n.end = id - 400; }, nullptr);
			else if (id >= 200)
				changeSelected([&](models::RollNote& n)
					{ n.velocity = velocities[id - 200]; },
					[&](models::RollStrum& t)
					{ t.velocity = velocities[id - 200]; });
			else if (id >= 100)
				changeSelected([id](models::RollNote& n)
					{ n.fret = id - 100; }, nullptr);
		});
}

// ------------------------------------------------------------------ mouse and keys
// Click: select (and drag to move every selected object, or the right edge to resize them). Ctrl+click: add to or
// remove from the selection. Ctrl+drag an object: drag copies. Ctrl or Shift+drag on an empty place: rectangle
// selection. Click an empty place: a new note or strum.
void RollView::mouseDown(const juce::MouseEvent& e)
{
	grabKeyboardFocus();
	const auto p = e.position;
	const int row = rowAt(p.y);
	if (p.x < GUTTER)
		return;
	if (row < 0)
	{ // the ruler: a loop flag, or choose the bar, move the playhead there
		const int flag = loopFlagAt(p);
		if (flag >= 0)
		{
			beforeDrag = song.to_text();
			const auto [a, b] = song.loop_range();
			song.loop_start = a; // the flags become explicit once moved
			song.loop_end = b;
			drag = flag == 0 ? Drag::loopStart : Drag::loopEnd;
			dragChanged = false;
			return;
		}
		const double b = std::max(0.0, xToBeat(p.x));
		currentBar = juce::jlimit(0, grmg::Song::MAX_BARS - 1, (int)(b / song.beats_per_bar));
		pasteBeat = snapDown(b);
		processor.setInternalPosition(snapDown(b));
		repaint();
		if (onChanged)
			onChanged();
		return;
	}
	if (e.mods.isAltDown() && !e.mods.isPopupMenu())
	{ // Alt+click: a hand stop (or remove the one there)
		toggleStop(stopBeat(p.x));
		return;
	}
	bool edge = false;
	const auto hit = hitTest(p, edge);
	if (hit.strum && hit.index >= 0)
		rememberChord(song.strums[(size_t)hit.index]);
	pasteBeat = juce::jlimit(0.0, song.max_beats() - snap, snapDown(std::max(0.0, xToBeat(p.x))));
	repaint(0, 0, getWidth(), RULER); // the paste marker moves
	stopAt = stopBeat(p.x);
	if (e.mods.isPopupMenu())
	{
		if (hit.index >= 0)
			showMenu(hit);
		else
			showEmptyMenu();
		return;
	}
	const bool ctrl = e.mods.isCommandDown() || e.mods.isCtrlDown();
	beforeDrag = song.to_text();
	dragChanged = false;
	copyDrag = copied = toggleOnUp = false;
	downBeat = xToBeat(p.x);
	currentBar = juce::jlimit(0, grmg::Song::MAX_BARS - 1, (int)(std::max(0.0, downBeat) / song.beats_per_bar));
	if (hit.index >= 0)
	{
		if (ctrl)
		{
			toggleOnUp = isSelected(hit); // a Ctrl+click without a drag removes it again
			setSelected(hit, true);
			copyDrag = true;
		}
		else if (e.mods.isShiftDown())
		{
			setSelected(hit, true);
		}
		else if (!isSelected(hit))
		{
			selectOnly(hit);
		}
		sel = hit;
		drag = edge && !ctrl ? Drag::resize : hitLeftEdge && !ctrl ? Drag::resizeLeft
			: hitStackEdge != 0 && !ctrl && !hit.strum ? Drag::stack
			: Drag::move;
		dragBase = song;
		if (!hit.strum)
			brushFret[song.notes[(size_t)hit.index].string] = song.notes[(size_t)hit.index].fret;
		repaint();
		return;
	}
	if (ctrl || e.mods.isShiftDown())
	{ // a rectangle of selection
		if (!e.mods.isShiftDown())
			clearSelection();
		dragBase = song;
		drag = Drag::rect;
		rectFrom = rectTo = p;
		repaint();
		return;
	}
	// an empty place: a new note on this string, or a new strum; dragging sets its length
	clearSelection();
	const double start = snapDown(std::max(0.0, downBeat));
	if (start >= song.max_beats())
	{
		repaint();
		return;
	}
	const int lane = row == STRUM_ROW ? STRUM_ROW : stringOfRow(row);
	const double length = fittedLength(lane, start);
	if (!song.lane_free(lane, start, length))
	{
		refusal = row == STRUM_ROW ? "No room for a strum here" : "No room for a note here: the string plays again right after";
		refusalAt = juce::Time::getMillisecondCounter();
		repaint();
		return;
	}
	FeelGenerator::refine(song, gridRate());
	const bool audition = processor.params.getRawParameterValue("audition")->load() > 0.5f;
	if (row == STRUM_ROW)
	{
		models::RollStrum s;
		s.start = start;
		s.length = length;
		const auto c = currentChord();
		s.frets = c.frets;
		s.chord = c.name;
		s.selected = true;
		song.strums.push_back(s);
		rememberChord(s);
		if (audition)
			processor.current().strumFromInterface(s, processor.getTempo(), song.pick_at(start), (int)song.control(song.feel.technique, start));
		sel = { true, (int)song.strums.size() - 1 };
	}
	else
	{
		models::RollNote n;
		ArticulationTool::apply(brush, n); // the palette's articulation
		n.string = lane;
		n.fret = brushFret[n.string];
		if (n.attack == models::RollNote::tap && n.fret == 0) n.fret = 1;
		n.start = start;
		n.length = length;
		if (audition)
			processor.current().pluckFromInterface(n.string, n.fret, (float)n.velocity, start, song.pick_at(start), (int)song.control(song.feel.technique, start), n.attack == grmg::models::RollNote::tap);
		n.selected = true;
		song.notes.push_back(n);
		sel = { false, (int)song.notes.size() - 1 };
	}
	dragBase = song;
	drag = Drag::resize;
	dragChanged = true;
	downBeat = start + length; // dragging from here changes the length
	repaint();
}

void RollView::mouseDrag(const juce::MouseEvent& e)
{
	if (drag == Drag::none)
		return;
	if (drag == Drag::rect)
	{
		rectTo = e.position;
		const auto r = juce::Rectangle<float>(rectFrom, rectTo);
		for (size_t k = 0; k < song.notes.size(); ++k)
			song.notes[k].selected = dragBase.notes[k].selected || noteRect(song.notes[k]).intersects(r);
		for (size_t k = 0; k < song.strums.size(); ++k)
			song.strums[k].selected = dragBase.strums[k].selected || strumRect(song.strums[k]).intersects(r);
		repaint();
		return;
	}
	if (drag == Drag::loopStart || drag == Drag::loopEnd)
	{
		const double b = juce::jlimit(0.0, drag == Drag::loopEnd ? song.max_beats() : song.length_beats(), snapBeat(xToBeat(e.position.x)));
		if (drag == Drag::loopStart)
			song.loop_start = std::min(b, song.loop_end - snap);
		else
		{
			song.loop_end = std::max(b, song.loop_start + snap);
			// pulled past the end: the song grows to hold it (never shrinks from here)
			const int need = (int)std::ceil(song.loop_end / song.beats_per_bar - 1e-9);
			if (need > song.bars)
				song.bars = std::min(grmg::Song::MAX_BARS, need);
		}
		dragChanged = true;
		repaint();
		return;
	}
	if (drag == Drag::stack && sel.index >= 0 && !sel.strum)
	{
		// a note drawn over more strings (a barre, or a chord shape): the same note on every string up to the mouse,
		// each fret to change afterwards (digits, wheel)
		const auto base = dragBase.notes[(size_t)sel.index];
		const int row = juce::jlimit(0, 5, rowAt(e.position.y));
		const int to = stringOfRow(row);
		song = dragBase;
		const int lo = std::min(base.string, to), hi = std::max(base.string, to);
		for (int i = lo; i <= hi; ++i)
		{
			if (i == base.string)
				continue;
			if (!song.string_free(i, base.start, base.length))
				continue;
			auto c = base;
			c.string = i;
			c.selected = true;
			song.notes.push_back(c);
		}
		dragChanged = true;
		repaint();
		return;
	}
	if (sel.index < 0)
		return;
	const double b = xToBeat(e.position.x);
	const double len = song.max_beats();
	if (drag == Drag::move && std::abs(b - downBeat) * ppb < 3 && !dragChanged)
		return; // a click, not yet a drag
	if (copyDrag && !copied)
	{
		// Ctrl+drag: the originals stay, copies of them move
		for (size_t k = 0, n = dragBase.notes.size(); k < n; ++k)
			if (dragBase.notes[k].selected)
			{
				auto c = dragBase.notes[k];
				dragBase.notes[k].selected = false;
				dragBase.notes.push_back(c);
			}
		for (size_t k = 0, n = dragBase.strums.size(); k < n; ++k)
			if (dragBase.strums[k].selected)
			{
				auto c = dragBase.strums[k];
				dragBase.strums[k].selected = false;
				dragBase.strums.push_back(c);
			}
		copied = true;
		toggleOnUp = false;
	}
	// every selected object moves (or is resized) by the same amount, from where it was when the drag started
	const double primaryStart = sel.strum ? dragBase.strums[std::min((size_t)sel.index, dragBase.strums.size() - 1)].start
		: dragBase.notes[std::min((size_t)sel.index, dragBase.notes.size() - 1)].start;
	double shift = snapBeat(primaryStart + b - downBeat) - primaryStart;
	int rowShift = 0;
	if (drag == Drag::move && !sel.strum)
	{
		const int row = rowAt(e.position.y), row0 = rowAt((float)laneTop(rowOfString(dragBase.notes[(size_t)sel.index].string)) + 1.0f);
		if (row >= 0 && row < 6)
			rowShift = row - row0;
	}
	if (drag == Drag::move)
	{
		double minStart = 1e300, maxStart = -1e300;
		int minString = 99, maxString = -99;
		for (const auto& n : dragBase.notes)
			if (n.selected)
			{
				minStart = std::min(minStart, n.start);
				maxStart = std::max(maxStart, n.start);
				minString = std::min(minString, n.string);
				maxString = std::max(maxString, n.string);
			}
		for (const auto& t : dragBase.strums)
			if (t.selected)
			{
				minStart = std::min(minStart, t.start);
				maxStart = std::max(maxStart, t.start);
			}
		placeDrag(juce::jlimit(-minStart, len - snap - maxStart, shift), juce::jlimit(-minString, 5 - maxString, -rowShift));
	}
	else
		placeDrag(snapBeat(b - downBeat), 0);
	dragChanged = true;
	repaint();
}

// the song as the drag started, with the selection moved by `amount` beats and `stringShift` strings, its start
// moved (resizeLeft) or its length changed (resize) by `amount`
void RollView::applyDrag(double amount, int stringShift)
{
	song = dragBase;
	for (auto& n : song.notes)
		if (n.selected)
		{
			if (drag == Drag::move)
			{
				n.start += amount;
				n.string += stringShift;
			}
			else if (drag == Drag::resizeLeft)
			{ // the start moves, the end stays
				const double end = n.start + n.length, start = juce::jlimit(0.0, end - snap, n.start + amount);
				n.start = start;
				n.length = end - start;
			}
			else
				n.length = std::max(snap, n.length + amount);
		}
	for (auto& t : song.strums)
		if (t.selected)
		{
			if (drag == Drag::move)
				t.start += amount;
			else if (drag == Drag::resizeLeft)
			{
				const double end = t.start + t.length, start = juce::jlimit(0.0, end - snap, t.start + amount);
				t.start = start;
				t.length = end - start;
			}
			else
				t.length = std::max(snap, t.length + amount);
		}
}

// Items on the same lane never overlap: the drag goes where the mouse asks, or if notes would overlap there, to the
// nearest place that is free: on the same strings first (the rows toward where it started), then closer in time.
void RollView::placeDrag(double amount, int stringShift)
{
	const size_t allowed = dragBase.overlaps(true).size(); // preserve existing conflicts outside the selection
	auto fits = [&](double a, int s)
		{
			applyDrag(a, s);
			return song.overlaps().size() <= allowed;
		};
	if (fits(amount, stringShift))
		return;
	for (int s = stringShift; s != 0;)
	{
		s += s > 0 ? -1 : 1;
		if (fits(amount, s))
			return;
	}
	const double step = amount > 0 ? -snap : snap;
	for (double a = amount + step; amount != 0.0 && (amount > 0 ? a > 1e-9 : a < -1e-9); a += step)
		if (fits(a, 0))
			return;
	applyDrag(0.0, 0);
}

void RollView::mouseUp(const juce::MouseEvent&)
{
	if (drag == Drag::loopStart || drag == Drag::loopEnd)
	{
		drag = Drag::none;
		if (dragChanged)
		{
			before = beforeDrag;
			processor.getHistory().beginStep();
			commit(false, false);
		}
		return;
	}
	if (drag == Drag::rect)
	{
		drag = Drag::none;
		primaryFromFlags();
		repaint();
		return;
	}
	if (drag != Drag::none && !dragChanged && toggleOnUp)
	{ // Ctrl+click on a selected object: unselect it
		setSelected(sel, false);
		primaryFromFlags();
		repaint();
	}
	if (drag != Drag::none && dragChanged)
	{
		if (sel.index >= 0 && drag == Drag::resize)
		{
			if (sel.strum && sel.index < (int)song.strums.size())
				newLength = song.strums[(size_t)sel.index].length;
			else if (!sel.strum && sel.index < (int)song.notes.size())
				newLength = song.notes[(size_t)sel.index].length;
		}
		before = beforeDrag;
		processor.getHistory().beginStep();
		song.sort();
		primaryFromFlags();
		commit();
	}
	drag = Drag::none;
}

int RollView::loopFlagAt(juce::Point<float> p) const
{
	if (p.y >= RULER)
		return -1;
	const auto [a, b] = song.loop_range();
	const float xa = beatToX(a), xb = beatToX(b);
	if (std::abs(p.x - xb) < 8.0f && p.x <= xb + 2.0f)
		return 1;
	if (std::abs(p.x - xa) < 8.0f)
		return 0;
	if (std::abs(p.x - xb) < 8.0f)
		return 1;
	return -1;
}

void RollView::mouseMove(const juce::MouseEvent& e)
{
	if (loopFlagAt(e.position) >= 0)
	{
		setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
		return;
	}
	{
		bool right = false;
		const auto h = hitTest(e.position, right);
		if (h.index >= 0 && (hitLeftEdge || right))
		{
			setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
			return;
		}
		if (h.index >= 0 && !h.strum && hitStackEdge != 0)
		{
			setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
			return;
		}
	}
	bool edge = false;
	const auto hit = hitTest(e.position, edge);
	setMouseCursor(hit.index >= 0 ? (edge ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::DraggingHandCursor)
		: juce::MouseCursor::NormalCursor);
}

void RollView::mouseDoubleClick(const juce::MouseEvent& e)
{
	bool edge = false;
	const auto hit = hitTest(e.position, edge);
	if (hit.index >= 0)
	{
		selectOnly(hit);
		deleteSelected();
	}
}

void RollView::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
	if (e.mods.isCommandDown() || e.mods.isCtrlDown())
	{
		zoom(w.deltaY > 0 ? 1.15 : 1.0 / 1.15, xToBeat(e.position.x));
		return;
	}
	bool edge = false;
	const auto hit = hitTest(e.position, edge);
	if (hit.index >= 0 && !e.mods.isShiftDown())
	{
		// the wheel on a note changes its fret (of every selected note if it is one of them); on a strum, its chord
		if (!isSelected(hit))
			selectOnly(hit);
		sel = hit;
		const int step = w.deltaY > 0 ? 1 : -1;
		transposeSelected(step);
		return;
	}
	const float d = std::abs(w.deltaX) > std::abs(w.deltaY) ? w.deltaX : w.deltaY;
	viewBeat = std::max(0.0, viewBeat - d * 400.0 / ppb);
	updateScroll();
	repaint();
}

bool RollView::keyPressed(const juce::KeyPress& k)
{
	const auto mods = k.getModifiers();
	const int code = k.getKeyCode();
	const bool ctrl = mods.isCommandDown() || mods.isCtrlDown();
	auto is = [&](char c)
		{ return code == c || code == c + ('a' - 'A'); };
	bool redoKey = false;
	if (EditHistory::isHistoryKey(k, redoKey))
	{
		redoKey ? redo() : undo();
		return true;
	}
	if (ctrl && is('A'))
	{
		selectAll();
		return true;
	}
	if (ctrl && is('V'))
	{
		paste(pasteBeat);
		return true;
	}
	if (code == juce::KeyPress::escapeKey)
	{
		clearSelection();
		repaint();
		return true;
	}
	if (!anySelected())
		return false;
	if (ctrl && is('C'))
	{
		copySelection();
		return true;
	}
	if (ctrl && is('X'))
	{
		copySelection();
		deleteSelected();
		return true;
	}
	if (ctrl && is('D'))
	{
		duplicateSelection();
		return true;
	}
	if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey)
	{
		deleteSelected();
		return true;
	}
	if (code == juce::KeyPress::upKey || code == juce::KeyPress::downKey)
	{
		const int step = code == juce::KeyPress::upKey ? 1 : -1;
		if (mods.isShiftDown())
		{ // Shift: the notes to the next string, up or down
			for (const auto& n : song.notes)
				if (n.selected && (n.string + step < 0 || n.string + step > 5))
					return true;
			changeSelected([step](models::RollNote& n)
				{ n.string += step; }, nullptr);
		}
		else
		{
			changeSelected([step](models::RollNote& n)
				{ n.fret += step; }, [this, step](models::RollStrum& t)
				{ song.direct_strum(t.start, step > 0); });
		}
		return true;
	}
	if (code == juce::KeyPress::leftKey || code == juce::KeyPress::rightKey)
	{
		// the selection by one grid step; with Shift, by one bar
		const double step = (code == juce::KeyPress::rightKey ? 1 : -1) * (mods.isShiftDown() ? song.beats_per_bar : snap);
		const double len = song.max_beats();
		for (const auto& n : song.notes)
			if (n.selected && (n.start + step < -1e-9 || n.start + step > len - snap + 1e-9))
				return true;
		for (const auto& t : song.strums)
			if (t.selected && (t.start + step < -1e-9 || t.start + step > len - snap + 1e-9))
				return true;
		changeSelected([=](models::RollNote& n)
			{ n.start += step; }, [=](models::RollStrum& t)
			{ t.start += step; });
		return true;
	}
	const juce::juce_wchar ch = k.getTextCharacter();
	if (!ctrl && (ch == 'p' || ch == 'P'))
	{
		changeSelected([](models::RollNote& n)
			{ n.palm = !n.palm; }, [](models::RollStrum& t)
			{ t.palm = !t.palm; });
		return true;
	}
	if (!ctrl && (ch == 'x' || ch == 'X'))
	{
		changeSelected([](models::RollNote& n)
			{ n.dead = !n.dead; }, nullptr);
		return true;
	}
	if (!ctrl && (ch == '+' || ch == '-'))
	{
		transposeSelected(ch == '+' ? 1 : -1);
		return true;
	}
	if (!ctrl && ch >= '0' && ch <= '9')
	{
		// type the fret of the selected notes: one or two digits
		const auto now = juce::Time::getMillisecondCounter();
		if (now - typedAt > 900)
			typed.clear();
		typed << juce::String::charToString(ch);
		typedAt = now;
		int f = typed.getIntValue();
		if (f >= NUM_FRETS_UI)
		{
			typed = juce::String::charToString(ch);
			f = typed.getIntValue();
		}
		changeSelected([f](models::RollNote& n)
			{ n.fret = f; }, nullptr);
		return true;
	}
	return false;
}
