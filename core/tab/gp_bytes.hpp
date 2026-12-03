// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Anthony Charretier
//
// gp_bytes.hpp
//
// The bytes of a Guitar Pro 3 to 5 file, read in order: little-endian integers, and the three kinds of strings the
// format uses (a byte of length then a fixed field; an integer of length then the text; an integer of field size
// then a byte of length). Texts are Windows-1252, given back as UTF-8. Reading past the end throws.
#pragma once

#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace grmg
{

	class GpBytes
	{
	public:
		explicit GpBytes(const std::vector<std::uint8_t> &bytes) : data(bytes) {}

		size_t position() const { return at; }
		bool done() const { return at >= data.size(); }
		void skip(size_t n) { take(n); }

		std::uint8_t u8() { return *take(1); }
		std::int8_t i8() { return (std::int8_t)*take(1); }
		bool flag() { return u8() != 0; }
		std::int16_t i16()
		{
			const auto *p = take(2);
			return (std::int16_t)(p[0] | (p[1] << 8));
		}
		std::int32_t i32()
		{
			const auto *p = take(4);
			return (std::int32_t)((std::uint32_t)p[0] | ((std::uint32_t)p[1] << 8) | ((std::uint32_t)p[2] << 16) | ((std::uint32_t)p[3] << 24));
		}
		double f64()
		{
			const auto *p = take(8);
			double v;
			std::memcpy(&v, p, 8); // little-endian, as every machine the plugin runs on
			return v;
		}

		// a byte of length, then a field of `field` bytes
		std::string byte_string(size_t field)
		{
			const size_t n = u8();
			const auto *p = take(field);
			return text(p, std::min(n, field));
		}
		// an integer of length, then the text
		std::string int_string()
		{
			const std::int32_t n = i32();
			if (n < 0)
				throw std::runtime_error("a negative length");
			return text(take((size_t)n), (size_t)n);
		}
		// an integer of field size, then a byte of length and the field
		std::string int_byte_string()
		{
			const std::int32_t field = i32();
			if (field <= 0)
				return {};
			const size_t n = u8();
			const auto *p = take((size_t)field - 1);
			return text(p, std::min(n, (size_t)field - 1));
		}

	private:
		const std::vector<std::uint8_t> &data;
		size_t at = 0;

		const std::uint8_t *take(size_t n)
		{
			if (n > data.size() - std::min(at, data.size()))
				throw std::runtime_error("the file ends too soon");
			const auto *p = data.data() + at;
			at += n;
			return p;
		}

		// Windows-1252 to UTF-8 (its 0x80-0x9F block as Latin-1: names rarely use it)
		static std::string text(const std::uint8_t *p, size_t n)
		{
			std::string s;
			for (size_t k = 0; k < n; ++k)
			{
				const std::uint8_t c = p[k];
				if (c == 0)
					break;
				if (c < 0x80)
					s += (char)c;
				else
				{
					s += (char)(0xC0 | (c >> 6));
					s += (char)(0x80 | (c & 0x3F));
				}
			}
			return s;
		}
	};

} // namespace grmg
