/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace Ui::FormatValuesRust {

enum class SizeUnit : std::int32_t { Bytes, Kilobytes, Megabytes };

struct Size {
	std::int64_t ready;
	std::int64_t total;
	SizeUnit unit;
};

struct Duration {
	std::int64_t hours;
	std::int64_t minutes;
	std::int64_t seconds;
};

enum class TtlStyle : std::int32_t { Full, After, Tiny, Mute, MuteTiny };
enum class TtlUnit : std::int32_t {
	Empty, Seconds, Minutes, Hours, Days, Weeks, Months, Years,
};

struct Ttl {
	double count;
	std::int32_t extraDays;
	TtlUnit unit;
};

enum class SongTitle : std::int32_t { Unknown, Filename, Metadata };

extern "C" {
Size tdesktop_format_size(std::int64_t ready, std::int64_t total, bool progress);
Duration tdesktop_format_duration(std::int64_t seconds, bool clock);
Ttl tdesktop_format_ttl(double seconds, TtlStyle style);
SongTitle tdesktop_format_song_title(bool filename, bool title, bool performer);
} // extern "C"

} // namespace Ui::FormatValuesRust
