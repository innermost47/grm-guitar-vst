// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// tab_file.hpp
//
// A tablature file, whatever its format, as a tablature (models/tab.hpp): its extension picks the reader. The one
// place that knows which formats are read: a new reader is a new line here, and the file picker follows.
#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "../../models/tab.hpp"
#include "gp_reader.hpp"

namespace grmg
{

	class TabFile
	{
	public:
		// the file picker's patterns: "*.gp3;*.gp4;*.gp5"
		static std::string patterns()
		{
			std::string out;
			for (const auto &f : formats())
				out += (out.empty() ? "*" : ";*") + std::string(f.extension);
			return out;
		}

		static bool readable(const std::string &extension) { return find(extension) != nullptr; }

		// throws std::runtime_error on a file that is not a tablature it reads
		static models::TabScore read(const std::vector<std::uint8_t> &bytes, const std::string &extension, models::TabReport &report)
		{
			const Format *f = find(extension);
			if (!f)
				throw std::runtime_error("\"" + extension + "\" files are not read yet");
			return f->read(bytes, report);
		}

	private:
		using Reader = models::TabScore (*)(const std::vector<std::uint8_t> &, models::TabReport &);
		struct Format
		{
			const char *extension; // lowercase, with its dot
			Reader read;
		};

		static const std::vector<Format> &formats()
		{
			static const Reader guitarPro = [](const std::vector<std::uint8_t> &bytes, models::TabReport &report)
			{ return GpReader::read(bytes, report); };
			static const std::vector<Format> all = {{".gp3", guitarPro}, {".gp4", guitarPro}, {".gp5", guitarPro}};
			return all;
		}

		static const Format *find(const std::string &extension)
		{
			const auto e = lower(extension);
			for (const auto &f : formats())
				if (e == f.extension)
					return &f;
			return nullptr;
		}

		static std::string lower(std::string s)
		{
			std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c)
						   { return (char)std::tolower(c); });
			return s;
		}
	};

} // namespace grmg
