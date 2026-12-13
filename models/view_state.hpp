// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
#pragma once
#include <JuceHeader.h>
#include <map>

namespace grmg::state
{
	struct GuitarViewState
	{
		int sidebarTab = 0;
		int patternIndex = 0;
		double rollViewBeat = 0.0;
		double rollPpb = 40.0;
		int rollBar = 0;
		std::map<int, int> tabScrolls;

		juce::ValueTree toValueTree(int guitarIndex) const
		{
			juce::ValueTree vt("GuitarView");
			vt.setProperty("guitarIndex", guitarIndex, nullptr);
			vt.setProperty("sidebarTab", sidebarTab, nullptr);
			vt.setProperty("patternIndex", patternIndex, nullptr);
			vt.setProperty("rollViewBeat", rollViewBeat, nullptr);
			vt.setProperty("rollPpb", rollPpb, nullptr);
			vt.setProperty("rollBar", rollBar, nullptr);

			juce::ValueTree scrollsVt("TabScrolls");
			for (const auto& [tabIdx, scrollY] : tabScrolls)
			{
				juce::ValueTree s("Scroll");
				s.setProperty("tab", tabIdx, nullptr);
				s.setProperty("y", scrollY, nullptr);
				scrollsVt.appendChild(s, nullptr);
			}
			vt.appendChild(scrollsVt, nullptr);

			return vt;
		}

		static GuitarViewState fromValueTree(const juce::ValueTree& vt)
		{
			GuitarViewState s;
			s.sidebarTab = vt.getProperty("sidebarTab", 0);
			s.patternIndex = vt.getProperty("patternIndex", 0);
			s.rollViewBeat = vt.getProperty("rollViewBeat", 0.0);
			s.rollPpb = vt.getProperty("rollPpb", 40.0);
			s.rollBar = vt.getProperty("rollBar", 0);

			auto scrollsVt = vt.getChildWithName("TabScrolls");
			if (scrollsVt.isValid())
			{
				for (int i = 0; i < scrollsVt.getNumChildren(); ++i)
				{
					auto c = scrollsVt.getChild(i);
					s.tabScrolls[(int)c.getProperty("tab", 0)] = (int)c.getProperty("y", 0);
				}
			}
			return s;
		}
	};

	struct SessionViewState
	{
		float uiScale = 1.0f;
		int selectedGuitar = 0;
		int windowWidth = 0;
		int windowHeight = 0;
		std::map<int, GuitarViewState> guitarViews;

		juce::ValueTree toValueTree() const
		{
			juce::ValueTree vt("ViewState");
			vt.setProperty("uiScale", uiScale, nullptr);
			vt.setProperty("selectedGuitar", selectedGuitar, nullptr);
			vt.setProperty("windowWidth", windowWidth, nullptr);
			vt.setProperty("windowHeight", windowHeight, nullptr);

			for (const auto& [index, gState] : guitarViews)
				vt.appendChild(gState.toValueTree(index), nullptr);

			return vt;
		}

		void fromValueTree(const juce::ValueTree& vt)
		{
			if (!vt.hasType("ViewState"))
				return;

			uiScale = vt.getProperty("uiScale", 1.0f);
			selectedGuitar = vt.getProperty("selectedGuitar", 0);
			windowWidth = vt.getProperty("windowWidth", 0);
			windowHeight = vt.getProperty("windowHeight", 0);

			guitarViews.clear();
			for (int i = 0; i < vt.getNumChildren(); ++i)
			{
				auto child = vt.getChild(i);
				if (child.hasType("GuitarView"))
				{
					const int idx = child.getProperty("guitarIndex", 0);
					guitarViews[idx] = GuitarViewState::fromValueTree(child);
				}
			}
		}
	};
}