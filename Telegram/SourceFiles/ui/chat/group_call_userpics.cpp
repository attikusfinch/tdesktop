/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/chat/group_call_userpics.h"

#include "ui/chat/group_call_userpics_bridge.h"

#include "base/random.h"
#include "ui/paint/blobs.h"
#include "ui/painter.h"
#include "ui/power_saving.h"

#include "styles/style_chat.h"
#include "styles/style_chat_helpers.h"

namespace Ui {
namespace {

using namespace GroupCallUserpicsBridge;

constexpr auto kDuration = 160;
constexpr auto kWideScale = 5;

constexpr auto kLevelDuration = 100. + 500. * 0.23;
constexpr auto kBlobScale = 0.605;
constexpr auto kMinorBlobFactor = 0.9f;
constexpr auto kMaxLevel = 1.;
constexpr auto kSendRandomLevelInterval = crl::time(100);

auto Blobs()->std::array<Ui::Paint::Blobs::BlobData, 2> {
	return { {
		{
			.segmentsCount = 6,
			.minScale = kBlobScale * kMinorBlobFactor,
			.minRadius = st::historyGroupCallBlobMinRadius * kMinorBlobFactor,
			.maxRadius = st::historyGroupCallBlobMaxRadius * kMinorBlobFactor,
			.speedScale = 1.,
			.alpha = .5,
		},
		{
			.segmentsCount = 8,
			.minScale = kBlobScale,
			.minRadius = (float)st::historyGroupCallBlobMinRadius,
			.maxRadius = (float)st::historyGroupCallBlobMaxRadius,
			.speedScale = 1.,
			.alpha = .2,
		},
	} };
}

} // namespace

struct GroupCallUserpics::BlobsAnimation {
	BlobsAnimation(
		std::vector<Ui::Paint::Blobs::BlobData> blobDatas,
		float levelDuration,
		float maxLevel)
	: blobs(std::move(blobDatas), levelDuration, maxLevel) {
	}

	Ui::Paint::Blobs blobs;
	crl::time lastTime = 0;
	crl::time lastSpeakingUpdateTime = 0;
	float64 enter = 0.;
};

struct GroupCallUserpics::Userpic {
	User data;
	std::pair<uint64, uint64> cacheKey;
	crl::time speakingStarted = 0;
	QImage cache;
	Animations::Simple leftAnimation;
	Animations::Simple shownAnimation;
	std::unique_ptr<BlobsAnimation> blobsAnimation;
	int left = 0;
	bool positionInited = false;
	bool topMost = false;
	bool hiding = false;
	bool cacheMasked = false;
};

GroupCallUserpics::GroupCallUserpics(
	const style::GroupCallUserpics &st,
	rpl::producer<bool> &&hideBlobs,
	Fn<void()> repaint)
: _st(st)
, _randomSpeakingTimer([=] { sendRandomLevels(); })
, _repaint(std::move(repaint)) {
	_maxWidth = tdesktop_group_call_userpics_max_width(_st.size, _st.shift);

	style::PaletteChanged(
	) | rpl::on_next([=] {
		for (auto &userpic : _list) {
			userpic.cache = QImage();
		}
	}, lifetime());

	_speakingAnimation.init([=](crl::time now) {
		if (tdesktop_group_call_userpics_stop_speaking(
				_speakingAnimationHideLastTime, now)) {
			_speakingAnimation.stop();
		}
		for (auto &userpic : _list) {
			if (const auto blobs = userpic.blobsAnimation.get()) {
				blobs->blobs.updateLevel(now - blobs->lastTime);
				blobs->lastTime = now;
			}
		}
		if (const auto onstack = _repaint) {
			onstack();
		}
	});

	rpl::combine(
		PowerSaving::OnValue(PowerSaving::kCalls),
		std::move(hideBlobs)
	) | rpl::on_next([=](bool disabled, bool deactivated) {
		const auto hide = disabled || deactivated;

		const auto last = _speakingAnimationHideLastTime;
		const auto decision = tdesktop_group_call_userpics_speaking(
			hide,
			_speakingAnimation.animating(),
			last,
			(hide && !last) ? crl::now() : 0);
		_speakingAnimationHideLastTime = decision.hideSince;
		_skipLevelUpdate = hide;
		for (auto &userpic : _list) {
			if (const auto blobs = userpic.blobsAnimation.get()) {
				blobs->blobs.setLevel(0.);
			}
		}
		if (decision.start) {
			_speakingAnimation.start();
		}
		_skipLevelUpdate = hide;
	}, lifetime());
}

GroupCallUserpics::~GroupCallUserpics() = default;

void GroupCallUserpics::paint(QPainter &p, int x, int y, int size) {
	const auto factor = style::DevicePixelRatio();
	for (auto &userpic : ranges::views::reverse(_list)) {
		const auto shown = userpic.shownAnimation.value(
			userpic.hiding ? 0. : 1.);
		if (shown == 0.) {
			continue;
		}
		validateCache(userpic);
		p.setOpacity(shown);
		const auto left = x + userpic.leftAnimation.value(userpic.left);
		const auto blobs = userpic.blobsAnimation.get();
		const auto scale = tdesktop_group_call_userpics_scale(
			shown,
			blobs != nullptr,
			blobs ? blobs->blobs.currentLevel() : 0.,
			_speakingAnimationHideLastTime != 0);
		if (blobs) {
			auto hq = PainterHighQualityEnabler(p);

			const auto shift = QPointF(left + size / 2., y + size / 2.);
			p.translate(shift);
			blobs->blobs.paint(p, st::windowActiveTextFg);
			p.translate(-shift);
			p.setOpacity(1.);
		}
		if (std::abs(scale - 1.) < 0.001) {
			const auto skip = ((kWideScale - 1) / 2) * size * factor;
			p.drawImage(
				QRect(left, y, size, size),
				userpic.cache,
				QRect(skip, skip, size * factor, size * factor));
		} else {
			auto hq = PainterHighQualityEnabler(p);

			auto target = QRect(
				left + (1 - kWideScale) / 2 * size,
				y + (1 - kWideScale) / 2 * size,
				kWideScale * size,
				kWideScale * size);
			auto shrink = anim::interpolate(
				(1 - kWideScale) / 2 * size,
				0,
				scale);
			auto margins = QMargins(shrink, shrink, shrink, shrink);
			p.drawImage(target.marginsAdded(margins), userpic.cache);
		}
	}
	p.setOpacity(1.);

	const auto hidden = [](const Userpic &userpic) {
		return tdesktop_group_call_userpics_remove(
			userpic.hiding, userpic.shownAnimation.animating());
	};
	_list.erase(ranges::remove_if(_list, hidden), end(_list));
}

int GroupCallUserpics::maxWidth() const {
	return _maxWidth;
}

rpl::producer<int> GroupCallUserpics::widthValue() const {
	return _width.value();
}

bool GroupCallUserpics::needCacheRefresh(Userpic &userpic) {
	return tdesktop_group_call_userpics_refresh(
		userpic.cache.isNull(),
		userpic.hiding,
		userpic.cacheKey != userpic.data.userpicKey,
		userpic.cacheMasked,
		userpic.topMost,
		userpic.leftAnimation.animating());
}

void GroupCallUserpics::ensureBlobsAnimation(Userpic &userpic) {
	if (userpic.blobsAnimation) {
		return;
	}
	userpic.blobsAnimation = std::make_unique<BlobsAnimation>(
		Blobs() | ranges::to_vector,
		kLevelDuration,
		kMaxLevel);
	userpic.blobsAnimation->lastTime = crl::now();
}

void GroupCallUserpics::sendRandomLevels() {
	for (auto &userpic : _list) {
		const auto blobs = userpic.blobsAnimation.get();
		if (const auto range = tdesktop_group_call_userpics_random_range(
				_skipLevelUpdate, blobs != nullptr)) {
			const auto index = base::RandomIndex(range);
			blobs->blobs.setLevel(tdesktop_group_call_userpics_random_level(
				index));
		}
	}
}

void GroupCallUserpics::validateCache(Userpic &userpic) {
	if (!needCacheRefresh(userpic)) {
		return;
	}
	const auto factor = style::DevicePixelRatio();
	const auto size = _st.size;
	const auto shift = _st.shift;
	const auto full = QSize(size, size) * kWideScale * factor;
	if (userpic.cache.isNull()) {
		userpic.cache = QImage(full, QImage::Format_ARGB32_Premultiplied);
		userpic.cache.setDevicePixelRatio(factor);
	}
	userpic.cacheKey = userpic.data.userpicKey;
	userpic.cacheMasked = !userpic.topMost;
	userpic.cache.fill(Qt::transparent);
	{
		auto p = QPainter(&userpic.cache);
		const auto skip = (kWideScale - 1) / 2 * size;
		p.drawImage(QRect(skip, skip, size, size), userpic.data.userpic);

		if (userpic.cacheMasked) {
			auto hq = PainterHighQualityEnabler(p);
			auto pen = QPen(Qt::transparent);
			pen.setWidth(_st.stroke);
			p.setCompositionMode(QPainter::CompositionMode_Source);
			p.setBrush(Qt::transparent);
			p.setPen(pen);
			p.drawEllipse(skip - size + shift, skip, size, size);
		}
	}
}

void GroupCallUserpics::update(
		const std::vector<GroupCallUser> &users,
		bool visible) {
	auto current = std::vector<Participant>();
	current.reserve(_list.size());
	for (const auto &userpic : _list) {
		current.push_back({
			userpic.data.id, userpic.data.speaking, userpic.hiding });
	}
	auto incoming = std::vector<Participant>();
	incoming.reserve(users.size());
	for (const auto &user : users) {
		incoming.push_back({ user.id, user.speaking, false });
	}
	auto updates = std::vector<Update>(users.size());
	auto states = std::vector<State>(_list.size() + users.size());
	const auto plan = tdesktop_group_call_userpics_update(
		current.data(), current.size(),
		incoming.data(), incoming.size(),
		updates.data(), states.data());

	for (auto index = std::size_t(0); index != users.size(); ++index) {
		const auto &step = updates[index];
		const auto &user = users[index];
		if (step.from == _list.size()) {
			_list.push_back(Userpic{ user });
			toggle(_list.back(), true);
			continue;
		}
		auto &userpic = _list[step.from];
		if (step.show) {
			toggle(userpic, true);
		}
		userpic.data = user;
		if (step.from != step.to) {
			const auto begin = _list.begin();
			ranges::rotate(begin + step.from, begin + step.from + 1,
				begin + step.to + 1);
		}
	}

	for (auto index = std::size_t(0); index != plan.count; ++index) {
		auto &userpic = _list[index];
		const auto &state = states[index];
		if (state.speaking) {
			ensureBlobsAnimation(userpic);
		} else {
			userpic.blobsAnimation = nullptr;
		}
		if (state.hide) {
			toggle(userpic, false);
		}
		userpic.topMost = state.topMost;
	}
	if (plan.topMost != plan.count && plan.topMost != 0) {
		const auto begin = _list.begin();
		std::rotate(begin, begin + plan.topMost, begin + plan.topMost + 1);
	}
	updatePositions();

	switch (tdesktop_group_call_userpics_timer(
			plan.hasBlobs, _randomSpeakingTimer.isActive())) {
	case TimerAction::Stop:
		_randomSpeakingTimer.cancel();
		_speakingAnimation.stop();
		break;
	case TimerAction::Start:
		_randomSpeakingTimer.callEach(kSendRandomLevelInterval);
		_speakingAnimation.start();
		break;
	case TimerAction::Keep:
		break;
	}

	if (visible) {
		recountAndRepaint();
	} else {
		finishAnimating();
	}
}

void GroupCallUserpics::finishAnimating() {
	for (auto &userpic : _list) {
		userpic.shownAnimation.stop();
		userpic.leftAnimation.stop();
	}
	recountAndRepaint();
}

void GroupCallUserpics::toggle(Userpic &userpic, bool shown) {
	const auto decision = tdesktop_group_call_userpics_visibility(
		userpic.hiding, userpic.shownAnimation.animating(), shown);
	if (!decision.start) {
		return;
	}
	userpic.hiding = !shown;
	userpic.shownAnimation.start(
		[=] { recountAndRepaint(); },
		decision.from,
		decision.to,
		kDuration);
}

void GroupCallUserpics::updatePositions() {
	const auto shownCount = ranges::count(_list, false, &Userpic::hiding);
	if (!shownCount) {
		return;
	}
	const auto single = _st.size;
	const auto shift = _st.shift;
	const auto left = tdesktop_group_call_userpics_first_left(
		single,
		shift,
		shownCount,
		bool(_st.align & Qt::AlignLeft),
		bool(_st.align & Qt::AlignHCenter));
	auto index = 0;
	for (auto &userpic : _list) {
		if (userpic.hiding) {
			continue;
		}
		const auto position = tdesktop_group_call_userpics_position(
			left, single - shift, index++, userpic.positionInited, userpic.left);
		if (position.animate) {
			userpic.leftAnimation.start(
				_repaint,
				userpic.left,
				position.left,
				kDuration);
		}
		userpic.positionInited = true;
		userpic.left = position.left;
	}
}

void GroupCallUserpics::recountAndRepaint() {
	auto width = 0;
	auto maxShown = 0.;
	for (const auto &userpic : _list) {
		const auto shown = userpic.shownAnimation.value(
			userpic.hiding ? 0. : 1.);
		if (shown > maxShown) {
			maxShown = shown;
		}
		width += anim::interpolate(0, _st.size - _st.shift, shown);
	}
	_width = width + anim::interpolate(0, _st.shift, maxShown);
	if (_repaint) {
		_repaint();
	}
}

} // namespace Ui
