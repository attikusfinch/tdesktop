/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/grouped_layout.h"

#include "ui/grouped_layout_ffi.h"

namespace Ui {

static_assert(static_cast<int>(RectPart::Top) == (1 << 1));
static_assert(static_cast<int>(RectPart::Left) == (1 << 3));
static_assert(static_cast<int>(RectPart::Right) == (1 << 5));
static_assert(static_cast<int>(RectPart::Bottom) == (1 << 7));

std::vector<GroupMediaLayout> LayoutMediaGroup(
		const std::vector<QSize> &sizes,
		int maxWidth,
		int minWidth,
		int spacing) {
	auto input = std::vector<AlbumLayoutSize>();
	input.reserve(sizes.size());
	for (const auto &size : sizes) {
		input.push_back({ size.width(), size.height() });
	}
	auto placements = std::vector<AlbumLayoutPlacement>(input.size());
	tdesktop_album_layout(
		input.data(),
		input.size(),
		maxWidth,
		minWidth,
		spacing,
		placements.data());

	auto result = std::vector<GroupMediaLayout>();
	result.reserve(placements.size());
	for (const auto &part : placements) {
		result.push_back({
			QRect(part.x, part.y, part.width, part.height),
			RectParts::from_raw(part.sides),
		});
	}
	return result;
}

RectParts GetCornersFromSides(RectParts sides) {
	const auto convert = [&](
			RectPart side1,
			RectPart side2,
			RectPart corner) {
		return ((sides & side1) && (sides & side2))
			? corner
			: RectPart::None;
	};
	return RectPart::None
		| convert(RectPart::Top, RectPart::Left, RectPart::TopLeft)
		| convert(RectPart::Top, RectPart::Right, RectPart::TopRight)
		| convert(RectPart::Bottom, RectPart::Left, RectPart::BottomLeft)
		| convert(RectPart::Bottom, RectPart::Right, RectPart::BottomRight);
}

QSize GetImageScaleSizeForGeometry(QSize original, QSize geometry) {
	const auto width = geometry.width();
	const auto height = geometry.height();
	auto tw = original.width();
	auto th = original.height();
	if (tw * height > th * width) {
		if (th > height || tw * height < 2 * th * width) {
			tw = (height * tw) / th;
			th = height;
		} else if (tw < width) {
			th = (width * th) / tw;
			tw = width;
		}
	} else {
		if (tw > width || th * width < 2 * tw * height) {
			th = (width * th) / tw;
			tw = width;
		} else if (tw > 0 && th < height) {
			tw = (height * tw) / th;
			th = height;
		}
	}
	if (tw < 1) tw = 1;
	if (th < 1) th = 1;
	return { tw, th };
}

} // namespace Ui
