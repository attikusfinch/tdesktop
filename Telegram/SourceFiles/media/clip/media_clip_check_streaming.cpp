/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "media/clip/media_clip_check_streaming.h"
#include "media/clip/media_clip_check_streaming_rust.h"

#include "core/file_location.h"

#include <QtCore/QBuffer>
#include <QtCore/QFile>

namespace Media {
namespace Clip {
namespace {

constexpr auto kHeaderSize = 8;

} // namespace

bool CheckStreamingSupport(
		const Core::FileLocation &location,
		QByteArray data) {
	using namespace StreamingSupportRust;

	QBuffer buffer;
	QFile file;
	if (data.isEmpty()) {
		file.setFileName(location.name());
	} else {
		buffer.setBuffer(&data);
	}
	const auto size = data.isEmpty()
		? file.size()
		: data.size();
	const auto device = data.isEmpty()
		? static_cast<QIODevice*>(&file)
		: static_cast<QIODevice*>(&buffer);

	if (size < kHeaderSize || !device->open(QIODevice::ReadOnly)) {
		return false;
	}

	auto lastReadPosition = 0;
	std::uint8_t atomHeader[kHeaderSize] = { 0 };
	while (true) {
		const auto position = device->pos();
		if (device->read(reinterpret_cast<char*>(atomHeader), kHeaderSize)
				!= kHeaderSize) {
			break;
		}

		const auto header = tg_clip_streaming_header(
			atomHeader,
			lastReadPosition);
		if (header.action == HeaderAction::Stop) {
			return false;
		} else if (header.action == HeaderAction::Supported) {
			return true;
		}

		std::uint8_t extendedSize[kHeaderSize] = { 0 };
		const auto extended = (header.action == HeaderAction::ReadExtended);
		if (extended
			&& device->read(reinterpret_cast<char*>(extendedSize), kHeaderSize)
				!= kHeaderSize) {
			break;
		}
		const auto next = tg_clip_streaming_next_position(
			position,
			size,
			header.length,
			extended ? extendedSize : nullptr);
		if (next < 0 || !device->seek(next)) {
			break;
		}
		lastReadPosition = position;
	}
	return false;
}

} // namespace Clip
} // namespace Media
