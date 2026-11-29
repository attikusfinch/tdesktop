/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/effects/message_sending_animation_controller.h"

#include "ui/effects/message_sending_controller_rust.h"

#include "data/data_document.h"
#include "data/data_session.h"
#include "history/view/media/history_view_media.h"
#include "history/view/history_view_element.h"
#include "history/history_item.h"
#include "main/main_session.h"
#include "mainwidget.h"
#include "ui/chat/chat_style.h"
#include "ui/chat/chat_theme.h"
#include "ui/effects/animation_value.h"
#include "ui/effects/animation_value_f.h"
#include "ui/effects/animations.h"
#include "ui/effects/message_sending_text_flight.h"
#include "ui/text/text_isolated_emoji.h"
#include "ui/painter.h"
#include "ui/power_saving.h"
#include "ui/rect.h"
#include "ui/rp_widget.h"
#include "window/window_session_controller.h"

#include "styles/style_chat.h"
#include "styles/style_chat_style.h"

namespace Ui {
namespace {

using namespace MessageSendingControllerRust;
using SendingMedia = MessageSendingControllerRust::Media;

constexpr auto kSurroundingProgress = 0.5;

[[nodiscard]] bool HasPendingText(const MessageSendingAnimationFrom *from) {
	return tdesktop_sending_controller_pending_text(from, [](const void *entry) {
		return static_cast<const MessageSendingAnimationFrom*>(entry)
			->fieldText.has_value();
	});
}

[[nodiscard]] SendingMedia MediaKind(MessageSendingAnimationFrom::Type type) {
	using Type = MessageSendingAnimationFrom::Type;
	switch (type) {
	case Type::Sticker: return SendingMedia::Sticker;
	case Type::Gif: return SendingMedia::Gif;
	case Type::Text: return SendingMedia::Text;
	default: return SendingMedia::Other;
	}
}

class Content final : public RpWidget {
public:
	Content(
		not_null<RpWidget*> parent,
		not_null<Window::SessionController*> controller,
		MessageSendingAnimationFrom &&fromInfo,
		MessageSendingAnimationController::SendingInfoTo &&to);

	[[nodiscard]] rpl::producer<> destroyRequests() const;

protected:
	void paintEvent(QPaintEvent *e) override;

private:
 	using Context = Ui::ChatPaintContext;

	void createSurrounding();
	void createBubble();
	HistoryView::Element *maybeView() const;
	bool checkView(HistoryView::Element *currentView) const;
	void drawContent(Painter &p, float64 progress) const;

	const not_null<Window::SessionController*> _controller;
	const bool _crop;
	const bool _isText;
	MessageSendingAnimationController::SendingInfoTo _toInfo;
	QRect _from;
	QPoint _to;
	QRect _innerContentRect;

	Animations::Simple _animation;
	float64 _minScale = 0;

	struct {
		base::unique_qptr<Ui::RpWidget> widget;
		QPoint offsetFromContent;
	} _bubble;
	base::unique_qptr<Ui::RpWidget> _surrounding;

	rpl::event_stream<> _destroyRequests;

};

Content::Content(
	not_null<RpWidget*> parent,
	not_null<Window::SessionController*> controller,
	MessageSendingAnimationFrom &&fromInfo,
	MessageSendingAnimationController::SendingInfoTo &&to)
: RpWidget(parent)
, _controller(controller)
, _crop(fromInfo.crop)
, _isText(fromInfo.type == MessageSendingAnimationFrom::Type::Text)
, _toInfo(std::move(to))
, _from(parent->mapFromGlobal(fromInfo.globalStartGeometry))
, _innerContentRect(_isText
	? [&] {
		const auto g = maybeView()->innerGeometry();
		return Rect(g.size()) + QMargins(0, g.top(), 0, 0);
	}()
	: maybeView()->media()->contentRectForReactions())
, _minScale(!_isText
	? float64(_from.height()) / _innerContentRect.height()
	: 1.) {
	Expects(_toInfo.view != nullptr);
	Expects(_toInfo.paintContext != nullptr);

	show();
	setAttribute(Qt::WA_TransparentForMouseEvents);
	raise();

	base::take(
		_toInfo.globalEndTopLeft
	) | rpl::distinct_until_changed(
	) | rpl::on_next([=](const std::optional<QPoint> &p) {
		if (p) {
			_to = parent->mapFromGlobal(*p);
		} else {
			_destroyRequests.fire({});
		}
	}, lifetime());

	_controller->session().downloaderTaskFinished(
	) | rpl::on_next([=] {
		update();
	}, lifetime());

	resize(_innerContentRect.size());

	const auto innerGeometry = maybeView()->innerGeometry();

	auto animationCallback = [=](float64 value) {
		auto resultFrom = rect();
		if (_isText) {
			const auto rtl = style::RightToLeft();
			resultFrom.moveTo(
				tdesktop_sending_controller_text_x(
					rtl ? rect::right(_from) : _from.left(),
					rtl ? resultFrom.width() : 0,
					rtl),
				_from.y());
			// Calculating relative values for all possible cases
			// is too complex, so we manually set the position
			// for the simplest case.
			resultFrom.translate(st::messageSendingAnimationTextFromOffset);
		} else {
			resultFrom.moveCenter(_from.center());
		}

		const auto resultTo = _isText
			? _to + innerGeometry.topLeft()
			: _to + innerGeometry.topLeft() + _innerContentRect.topLeft();
		const auto xEase = anim::easeOutQuint(1.0, value);
		const auto x = anim::interpolate(resultFrom.x(), resultTo.x(), xEase);
		const auto y = anim::interpolate(resultFrom.y(), resultTo.y(), value);
		if (!_isText) {
			// Text-only messages are drawing only in _bubble.widget.
			moveToLeft(x, y);
			update();
		} else {
			setUpdatesEnabled(false);
		}

		if (tdesktop_sending_controller_create_overlay(
				value,
				kSurroundingProgress,
				_isText)
			&& !_surrounding
			&& !_bubble.widget) {
			const auto currentView = maybeView();
			if (!checkView(currentView)) {
				return;
			}
			if (_isText || currentView->hasBubble()) {
				createBubble();
			} else {
				createSurrounding();
			}
		}
		if (_surrounding) {
			_surrounding->moveToLeft(
				x - _innerContentRect.x(),
				y - _innerContentRect.y());
		}
		if (_bubble.widget) {
			_bubble.widget->moveToLeft(
				x - _bubble.offsetFromContent.x(),
				y - _bubble.offsetFromContent.y());
		}

		if (value == 1.) {
			const auto currentView = maybeView();
			if (!checkView(currentView)) {
				return;
			}
			const auto controller = _controller;
			_destroyRequests.fire({});
			controller->session().data().requestViewRepaint(currentView);
		}
	};
	animationCallback(0.);
	_animation.start(
		std::move(animationCallback),
		0.,
		1.,
		st::itemRevealDuration,
		anim::easeOutQuint);
}

HistoryView::Element *Content::maybeView() const {
	return _toInfo.view();
}

bool Content::checkView(HistoryView::Element *currentView) const {
	if (!currentView) {
		_destroyRequests.fire({});
		return false;
	}
	return true;
}

void Content::paintEvent(QPaintEvent *e) {
	const auto progress = _animation.value(_animation.animating() ? 0. : 1.);

	if (!_crop) {
		Painter p(this);
		p.fillRect(e->rect(), Qt::transparent);
		drawContent(p, progress);
	} else {
		// Use QImage to make CompositionMode_Clear work.
		auto image = QImage(
			size() * style::DevicePixelRatio(),
			QImage::Format_ARGB32_Premultiplied);
		image.setDevicePixelRatio(style::DevicePixelRatio());
		image.fill(Qt::transparent);

		const auto scaledFromSize = _from.size().scaled(
			_innerContentRect.size(),
			Qt::KeepAspectRatio);
		const auto cropW = tdesktop_sending_controller_crop(
			_innerContentRect.width(),
			scaledFromSize.width(),
			progress,
			kSurroundingProgress);

		{
			Painter p(&image);
			drawContent(p, progress);
			p.setCompositionMode(QPainter::CompositionMode_Clear);
			p.fillRect(
				QRect(0, 0, cropW, _innerContentRect.height()),
				Qt::black);
			p.fillRect(
				QRect(
					_innerContentRect.width() - cropW,
					0,
					cropW,
					_innerContentRect.height()),
				Qt::black);
		}

		auto p = QPainter(this);
		p.drawImage(QPoint(), std::move(image));
	}
}

void Content::drawContent(Painter &p, float64 progress) const {
	const auto scale = anim::interpolateF(_minScale, 1., progress);

	p.translate(
		tdesktop_sending_controller_scale_offset(
			width(), _minScale, 1. - progress),
		tdesktop_sending_controller_scale_offset(
			height(), _minScale, 1. - progress));
	p.scale(scale, scale);

	const auto currentView = maybeView();
	if (!checkView(currentView)) {
		return;
	}

	auto context = _toInfo.paintContext();
	context.skipDrawingParts = Context::SkipDrawingParts::Surrounding;
	context.outbg = currentView->hasOutLayout();
	p.translate(-_innerContentRect.topLeft());
	currentView->media()->draw(p, context);
}

rpl::producer<> Content::destroyRequests() const {
	return _destroyRequests.events();
}

void Content::createSurrounding() {
	_surrounding = base::make_unique_q<Ui::RpWidget>(parentWidget());
	_surrounding->setAttribute(Qt::WA_TransparentForMouseEvents);

	const auto currentView = maybeView();
	if (!checkView(currentView)) {
		return;
	}
	const auto surroundingSize = currentView->innerGeometry().size();
	const auto offset = _innerContentRect.topLeft();

	_surrounding->resize(surroundingSize);
	_surrounding->show();

	// Do not raise.
	_surrounding->stackUnder(this);
	stackUnder(_surrounding.get());

	_surrounding->paintRequest(
	) | rpl::on_next([=, size = surroundingSize](const QRect &r) {
		Painter p(_surrounding);

		p.fillRect(r, Qt::transparent);

		const auto progress = _animation.value(0.);
		const auto revProgress = 1. - progress;

		const auto alpha = tdesktop_sending_controller_alpha(
			progress, kSurroundingProgress);
		p.setOpacity(alpha);

		const auto scale = anim::interpolateF(_minScale, 1., progress);

		p.translate(
			tdesktop_sending_controller_scale_offset(
				size.width() + offset.x(), _minScale, revProgress),
			tdesktop_sending_controller_scale_offset(
				size.height() + offset.y(), _minScale, revProgress));
		p.scale(scale, scale);

		const auto currentView = maybeView();
		if (!checkView(currentView)) {
			return;
		}

		auto context = _toInfo.paintContext();
		context.skipDrawingParts = Context::SkipDrawingParts::Content;
		context.outbg = currentView->hasOutLayout();

		currentView->media()->draw(p, context);
	}, _surrounding->lifetime());
}

void Content::createBubble() {
	_bubble.widget = base::make_unique_q<Ui::RpWidget>(parentWidget());
	_bubble.widget->setAttribute(Qt::WA_TransparentForMouseEvents);

	const auto currentView = maybeView();
	if (!checkView(currentView)) {
		return;
	}
	const auto innerGeometry = currentView->innerGeometry();

	const auto tailWidth = st::historyBubbleTailOutLeft.width();
	_bubble.offsetFromContent = QPoint(
		(currentView->hasOutLayout()
			&& (currentView->delegate()->elementChatMode()
				!= HistoryView::ElementChatMode::Wide))
			? 0
			: tailWidth,
		innerGeometry.y());

	const auto scaleOffset = QPoint(0, innerGeometry.y());
	const auto paintOffsetLeft = innerGeometry.x()
		- _bubble.offsetFromContent.x();

	const auto hasCommentsButton = currentView->data()->repliesAreComments()
		|| currentView->data()->externalReply();
	_bubble.widget->resize(innerGeometry.size()
		+ QSize(
			(currentView->hasOutLayout() ? tailWidth : 0)
				+ (_isText && currentView->data()->isPost()
					? rect::m::sum::h(st::msgPadding)
						+ st::historyFastShareSize
					: 0),
			(hasCommentsButton || _isText) ? innerGeometry.y() : 0));
	_bubble.widget->show();

	_bubble.widget->stackUnder(this);

	_bubble.widget->paintRequest(
	) | rpl::on_next([=, raw = _bubble.widget.get()](const QRect &r) {
		auto p = Painter(raw);

		p.fillRect(r, Qt::transparent);

		const auto progress = _animation.value(0.);
		const auto revProgress = 1. - progress;

		const auto alpha = tdesktop_sending_controller_alpha(
			progress, _isText ? 0. : kSurroundingProgress);
		p.setOpacity(alpha);

		const auto scale = anim::interpolateF(_minScale, 1., progress);

		p.translate(
			tdesktop_sending_controller_scale_offset(
				width() + scaleOffset.x(), _minScale, revProgress),
			tdesktop_sending_controller_scale_offset(
				height() + scaleOffset.y(), _minScale, revProgress));
		p.scale(scale, scale);

		const auto currentView = maybeView();
		if (!checkView(currentView)) {
			return;
		}

		auto context = _toInfo.paintContext();
		context.skipDrawingParts = Context::SkipDrawingParts::Content;
		context.outbg = currentView->hasOutLayout();

		const auto limit = context.viewport.height() - raw->height();
		const auto interpolated = anim::interpolate(
			_from.y(), _to.y(), progress);
		const auto bottom = tdesktop_sending_controller_bubble_bottom(
			interpolated, limit, raw->height());
		context.translate(paintOffsetLeft, -context.viewport.y() - bottom);
		p.translate(-paintOffsetLeft, 0);

		currentView->draw(p, context);
		if (_isText) {
			p.setOpacity(1.);
			p.setClipRect(QRect(0, 0, 0, 0));
			context.skipDrawingParts = Context::SkipDrawingParts::Bubble;
			currentView->draw(p, context);
		}
	}, _bubble.widget->lifetime());
}

[[nodiscard]] MessageSendingAnimationController::SendingInfoTo TrackTarget(
		MessageSendingAnimationController::SendingTarget &&target) {
	const auto globalTopLeft = std::move(target.globalTopLeft);
	auto globalEndTopLeft = rpl::duplicate(
		target.changes
	) | rpl::map([=] {
		return globalTopLeft(false);
	});
	auto globalLiveTopLeft = rpl::merge(
		std::move(target.changes),
		std::move(target.revealChanges)
	) | rpl::map([=] {
		return globalTopLeft(true);
	});
	return {
		.globalEndTopLeft = std::move(globalEndTopLeft),
		.globalLiveTopLeft = std::move(globalLiveTopLeft),
		.view = std::move(target.view),
		.paintContext = std::move(target.paintContext),
	};
}

} // namespace

MessageSendingAnimationController::MessageSendingAnimationController(
	not_null<Window::SessionController*> controller)
: _controller(controller) {
	subscribeToDestructions();

	_controller->session().data().newItemAdded(
	) | rpl::on_next([=](not_null<HistoryItem*> item) {
		const auto i = _itemSendPending.find(item->id);
		if (HasPendingText(
				(i == end(_itemSendPending)) ? nullptr : &i->second.from)) {
			i->second.snapshot = ShowSendingFieldText(
				_controller->content(),
				*i->second.from.fieldText);
		}
	}, _lifetime);
}

void MessageSendingAnimationController::subscribeToDestructions() {
	_controller->session().data().itemIdChanged(
	) | rpl::on_next([=](Data::Session::IdChange change) {
		_itemSendPending.remove(change.oldId);
	}, _lifetime);

	_controller->session().data().itemRemoved(
	) | rpl::on_next([=](not_null<const HistoryItem*> item) {
		_itemSendPending.remove(item->id);
		_processing.remove(item);
	}, _lifetime);
}

void MessageSendingAnimationController::appendSending(
		MessageSendingAnimationFrom from) {
	if (anim::Disabled()) {
		return;
	}
	if (from.localId) {
		_itemSendPending[*from.localId].from = std::move(from);
	}
}

auto MessageSendingAnimationController::startAnimation(
		SendingTarget &&target,
		bool textFlightOnly)
-> std::optional<MessageSendingReveal> {
	if (tdesktop_sending_controller_blocked(
			anim::Disabled(),
			[](const void *) {
				return PowerSaving::On(PowerSaving::Flag::kChatEffects);
			})) {
		dropPendingSnapshot(target.view()->data());
		return std::nullopt;
	}
	auto to = TrackTarget(std::move(target));
	const auto container = _controller->content();
	const auto view = to.view();
	const auto item = view->data();

	const auto it = _itemSendPending.find(item->fullId().msg);
	if (it == end(_itemSendPending)) {
		return std::nullopt;
	}
	// The snapshot lives until return, so the text never blinks out.
	auto [from, snapshot] = std::move(it->second);
	_itemSendPending.erase(it);

	if (tdesktop_sending_controller_skip_emoji(
			bool(view->isolatedEmoji()),
			view,
			[](const void *raw) {
				return bool(static_cast<const HistoryView::Element*>(raw)
					->onlyCustomEmoji());
			})) {
		return std::nullopt;
	}

	auto prepared = from.fieldText
		? MessageSendingTextFlight::Prepare(*from.fieldText, to)
		: MessageSendingTextFlight::Preparation(v::null);
	const auto ready = std::get_if<MessageSendingTextFlight::Prepared>(
		&prepared);
	const auto launch = tdesktop_sending_controller_launch(
		ready != nullptr,
		textFlightOnly,
		!ready && !textFlightOnly
			&& v::is<MessageSendingTextFlight::Refused>(prepared));
	if (launch == Launch::TextFlight) {
		auto flight = base::make_unique_q<MessageSendingTextFlight>(
			container,
			std::move(*ready),
			std::move(to));

		flight->destroyRequests(
		) | rpl::on_next([=] {
			_processing.erase(item);
		}, flight->lifetime());

		auto reveal = flight->reveal();
		_processing.emplace(item, std::move(flight));
		return reveal;
	} else if (launch == Launch::Skip) {
		return std::nullopt;
	}

	auto content = base::make_unique_q<Content>(
		container,
		_controller,
		std::move(from),
		std::move(to));

	content->destroyRequests(
	) | rpl::on_next([=] {
		_processing.erase(item);
	}, content->lifetime());

	_processing.emplace(item, std::move(content));
	return std::nullopt;
}

bool MessageSendingAnimationController::hasAnimatedMessage(
		not_null<HistoryItem*> item) const {
	return _processing.contains(item);
}

void MessageSendingAnimationController::startPendingTextFlights(
		const std::vector<not_null<HistoryView::Element*>> &views,
		Fn<void(not_null<HistoryItem*>)> start) {
	for (const auto &view : views) {
		const auto item = view->data();
		const auto i = _itemSendPending.find(item->id);
		if (HasPendingText(
				(i == end(_itemSendPending)) ? nullptr : &i->second.from)) {
			start(item);
		}
	}
}

void MessageSendingAnimationController::dropPendingSnapshot(
		not_null<HistoryItem*> item) {
	const auto i = _itemSendPending.find(item->id);
	if (i != end(_itemSendPending)) {
		i->second.from.fieldText = std::nullopt;
		i->second.snapshot = nullptr;
	}
}

void MessageSendingAnimationController::clear() {
	_itemSendPending.clear();
	_processing.clear();
}

bool MessageSendingAnimationController::checkExpectedType(
		not_null<HistoryItem*> item) {
	const auto it = _itemSendPending.find(item->id);
	if (it == end(_itemSendPending)) {
		return false;
	}
	if (tdesktop_sending_controller_expected(
			MediaKind(it->second.from.type),
			item.get(),
			[](const void *raw) {
				return static_cast<const HistoryItem*>(raw)->emptyText();
			},
			[](const void *raw, SendingMedia kind) {
				const auto media = static_cast<const HistoryItem*>(raw)->media();
				if (kind == SendingMedia::Text) {
					return !media;
				}
				const auto document = media ? media->document() : nullptr;
				return document && ((kind == SendingMedia::Gif)
					? document->isGifv()
					: bool(document->sticker()));
			})) {
		return true;
	}
	_itemSendPending.erase(it);
	return false;
}

} // namespace Ui
