/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/image/image_opaque_bounds.h"

#include "ui/image/image_opaque_bounds_rust.h"

namespace Ui {

QRect OpaqueBounds(const QImage &image) {
	Expects(image.format() == QImage::Format_ARGB32_Premultiplied);

	const auto width = image.width();
	const auto height = image.height();
	if (width <= 0 || height <= 0) {
		return QRect();
	}
	const auto stride = image.bytesPerLine();
	const auto size = image.sizeInBytes();
	if (stride <= 0 || size <= 0) {
		return QRect();
	}
	const auto bounds = ImageOpaqueBoundsRust::tdesktop_image_opaque_bounds(
		image.constBits(),
		static_cast<std::size_t>(size),
		static_cast<std::size_t>(stride),
		width,
		height);
	return QRect(bounds.x, bounds.y, bounds.width, bounds.height);
}

} // namespace Ui
