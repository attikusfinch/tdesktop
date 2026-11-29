/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "editor/editor_enhance.h"
#include "editor/editor_enhance_rust.h"

#include <type_traits>

namespace Editor {
namespace {

static_assert(std::is_same_v<QRgb, std::uint32_t>);

[[nodiscard]] QImage Converted(const QImage &image) {
	return (image.format() == QImage::Format_ARGB32)
		? image
		: image.convertToFormat(QImage::Format_ARGB32);
}

} // namespace

EnhanceLut PrepareEnhance(const QImage &image) {
	auto result = EnhanceLut();
	if (image.isNull()
		|| image.width() < EnhanceRust::kTilesPerSide
		|| image.height() < EnhanceRust::kTilesPerSide) {
		return result;
	}
	const auto source = Converted(image);
	if (source.isNull()) {
		return result;
	}
	EnhanceRust::tg_editor_enhance_prepare(
		reinterpret_cast<const QRgb*>(source.constBits()),
		source.width(),
		source.height(),
		source.bytesPerLine() / sizeof(QRgb),
		result.tiles.data());
	result.valid = true;
	return result;
}

QImage ApplyEnhance(
		const QImage &image,
		const EnhanceLut &lut,
		int amount) {
	if (amount <= 0 || !lut.valid || image.isNull()) {
		return image;
	}
	auto result = Converted(image);
	if (result.isNull()) {
		return result;
	}
	auto pixels = reinterpret_cast<QRgb*>(result.bits());
	if (pixels) {
		EnhanceRust::tg_editor_enhance_apply(
			pixels,
			result.width(),
			result.height(),
			result.bytesPerLine() / sizeof(QRgb),
			lut.tiles.data(),
			amount);
	}
	return result;
}

QImage EnhanceImage(const QImage &image, int amount) {
	if (amount <= 0) {
		return image;
	}
	return ApplyEnhance(image, PrepareEnhance(image), amount);
}

} // namespace Editor
