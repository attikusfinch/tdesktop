/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/effects/message_sending_history.h"

#include "ui/effects/message_sending_controller_rust.h"

#include "history/view/history_view_element.h"
#include "history/history_item.h"

#include "styles/style_window.h"

namespace Ui {
namespace {

using namespace MessageSendingControllerRust;

[[nodiscard]] int RevealHeightAt(
		const ItemRevealAnimation &reveal,
		float64 progress) {
	return reveal.compute
		? reveal.compute(reveal.height, reveal.lift, progress)
		: anim::interpolate(reveal.height, 0, progress);
}

} // namespace

int ItemRevealAnimation::current() const {
	return RevealHeightAt(*this, animation.value(1.));
}

int ItemRevealLift::revealHeight() const {
	return tdesktop_sending_controller_held(lift);
}

bool TooWideForTextSending(
		HistoryView::ElementChatMode mode,
		int width,
		not_null<HistoryItem*> item) {
	const auto defaultMode = (mode == HistoryView::ElementChatMode::Default);
	return tdesktop_sending_controller_too_wide(
		defaultMode,
		width,
		defaultMode ? st::columnMaximalWidthLeft : 0,
		item.get(),
		[](const void *raw) {
			return static_cast<const HistoryItem*>(raw)->media() != nullptr;
		});
}

int StartItemReveal(
		ItemRevealAnimation &reveal,
		int height,
		Fn<int(int height, int lift, float64 progress)> compute,
		ItemRevealLift *pending,
		const HistoryItem *item) {
	reveal.compute = std::move(compute);
	reveal.height = height;
	reveal.lift = 0;
	if (!pending || !item || pending->item != item) {
		return RevealHeightAt(reveal, 0.);
	}
	const auto plan = tdesktop_sending_controller_reveal_start(
		pending->lift,
		bool(reveal.compute));
	reveal.lift = plan.lift;
	*pending = {};
	return RevealHeightAt(reveal, 0.) - plan.held;
}

bool LiftItemReveal(
		ItemRevealAnimation *reveal,
		ItemRevealLift *pending,
		not_null<const HistoryItem*> item,
		int lift) {
	switch (tdesktop_sending_controller_lift(
			lift,
			reveal != nullptr,
			lift > 0 && reveal && reveal->compute,
			pending != nullptr)) {
	case Lift::Active:
		reveal->lift = tdesktop_sending_controller_add_lift(reveal->lift, lift);
		return true;
	case Lift::Pending:
		*pending = { .item = item.get(), .lift = lift };
		return true;
	case Lift::Ignore:
		return false;
	}
	Unexpected("Reveal lift action.");
}

int ReleaseItemRevealLift(ItemRevealLift &pending) {
	return base::take(pending).lift;
}

} // namespace Ui
