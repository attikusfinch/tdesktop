/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/chat/message_bubble.h"

#include "ui/chat/message_bubble_bridge.h"

#include "ui/chat/chat_style.h"
#include "ui/chat/torn_edge.h"
#include "ui/image/image_prepare.h"
#include "ui/cached_round_corners.h"

#include "styles/style_chat.h"
#include "styles/style_chat_style.h"

namespace Ui {
namespace {

using Corner = BubbleCornerRounding;
namespace Bridge = MessageBubbleBridge;

static_assert(static_cast<int>(Corner::None) == 0);
static_assert(static_cast<int>(Corner::Tail) == 1);
static_assert(static_cast<int>(Corner::Small) == 2);
static_assert(static_cast<int>(Corner::Large) == 3);
static_assert(Images::kTopLeft == 0 && Images::kTopRight == 1
	&& Images::kBottomLeft == 2 && Images::kBottomRight == 3);

[[nodiscard]] Bridge::Rect ToBridgeRect(QRect rect) {
	return { rect.x(), rect.y(), rect.width(), rect.height() };
}

[[nodiscard]] QRect FromBridgeRect(Bridge::Rect rect) {
	return { rect.x, rect.y, rect.width, rect.height };
}

[[nodiscard]] bool UsePatternBubble(const SimpleBubble &args) {
	return Bridge::td_message_bubble_pattern(
		args.selected,
		args.outbg,
		args.pattern != nullptr,
		!args.patternViewport.isEmpty(),
		args.pattern && !args.pattern->pixmap.size().isEmpty());
}

[[nodiscard]] float64 PatternBubbleOpacity(
		const SimpleBubble &args,
		float64 wasOpacity) {
	return args.st->msgOutBg()->c.alphaF() * wasOpacity;
}

void PaintBubblePiece(
		QPainter &p,
		const SimpleBubble &args,
		QRect geometry,
		bool selected,
		bool fromTop,
		bool tillBottom) {
	auto simple = args;
	simple.selected = selected;
	simple.geometry = geometry;
	if (!fromTop) {
		simple.rounding.topLeft
			= simple.rounding.topRight
			= Corner::None;
	}
	if (!tillBottom) {
		simple.rounding.bottomLeft
			= simple.rounding.bottomRight
			= Corner::None;
		simple.shadowed = false;
	}
	PaintBubble(p, simple);
}

template <typename FillBg, typename FillSh, typename FillCorner, typename PaintTail>
void PaintBubbleGeneric(
		const SimpleBubble &args,
		QPoint tailShift,
		const FillBg &fillBg,
		const FillSh &fillSh,
		const FillCorner &fillCorner,
		const PaintTail &paintTail) {
	const auto &rounding = args.rounding;
	struct Context {
		const FillBg &fillBg;
		const FillSh &fillSh;
		const FillCorner &fillCorner;
		const PaintTail &paintTail;
	} context{ fillBg, fillSh, fillCorner, paintTail };
	Bridge::td_message_bubble_shape({
		ToBridgeRect(args.geometry),
		st::msgShadow,
		tailShift.x(),
		tailShift.y(),
		{
			static_cast<std::uint8_t>(rounding.topLeft),
			static_cast<std::uint8_t>(rounding.topRight),
			static_cast<std::uint8_t>(rounding.bottomLeft),
			static_cast<std::uint8_t>(rounding.bottomRight),
		},
		args.shadowed,
	}, &context, []() -> Bridge::Radii {
		return { BubbleRadiusSmall(), BubbleRadiusLarge() };
	}, [](void *opaque, Bridge::Paint operation, Bridge::Rect rect,
			int index, std::uint8_t corner) -> int {
		const auto &context = *static_cast<Context*>(opaque);
		switch (operation) {
		case Bridge::Paint::Background:
			context.fillBg(FromBridgeRect(rect));
			return 0;
		case Bridge::Paint::Shadow:
			context.fillSh(FromBridgeRect(rect));
			return 0;
		case Bridge::Paint::Corner:
			context.fillCorner(rect.x, rect.y, index, static_cast<Corner>(corner));
			return 0;
		case Bridge::Paint::Tail:
			return context.paintTail(QPoint(rect.x, rect.y));
		}
		Unexpected("Message bubble paint operation.");
	});
}

template <typename PaintStrip>
void PaintBubbleParts(
		QPainter &p,
		const SimpleBubble &args,
		const std::vector<BubbleSelectionInterval> &intervals,
		bool gaps,
		int stripHeight,
		const PaintStrip &paintStrip) {
	struct Context {
		QPainter &p;
		const SimpleBubble &args;
		const std::vector<BubbleSelectionInterval> &intervals;
		const PaintStrip &paintStrip;
	} context{ p, args, intervals, paintStrip };
	Bridge::td_message_bubble_parts(
		ToBridgeRect(args.geometry),
		intervals.size(),
		gaps,
		args.selected,
		stripHeight,
		&context,
		[](void *opaque, std::size_t index) -> Bridge::Interval {
			const auto &interval = static_cast<Context*>(opaque)->intervals[index];
			return { interval.top, interval.height };
		},
		[](void *opaque, Bridge::Part part, Bridge::Rect rect,
				bool selected, bool fromTop, bool tillBottom) {
			const auto &context = *static_cast<Context*>(opaque);
			if (part == Bridge::Part::Bubble) {
				PaintBubblePiece(
					context.p,
					context.args,
					FromBridgeRect(rect),
					selected,
					fromTop,
					tillBottom);
			} else {
				context.paintStrip(part, rect);
			}
		});
}

void PaintPatternBubble(QPainter &p, const SimpleBubble &args) {
	const auto wasOpacity = p.opacity();
	const auto opacity = PatternBubbleOpacity(args, wasOpacity);
	const auto shadowOpacity = opacity * args.st->msgOutShadow()->c.alphaF();
	const auto pattern = args.pattern;
	const auto rightTail = Bridge::td_message_bubble_right_tail(
		static_cast<std::uint8_t>(args.rounding.bottomRight));
	const auto &tail = rightTail
		? pattern->tailRight
		: pattern->tailLeft;
	const auto tailShift = (rightTail
		? QPoint(0, tail.height())
		: QPoint(tail.width(), tail.height())) / int(tail.devicePixelRatio());
	const auto fillBg = [&](const QRect &rect) {
		const auto fill = rect.intersected(args.patternViewport);
		if (!fill.isEmpty()) {
			PaintPatternBubblePart(
				p,
				args.patternViewport,
				pattern->pixmap,
				fill);
		}
	};
	const auto fillSh = [&](const QRect &rect) {
		p.setOpacity(shadowOpacity);
		fillBg(rect);
		p.setOpacity(opacity);
	};
	const auto fillPattern = [&](
			int x,
			int y,
			const QImage &mask,
			QImage &cache) {
		PaintPatternBubblePart(
			p,
			args.patternViewport,
			pattern->pixmap,
			QRect(QPoint(x, y), mask.size() / int(mask.devicePixelRatio())),
			mask,
			cache);
	};
	const auto fillCorner = [&](int x, int y, int index, Corner size) {
		auto &corner = (size == Corner::Large)
			? pattern->cornersLarge[index]
			: pattern->cornersSmall[index];
		auto &cache = (size == Corner::Large)
			? (index < 2
				? pattern->cornerTopLargeCache
				: pattern->cornerBottomLargeCache)
			: (index < 2
				? pattern->cornerTopSmallCache
				: pattern->cornerBottomSmallCache);
		fillPattern(x, y, corner, cache);
	};
	const auto paintTail = [&](QPoint position) {
		fillPattern(position.x(), position.y(), tail, pattern->tailCache);
		return tail.width() / int(tail.devicePixelRatio());
	};

	p.setOpacity(opacity);
	PaintBubbleGeneric(args, tailShift, fillBg, fillSh, fillCorner, paintTail);
	p.setOpacity(wasOpacity);
}

void PaintSolidBubble(QPainter &p, const SimpleBubble &args) {
	const auto &st = args.st->messageStyle(args.outbg, args.selected);
	const auto &bg = st.msgBg;
	const auto sh = (args.rounding.bottomRight == Corner::None)
		? nullptr
		: &st.msgShadow;
	const auto rightTail = Bridge::td_message_bubble_right_tail(
		static_cast<std::uint8_t>(args.rounding.bottomRight));
	const auto &tail = rightTail
		? st.tailRight
		: st.tailLeft;
	const auto tailShift = rightTail
		? QPoint(0, tail.height())
		: QPoint(tail.width(), tail.height());

	PaintBubbleGeneric(args, tailShift, [&](const QRect &rect) {
		p.fillRect(rect, bg);
	}, [&](const QRect &rect) {
		p.fillRect(rect, *sh);
	}, [&](int x, int y, int index, Corner size) {
		auto &corners = (size == Corner::Large)
			? st.msgBgCornersLarge
			: st.msgBgCornersSmall;
		p.drawPixmap(x, y, corners.p[index]);
	}, [&](const QPoint &position) {
		tail.paint(p, position, args.outerWidth);
		return tail.width();
	});
}

} // namespace

std::unique_ptr<BubblePattern> PrepareBubblePattern(
		not_null<const style::palette*> st) {
	auto result = std::make_unique<Ui::BubblePattern>();
	result->cornersSmall = Images::CornersMask(BubbleRadiusSmall());
	result->cornersLarge = Images::CornersMask(BubbleRadiusLarge());
	const auto addShadow = [&](QImage &bottomCorner) {
		auto result = QImage(
			bottomCorner.width(),
			(bottomCorner.height()
				+ st::msgShadow * int(bottomCorner.devicePixelRatio())),
			QImage::Format_ARGB32_Premultiplied);
		result.fill(Qt::transparent);
		result.setDevicePixelRatio(bottomCorner.devicePixelRatio());
		auto p = QPainter(&result);
		p.setOpacity(st->msgInShadow()->c.alphaF());
		p.drawImage(0, st::msgShadow, bottomCorner);
		p.setOpacity(1.);
		p.drawImage(0, 0, bottomCorner);
		p.end();

		bottomCorner = std::move(result);
	};
	addShadow(result->cornersSmall[2]);
	addShadow(result->cornersSmall[3]);
	result->cornerTopSmallCache = QImage(
		result->cornersSmall[0].size(),
		QImage::Format_ARGB32_Premultiplied);
	result->cornerTopLargeCache = QImage(
		result->cornersLarge[0].size(),
		QImage::Format_ARGB32_Premultiplied);
	result->cornerBottomSmallCache = QImage(
		result->cornersSmall[2].size(),
		QImage::Format_ARGB32_Premultiplied);
	result->cornerBottomLargeCache = QImage(
		result->cornersLarge[2].size(),
		QImage::Format_ARGB32_Premultiplied);
	return result;
}

void FinishBubblePatternOnMain(not_null<BubblePattern*> pattern) {
	pattern->tailLeft = st::historyBubbleTailOutLeft.instance(Qt::white);
	pattern->tailRight = st::historyBubbleTailOutRight.instance(Qt::white);
	pattern->tailCache = QImage(
		pattern->tailLeft.size(),
		QImage::Format_ARGB32_Premultiplied);
}

void PaintBubble(QPainter &p, const SimpleBubble &args) {
	if (UsePatternBubble(args)) {
		PaintPatternBubble(p, args);
	} else {
		PaintSolidBubble(p, args);
	}
}

void PaintBubble(QPainter &p, const ComplexBubble &args) {
	if (args.selection.empty()) {
		PaintBubble(p, args.simple);
		return;
	}
	PaintBubbleParts(p, args.simple, args.selection, false, 0,
		[](Bridge::Part, Bridge::Rect) {});
}

void PaintBubble(QPainter &p, const BubbleWithGaps &args) {
	if (args.gaps.empty()) {
		PaintBubble(p, args.simple);
		return;
	}
	const auto pattern = UsePatternBubble(args.simple);
	const auto paintStrip = [&](
			const QImage &mask,
			QImage &patternCache,
			QImage &solidCache,
			QColor &solidColor,
			Bridge::Rect rect) {
		const auto target = QRect(
			rect.x,
			rect.y,
			rect.width,
			mask.height() / int(mask.devicePixelRatio()));
		if (pattern) {
			const auto wasOpacity = p.opacity();
			p.setOpacity(PatternBubbleOpacity(args.simple, wasOpacity));
			PaintPatternBubblePart(
				p,
				args.simple.patternViewport,
				args.simple.pattern->pixmap,
				target,
				mask,
				patternCache);
			p.setOpacity(wasOpacity);
		} else {
			const auto &st = args.simple.st->messageStyle(
				args.simple.outbg,
				args.simple.selected);
			const auto color = st.msgBg->c;
			if (solidCache.size() != mask.size() || solidColor != color) {
				if (solidCache.size() != mask.size()) {
					solidCache = QImage(
						mask.size(),
						QImage::Format_ARGB32_Premultiplied);
					solidCache.setDevicePixelRatio(mask.devicePixelRatio());
				}
				style::colorizeImage(mask, color, &solidCache);
				solidColor = color;
			}
			p.drawImage(target, solidCache);
		}
	};
	const auto torn = args.torn;
	const auto stripHeight = torn->maskTop.height()
		/ int(torn->maskTop.devicePixelRatio());
	PaintBubbleParts(p, args.simple, args.gaps, true, stripHeight,
		[&](Bridge::Part part, Bridge::Rect rect) {
			if (part == Bridge::Part::BottomStrip) {
				paintStrip(
					torn->maskBottom,
					torn->patternCacheBottom,
					torn->solidCacheBottom,
					torn->solidColorBottom,
					rect);
			} else {
				paintStrip(
					torn->maskTop,
					torn->patternCacheTop,
					torn->solidCacheTop,
					torn->solidColorTop,
					rect);
			}
		});
}

void PaintPatternBubblePart(
		QPainter &p,
		const QRect &viewport,
		const QPixmap &pixmap,
		const QRect &target) {
	const auto factor = pixmap.devicePixelRatio();
	if (viewport.size() * factor == pixmap.size()) {
		const auto fill = target.intersected(viewport);
		if (fill.isEmpty()) {
			return;
		}
		p.drawPixmap(fill, pixmap, QRect(
			(fill.topLeft() - viewport.topLeft()) * factor,
			fill.size() * factor));
	} else {
		const auto to = viewport;
		const auto from = QRect(QPoint(), pixmap.size());
		const auto deviceRect = QRect(
			QPoint(),
			QSize(p.device()->width(), p.device()->height()));
		const auto clip = (target != deviceRect);
		if (clip) {
			p.setClipRect(target);
		}
		p.drawPixmap(to, pixmap, from);
		if (clip) {
			p.setClipping(false);
		}
	}
}

void PaintPatternBubblePart(
		QPainter &p,
		const QRect &viewport,
		const QPixmap &pixmap,
		const QRect &target,
		const QImage &mask,
		QImage &cache) {
	Expects(mask.bytesPerLine() == mask.width() * 4);
	Expects(mask.format() == QImage::Format_ARGB32_Premultiplied);

	if (cache.size() != mask.size()) {
		cache = QImage(
			mask.size(),
			QImage::Format_ARGB32_Premultiplied);
	}
	cache.setDevicePixelRatio(mask.devicePixelRatio());
	Assert(cache.bytesPerLine() == cache.width() * 4);
	memcpy(cache.bits(), mask.constBits(), mask.sizeInBytes());

	auto q = QPainter(&cache);
	q.setCompositionMode(QPainter::CompositionMode_SourceIn);
	PaintPatternBubblePart(
		q,
		viewport.translated(-target.topLeft()),
		pixmap,
		QRect(QPoint(), cache.size() / int(cache.devicePixelRatio())));
	q.end();

	p.drawImage(target, cache);
}

void PaintPatternBubblePart(
		QPainter &p,
		const QRect &viewport,
		const QPixmap &pixmap,
		const QRect &target,
		Fn<void(QPainter&)> paintContent,
		QImage &cache) {
	Expects(paintContent != nullptr);

	const auto targetOrigin = target.topLeft();
	const auto targetSize = target.size();
	if (cache.size() != targetSize * style::DevicePixelRatio()) {
		cache = QImage(
			target.size() * style::DevicePixelRatio(),
			QImage::Format_ARGB32_Premultiplied);
		cache.setDevicePixelRatio(style::DevicePixelRatio());
	}
	cache.fill(Qt::transparent);
	auto q = QPainter(&cache);
	q.translate(-targetOrigin);
	paintContent(q);
	q.translate(targetOrigin);
	q.setCompositionMode(QPainter::CompositionMode_SourceIn);
	PaintPatternBubblePart(
		q,
		viewport.translated(-targetOrigin),
		pixmap,
		QRect(QPoint(), targetSize));
	q.end();

	p.drawImage(target, cache);
}

} // namespace Ui
