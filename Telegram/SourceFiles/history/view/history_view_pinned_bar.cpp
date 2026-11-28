/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "history/view/history_view_pinned_bar.h"

#include "history/view/pinned_bar_bridge.h"

#include "api/api_bot.h"
#include "apiwrap.h"
#include "base/weak_ptr.h"
#include "core/click_handler_types.h"
#include "core/ui_integration.h"
#include "data/data_changes.h"
#include "data/data_poll.h"
#include "data/data_session.h"
#include "data/data_web_page.h"
#include "history/view/history_view_pinned_tracker.h"
#include "history/view/history_view_reply.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_components.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "ui/effects/spoiler_mess.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/basic_click_handlers.h"
#include "ui/dynamic_image.h"
#include "ui/power_saving.h"

#include "styles/style_chat_helpers.h"

namespace HistoryView {
namespace {

using namespace PinnedBarBridge;

[[nodiscard]] bool IsCallPage(WebPageType type) {
	return tdesktop_pinned_bar_call_page(
		static_cast<std::uint8_t>(type),
		static_cast<std::uint8_t>(WebPageType::VoiceChat),
		static_cast<std::uint8_t>(WebPageType::Livestream),
		static_cast<std::uint8_t>(WebPageType::ConferenceCall));
}

template <typename Callback>
bool RunProbe(void *context) {
	return (*static_cast<Callback*>(context))();
}

[[nodiscard]] Ui::MessageBarContent ContentWithoutPreview(
		not_null<HistoryItem*> item,
		Fn<void()> repaint) {
	return Ui::MessageBarContent{
		.text = item->inReplyText(),
		.context = Core::TextContext({
			.session = &item->history()->session(),
			.repaint = std::move(repaint),
		}),
	};
}

class PreviewImage final : public Ui::DynamicImage {
public:
	PreviewImage(QImage source, bool spoiler);

	std::shared_ptr<Ui::DynamicImage> clone() override;
	QImage image(int size) override;
	void subscribeToUpdates(Fn<void()> callback) override;

private:
	QImage _source;
	QPixmap _pixmap;
	QImage _frame;
	QImage _spoilerCache;
	std::unique_ptr<Ui::SpoilerAnimation> _spoiler;
	bool _spoilered = false;

};

PreviewImage::PreviewImage(QImage source, bool spoiler)
: _source(std::move(source))
, _pixmap(QPixmap::fromImage(_source, Qt::ColorOnly))
, _spoilered(spoiler) {
}

std::shared_ptr<Ui::DynamicImage> PreviewImage::clone() {
	return std::make_shared<PreviewImage>(_source, _spoilered);
}

void PreviewImage::subscribeToUpdates(Fn<void()> callback) {
	if (!tdesktop_pinned_bar_animate_spoiler(bool(callback), _spoilered)) {
		_spoiler = nullptr;
	} else {
		_spoiler = std::make_unique<Ui::SpoilerAnimation>(
			std::move(callback));
	}
}

QImage PreviewImage::image(int size) {
	const auto ratio = style::DevicePixelRatio();
	const auto full = QSize(size, size) * ratio;
	const auto to = QRect(0, 0, size, size);
	if (_frame.size() != full) {
		_frame = QImage(full, QImage::Format_ARGB32_Premultiplied);
		_frame.setDevicePixelRatio(ratio);
	}
	_frame.fill(Qt::transparent);
	auto p = QPainter(&_frame);
	p.drawPixmap(to, _pixmap);
	if (_spoiler) {
		FillPreviewSpoiler(
			p,
			to,
			_pixmap,
			Ui::DefaultImageSpoiler().frame(_spoiler->index(
				crl::now(),
				On(PowerSaving::kChatSpoiler))),
			_spoilerCache);
	}
	p.end();
	return _frame;
}

[[nodiscard]] Ui::MessageBarContent ContentWithPreview(
		not_null<HistoryItem*> item,
		Image *preview,
		bool spoiler,
		Fn<void()> repaint) {
	auto result = ContentWithoutPreview(item, repaint);
	const auto kind = tdesktop_pinned_bar_preview_image(preview != nullptr, spoiler);
	result.preview = std::make_shared<PreviewImage>(
		(kind == ImageKind::Placeholder
			? QImage()
			: Images::Round(preview->original(), ImageRoundRadius::Small)),
		kind == ImageKind::Spoiler);
	return result;
}

[[nodiscard]] rpl::producer<Ui::MessageBarContent> ContentByItem(
		not_null<HistoryItem*> item,
		Fn<void()> repaint) {
	const auto changes = &item->history()->session().changes();
	return rpl::make_producer<Ui::MessageBarContent>([=](auto consumer) {
		auto lifetime = rpl::lifetime();
		const auto itemLifetime = lifetime.make_state<rpl::lifetime>();
		changes->messageUpdates(
			item,
			Data::MessageUpdate::Flag::Destroyed
		) | rpl::on_next([=] {
			itemLifetime->destroy();
		}, *itemLifetime);
		changes->messageFlagsValue(
			item,
			Data::MessageUpdate::Flag::Edited
		) | rpl::map([=]() -> rpl::producer<Ui::MessageBarContent> {
			const auto media = item->media();
			auto hasReplyPreview = [&] { return media->hasReplyPreview(); };
			if (!tdesktop_pinned_bar_preview_available(
					media != nullptr,
					&hasReplyPreview,
					RunProbe<decltype(hasReplyPreview)>)) {
				return rpl::single(ContentWithoutPreview(item, repaint));
			}
			// Media resets free the old object before any Edited is sent.
			const auto owned = [=] {
				return (item->media() == media);
			};
			const auto fullLoaded = tdesktop_pinned_bar_full_load_level();
			const auto loadedLevel = [=] {
				const auto current = item->media();
				auto reads = std::pair{
					[&] { return current->replyPreview() != nullptr; },
					[&] { return current->replyPreviewLoaded(); },
				};
				using Reads = decltype(reads);
				return tdesktop_pinned_bar_load_level(
					&reads,
					[](void *context) {
						return static_cast<Reads*>(context)->first();
					},
					[](void *context) {
						return static_cast<Reads*>(context)->second();
					});
			};
			return rpl::single(
				loadedLevel()
			) | rpl::then(
				item->history()->session().downloaderTaskFinished(
				) | rpl::take_while(owned) | rpl::map(loadedLevel)
			) | rpl::distinct_until_changed(
			) | rpl::take_while([=](int loadLevel) {
				return loadLevel < fullLoaded;
			}) | rpl::then(
				rpl::single(fullLoaded)
			) | rpl::take_while(owned) | rpl::map([=] {
				const auto current = item->media();
				return ContentWithPreview(
					item,
					current->replyPreview(),
					current->hasSpoilerForPreview(),
					repaint);
			});
		}) | rpl::flatten_latest(
		) | rpl::on_next([=](Ui::MessageBarContent &&value) {
			consumer.put_next(std::move(value));
		}, *itemLifetime);
		return lifetime;
	});
}

[[nodiscard]] rpl::producer<Ui::MessageBarContent> ContentByItemId(
		not_null<Main::Session*> session,
		FullMsgId id,
		Fn<void()> repaint,
		bool alreadyLoaded = false) {
	auto item = static_cast<HistoryItem*>(nullptr);
	auto findMessage = [&] {
		item = session->data().message(id);
		return item != nullptr;
	};
	switch (tdesktop_pinned_bar_lookup(
			bool(id),
			alreadyLoaded,
			&findMessage,
			RunProbe<decltype(findMessage)>)) {
	case Lookup::Empty:
		return rpl::single(Ui::MessageBarContent());
	case Lookup::Found:
		return ContentByItem(item, repaint);
	case Lookup::Request:
		break;
	}
	auto load = rpl::make_producer<Ui::MessageBarContent>([=](auto consumer) {
		consumer.put_next(Ui::MessageBarContent{
			.text = { tr::lng_contacts_loading(tr::now) },
		});
		const auto peer = session->data().peer(id.peer);
		const auto callback = [=] { consumer.put_done(); };
		session->api().requestMessageData(peer, id.msg, callback);
		return rpl::lifetime();
	});
	return std::move(
		load
	) | rpl::then(rpl::deferred([=] {
		return ContentByItemId(session, id, repaint, true);
	}));
}

auto WithPinnedTitle(not_null<Main::Session*> session, PinnedId id) {
	return [=](Ui::MessageBarContent &&content) {
		const auto item = session->data().message(id.message);
		if (!item) {
			return std::move(content);
		}
		const auto heading = tdesktop_pinned_bar_heading(id.index, id.count);
		switch (heading.title) {
		case Title::Latest:
			content.title = tr::lng_pinned_message(tr::now);
			break;
		case Title::Previous:
			content.title = tr::lng_pinned_previous(tr::now);
			break;
		case Title::Numbered:
			content.title = tr::lng_pinned_message(tr::now)
				+ " #"
				+ QString::number(heading.number);
			break;
		}
		content.count = heading.count;
		content.index = heading.index;
		return std::move(content);
	};
}

[[nodiscard]] object_ptr<Ui::RoundButton> MakePinnedBarCustomButton(
		not_null<QWidget*> parent,
		const QString &buttonText,
		Fn<void()> clickCallback) {
	const auto &stButton = st::historyPinnedBotButton;
	const auto &stLabel = st::historyPinnedBotLabel;

	auto button = object_ptr<Ui::RoundButton>(
		parent,
		rpl::never<QString>(), // Text is handled by the inner label.
		stButton);

	const auto label = Ui::CreateChild<Ui::FlatLabel>(
		button.data(),
		buttonText,
		stLabel);

	if (label->width() > st::historyPinnedBotButtonMaxWidth) {
		label->resizeToWidth(st::historyPinnedBotButtonMaxWidth);
	}
	button->setFullWidth(label->width()
		+ stButton.padding.left()
		+ stButton.padding.right()
		+ stButton.height); // stButton.height is likely for icon spacing.

	label->moveToLeft(
		stButton.padding.left() + stButton.height / 2,
		(button->height() - label->height()) / 2);

	label->setTextColorOverride(stButton.textFg->c); // Use button's text color for label.
	label->setAttribute(Qt::WA_TransparentForMouseEvents);

	button->setFullRadius(true);
	button->setClickedCallback(std::move(clickCallback));

	return button;
}

} // namespace

rpl::producer<Ui::MessageBarContent> MessageBarContentByItemId(
		not_null<Main::Session*> session,
		FullMsgId id,
		Fn<void()> repaint) {
	return ContentByItemId(session, id, std::move(repaint));
}

rpl::producer<Ui::MessageBarContent> PinnedBarContent(
		not_null<Main::Session*> session,
		rpl::producer<PinnedId> id,
		Fn<void()> repaint) {
	return std::move(
		id
	) | rpl::distinct_until_changed(
	) | rpl::map([=](PinnedId id) {
		return ContentByItemId(
			session,
			id.message,
			repaint
		) | rpl::map(WithPinnedTitle(session, id));
	}) | rpl::flatten_latest();
}

rpl::producer<HistoryItem*> PinnedBarItemWithCustomButton(
		not_null<Main::Session*> session,
		rpl::producer<PinnedId> id) {
	return rpl::make_producer<HistoryItem*>([=,
			id = std::move(id)](auto consumer) {
		auto lifetime = rpl::lifetime();
		consumer.put_next(nullptr);

		struct State {
			bool hasCustomButton = false;
			HistoryItem *pushed = nullptr;
			base::has_weak_ptr guard;
			rpl::lifetime lifetime;
			FullMsgId resolvedId;
		};
		const auto state = lifetime.make_state<State>();

		const auto pushUnique = [=](not_null<HistoryItem*> item) {
			const auto replyMarkup = item->inlineReplyMarkup();
			const auto media = item->media();
			const auto page = media ? media->webpage() : nullptr;
			const auto possiblyHasCustomButton = replyMarkup
				|| (page && IsCallPage(page->type));
			if (!tdesktop_pinned_bar_emit_custom_button(
					state->hasCustomButton,
					possiblyHasCustomButton)) {
				return;
			}
			state->hasCustomButton = possiblyHasCustomButton;
			state->pushed = item;
			consumer.put_next(item.get());
		};

		rpl::duplicate(
			id
		) | rpl::filter([=](PinnedId current) {
			return current.message && (current.message != state->resolvedId);
		}) | rpl::on_next([=](PinnedId current) {
			const auto fullId = current.message;
			state->lifetime.destroy();
			state->resolvedId = fullId;
			invalidate_weak_ptrs(&state->guard);
			const auto had = (base::take(state->pushed) != nullptr);

			const auto messageFlag = [=](not_null<HistoryItem*> item) {
				using Update = Data::MessageUpdate;
				session->changes().messageUpdates(
					item,
					(Update::Flag::ReplyMarkup
						| Update::Flag::Edited
						| Update::Flag::Destroyed)
				) | rpl::on_next([=](const Update &update) {
					if (update.flags & Update::Flag::Destroyed) {
						state->lifetime.destroy();
						invalidate_weak_ptrs(&state->guard);
						state->hasCustomButton = false;
						state->pushed = nullptr;
						consumer.put_next(nullptr);
					} else {
						pushUnique(update.item);
					}
				}, state->lifetime);
				session->data().itemViewRefreshRequest(
				) | rpl::filter([=](not_null<const HistoryItem*> refreshed) {
					return (refreshed == item);
				}) | rpl::on_next([=] {
					pushUnique(item);
				}, state->lifetime);
				pushUnique(item);
			};
			if (const auto item = session->data().message(fullId)) {
				messageFlag(item);
			} else {
				const auto resolved = crl::guard(&state->guard, [=] {
					if (const auto item = session->data().message(fullId)) {
						messageFlag(item);
					}
				});
				session->api().requestMessageData(
					session->data().peer(fullId.peer),
					fullId.msg,
					resolved);
			}
			if (had && !state->pushed) {
				// We dropped the subscription that watched the pushed item
				// for Destroyed and nothing above replaced it, so the
				// consumer must not be left holding that pointer with nobody
				// to clear it. Resolving first means an already loaded item
				// pushes straight over it, and the bar rebuilds its right
				// button once instead of crossfading a default one in and
				// back out on every switch.
				state->hasCustomButton = false;
				consumer.put_next(nullptr);
			}
		}, lifetime);
		return lifetime;
	});
}

[[nodiscard]] object_ptr<Ui::RoundButton> CreatePinnedBarCustomButton(
		not_null<QWidget*> parent,
		HistoryItem *item,
		Fn<ClickHandlerContext(FullMsgId)> context) {
	if (!item) {
		return nullptr;
	}
	struct ButtonSource {
		HistoryItem *item;
		const HistoryMessageReplyMarkup *markup;
		QString text;
		WebPageData *page = nullptr;
	};
	auto source = ButtonSource{ item, item->inlineReplyMarkup(), {} };
	const auto kind = tdesktop_pinned_bar_custom_button(
		source.markup != nullptr,
		&source,
		[](void *context) {
			auto &source = *static_cast<ButtonSource*>(context);
			const auto &rows = source.markup->data.rows;
			if (!tdesktop_pinned_bar_single_button(
					rows.size(),
					rows.size() == 1 ? rows.front().size() : 0)) {
				return false;
			}
			source.text = rows.front().front().text;
			return !source.text.isEmpty();
		},
		[](void *context) {
			auto &source = *static_cast<ButtonSource*>(context);
			const auto media = source.item->media();
			source.page = media ? media->webpage() : nullptr;
			return source.page && IsCallPage(source.page->type);
		});
	switch (kind) {
	case CustomButton::Command: {
		if (item->hideInlineKeyboard()) {
			item->setHasHiddenLinks(true);
			return nullptr;
		}
		const auto contextId = item->fullId();
		const auto callback = [=] {
			Api::ActivateBotCommand(context(contextId), 0, 0);
		};
		return MakePinnedBarCustomButton(parent, source.text, callback);
	}
	case CustomButton::JoinCall: {
		const auto url = source.page->url;
		const auto contextId = item->fullId();
		const auto callback = [=] {
			UrlClickHandler::Open(
				url,
				QVariant::fromValue(context(contextId)));
		};
		const auto text = tr::lng_group_call_join(tr::now);
		return MakePinnedBarCustomButton(parent, text, callback);
	}
	case CustomButton::None:
		return nullptr;
	}
	return nullptr;
}

} // namespace HistoryView
