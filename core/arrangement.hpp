// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// arrangement.hpp
//
// A guitar's arrangement: the order its patterns play in through a song (a pattern played again comes back in it).
// It lives next to the guitar's patterns and follows them: a pattern inserted moves the later ones up, a pattern
// deleted leaves the song. Saved with the session as a line of pattern numbers. A tablature brings one in; the
// arrangement view will show and edit it.
#pragma once

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

namespace grmg
{

	class Arrangement
	{
	public:
		std::vector<int> order; // pattern numbers, from 0

		bool operator==(const Arrangement &o) const { return order == o.order; }

		// a pattern inserted at k: the later ones move up
		void inserted(int k)
		{
			for (int &p : order)
				if (p >= k)
					++p;
		}

		// pattern k deleted: it leaves the song, the later ones move down
		void removed(int k)
		{
			order.erase(std::remove(order.begin(), order.end(), k), order.end());
			for (int &p : order)
				if (p > k)
					--p;
		}

		// only the patterns a guitar of `count` patterns has
		void fit(int count)
		{
			order.erase(std::remove_if(order.begin(), order.end(), [count](int p)
									   { return p < 0 || p >= count; }),
						order.end());
		}

		std::string to_text() const
		{
			std::string s;
			for (int p : order)
				s += (s.empty() ? "" : " ") + std::to_string(p);
			return s;
		}

		// read back for a guitar of `count` patterns (what it does not have is left out)
		static Arrangement from_text(const std::string &text, int count)
		{
			Arrangement a;
			std::istringstream in(text);
			int p;
			while (in >> p)
				a.order.push_back(p);
			a.fit(count);
			return a;
		}
	};

} // namespace grmg
