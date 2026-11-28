/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "history/view/controls/history_view_compose_stash.h"

#include "history/view/controls/compose_stash_bridge.h"

#include "api/api_common.h"
#include "apiwrap.h"
#include "boxes/send_files_box.h"
#include "chat_helpers/compose/compose_show.h"
#include "data/data_changes.h"
#include "data/data_chat_participant_status.h"
#include "data/data_peer.h"
#include "history/view/history_view_corner_buttons.h"
#include "history/history.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "menu/menu_send.h"
#include "ui/widgets/popup_menu.h"

#include "styles/style_chat_helpers.h"
#include "styles/style_menu_icons.h"

namespace HistoryView::Controls {
namespace {

using ComposeStashBridge::Flow;
using ComposeStashBridge::Run;

void FillStashMenu(
		not_null<Ui::PopupMenu*> menu,
		std::shared_ptr<ChatHelpers::Show> show,
		const SendMenu::Details &details,
		Fn<void()> remove,
		Fn<void(Api::SendOptions)> send) {
	using Type = SendMenu::Type;
	const auto type = details.type;
	const auto addSchedule = [&](bool reminder) {
		const auto schedule = SendMenu::DefaultCallback(show, send);
		menu->addAction(
			(reminder
				? tr::lng_reminder_message(tr::now)
				: tr::lng_schedule_message(tr::now)),
			[=] {
				schedule({ .type = SendMenu::ActionType::Schedule }, details);
			},
			&st::defaultComposeIcons.menuSchedule);
	};
	Run<Flow::Menu>([&](auto step) {
		using Step = decltype(step);
		switch (step) {
		case Step::DeleteAction: {
			menu->addAction(
				tr::lng_context_delete_msg(tr::now),
				std::move(remove),
				&st::menuIconDelete);
			return true;
		}
		case Step::Disabled:
			return type == Type::Disabled;
		case Step::Reminder:
			return type == Type::Reminder;
		case Step::SilentAction: {
			menu->addAction(
				tr::lng_send_silent_message(tr::now),
				[=] { send({ .silent = true }); },
				&st::defaultComposeIcons.menuMute);
			return true;
		}
		case Step::Scheduled:
			return type == Type::Scheduled || type == Type::ScheduledToUser;
		case Step::ScheduleAction:
			addSchedule(false);
			return true;
		case Step::ReminderAction:
			addSchedule(true);
			return true;
		case Step::SendAction: {
			menu->addAction(
				tr::lng_context_send_message(tr::now),
				[=] { send({}); },
				&st::menuIconSend);
			return true;
		}
		}
		return false;
	});
}

} // namespace

StashManager::StashManager(StashManagerDescriptor &&descriptor)
: _data(std::move(descriptor)) {
	_data.buttons->stashClicks(
	) | rpl::on_next([=] {
		exchange();
	}, _lifetime);

	_data.buttons->setStashMenuFiller(
		crl::guard(this, [=](not_null<Ui::PopupMenu*> menu) {
			if (!current()) {
				return;
			}
			FillStashMenu(
				menu,
				_data.show,
				_data.menuDetails(),
				crl::guard(this, [=] { remove(); }),
				crl::guard(this, [=](Api::SendOptions options) {
					sendStashed(options);
				}));
		}));

	_data.session->changes().historyUpdates(
		Data::HistoryUpdate::Flag::ComposeStash
	) | rpl::filter([=](const Data::HistoryUpdate &update) {
		return (update.history.get() == _data.history());
	}) | rpl::on_next([=] {
		updateButton();
	}, _lifetime);
}

StashManager::~StashManager() = default;

Data::ComposeStash *StashManager::current() const {
	const auto history = _data.history();
	return history ? history->composeStash(_data.key()) : nullptr;
}

bool StashManager::applicable(const Data::ComposeStash &stash) const {
	const auto history = _data.history();
	return Run<Flow::Applicable>([&](auto step) {
		using Step = decltype(step);
		switch (step) {
		case Step::History:
			return history != nullptr;
		case Step::Allowed:
			return _data.allowed();
		case Step::CanSendTexts:
			return _data.canSendTexts();
		case Step::HasText:
			return stash.hasText();
		case Step::HasFiles:
			return stash.hasFiles();
		case Step::FilesAllowed:
			return !Data::FileRestrictionError(
				history->peer,
				stash.files,
				std::nullopt);
		}
		return false;
	});
}

bool StashManager::checkApplicable(const Data::ComposeStash &stash) const {
	return Run<Flow::CheckApplicable>([&](auto step) {
		using Step = decltype(step);
		switch (step) {
		case Step::Applicable:
			return applicable(stash);
		case Step::HasFiles:
			return stash.hasFiles();
		case Step::ShowFilesError:
			_data.filesError(stash.files);
			return true;
		}
		return false;
	});
}

bool StashManager::canExchange() const {
	return Run<Flow::CanExchange>([&](auto step) {
		using Step = decltype(step);
		switch (step) {
		case Step::Allowed:
			return _data.allowed();
		case Step::HasContent:
			return _data.hasContent();
		case Step::HasStash:
			return current() != nullptr;
		}
		return false;
	});
}

bool StashManager::exchange() {
	const auto history = _data.history();
	const auto key = history ? _data.key() : Data::DraftKey::None();
	Data::ComposeStash *stashed = nullptr;
	std::unique_ptr<Data::ComposeStash> taken;
	std::unique_ptr<Data::ComposeStash> now;
	return Run<Flow::Exchange>([&](auto step) {
		using Step = decltype(step);
		switch (step) {
		case Step::Key:
			return bool(key);
		case Step::Allowed:
			return _data.allowed();
		case Step::HasStash: {
			stashed = history->composeStash(key);
			return stashed != nullptr;
		}
		case Step::CheckApplicable:
			return checkApplicable(*stashed);
		case Step::HasContent:
			return _data.hasContent();
		case Step::TakeStash:
			taken = history->takeComposeStash(key);
			return true;
		case Step::TakeComposer: {
			now = _data.take();
			return now != nullptr;
		}
		case Step::StoreComposer:
			history->setComposeStash(key, std::move(now));
			return true;
		case Step::HasTaken:
			return taken != nullptr;
		case Step::ApplyTaken:
			applyStash(std::move(*taken));
			return true;
		case Step::UpdateButton:
			updateButton();
			return true;
		}
		return false;
	});
}

void StashManager::applyStash(Data::ComposeStash &&stash) {
	auto files = std::move(stash.files);
	Run<Flow::Apply>([&](auto step) {
		using Step = decltype(step);
		switch (step) {
		case Step::ApplyText:
			_data.apply(std::move(stash));
			return true;
		case Step::HasFiles:
			return !files.files.empty() || !files.filesToProcess.empty();
		case Step::OpenFiles: {
			_openedBox = _data.openFiles(files);
			return bool(_openedBox);
		}
		case Step::KeepFiles:
			keepFiles(std::move(files));
			return true;
		}
		return false;
	});
}

void StashManager::keepFiles(Ui::PreparedList &&files) {
	const auto history = _data.history();
	const auto key = history ? _data.key() : Data::DraftKey::None();
	Data::ComposeStash *stash = nullptr;
	Run<Flow::KeepFiles>([&](auto step) {
		using Step = decltype(step);
		switch (step) {
		case Step::Key:
			return bool(key);
		case Step::HasStash: {
			stash = history->composeStash(key);
			return stash != nullptr;
		}
		case Step::ReplaceFiles:
			stash->files = std::move(files);
			return true;
		case Step::CreateFileStash: {
			auto created = std::make_unique<Data::ComposeStash>();
			created->files = std::move(files);
			history->setComposeStash(key, std::move(created));
			return true;
		}
		}
		return false;
	});
}

void StashManager::remove() {
	History *history = nullptr;
	Run<Flow::Remove>([&](auto step) {
		using Step = decltype(step);
		switch (step) {
		case Step::History: {
			history = _data.history();
			return history != nullptr;
		}
		case Step::DeleteStash:
			history->setComposeStash(_data.key(), nullptr);
			return true;
		case Step::UpdateButton:
			updateButton();
			return true;
		}
		return false;
	});
}

void StashManager::sendStashed(Api::SendOptions options) {
	const auto history = _data.history();
	const auto key = history ? _data.key() : Data::DraftKey::None();
	Data::ComposeStash *stashed = nullptr;
	std::unique_ptr<Data::ComposeStash> kept;
	std::unique_ptr<Data::ComposeStash> taken;
	SendFilesBox *box = nullptr;
	std::unique_ptr<Data::ComposeStash> unsent;
	Run<Flow::Send>([&](auto step) {
		using Step = decltype(step);
		switch (step) {
		case Step::Key:
			return bool(key);
		case Step::HasStash: {
			stashed = history->composeStash(key);
			return stashed != nullptr;
		}
		case Step::Allowed:
			return _data.allowed();
		case Step::CheckApplicable:
			return checkApplicable(*stashed);
		case Step::TakeComposer: {
			kept = _data.take();
			return kept != nullptr;
		}
		case Step::TakeStash:
			taken = history->takeComposeStash(key);
			return true;
		case Step::ResetBox:
			_openedBox = nullptr;
			return true;
		case Step::ApplyTaken:
			applyStash(std::move(*taken));
			return true;
		case Step::HasBox:
			box = _openedBox.data();
			return box != nullptr;
		case Step::SendBox:
			box->sendWithOptions(options);
			return true;
		case Step::SendComposer:
			_data.send(options);
			return true;
		case Step::TakeUnsent: {
			unsent = _data.take();
			return unsent != nullptr;
		}
		case Step::RecoverFiles:
			unsent->files = std::move(stashed->files);
			return true;
		case Step::StoreUnsent:
			history->setComposeStash(key, std::move(unsent));
			return true;
		case Step::RestoreComposer:
			_data.apply(std::move(*kept));
			return true;
		case Step::UpdateButton:
			updateButton();
			return true;
		}
		return false;
	});
}

bool StashManager::canTakeFromBox() const {
	Data::ComposeStash *previous = nullptr;
	return Run<Flow::CanTakeFromBox>([&](auto step) {
		using Step = decltype(step);
		switch (step) {
		case Step::Allowed:
			return _data.allowed();
		case Step::HasStash: {
			previous = current();
			return previous != nullptr;
		}
		case Step::Applicable:
			return applicable(*previous);
		}
		return false;
	});
}

void StashManager::takeFromBox(SendFilesStashed &&stashed) {
	const auto history = _data.history();
	const auto key = history ? _data.key() : Data::DraftKey::None();
	std::unique_ptr<Data::ComposeStash> previous;
	std::unique_ptr<Data::ComposeStash> result;
	MsgId topicRootId;
	PeerId monoforumPeerId;
	Run<Flow::TakeFromBox>([&](auto step) {
		using Step = decltype(step);
		switch (step) {
		case Step::Key:
			return bool(key);
		case Step::TakeStash: {
			previous = history->takeComposeStash(key);
			return previous != nullptr;
		}
		case Step::MakeDraft: {
			result = std::make_unique<Data::ComposeStash>();
			const auto length = int(stashed.caption.text.size());
			result->draft = Data::Draft(
				stashed.caption,
				stashed.replyTo,
				_data.suggest(),
				MessageCursor(length, length, Ui::kQFixedMax),
				Data::WebPageDraft());
			result->files = std::move(stashed.list);
			return true;
		}
		case Step::ReadForward: {
			topicRootId = key.topicRootId();
			monoforumPeerId = key.monoforumPeerId();
			result->forward = history->forwardDraft(topicRootId, monoforumPeerId);
			return !result->forward.ids.empty();
		}
		case Step::ClearForward:
			history->setForwardDraft(topicRootId, monoforumPeerId, {});
			return true;
		case Step::ClearComposer:
			_data.clearComposer();
			return true;
		case Step::SaveCloudDraft:
			_data.session->api().saveCurrentDraftToCloud();
			return true;
		case Step::StoreComposer:
			history->setComposeStash(key, std::move(result));
			return true;
		case Step::QueueRestore: {
			const auto shared = std::shared_ptr<Data::ComposeStash>(
				std::move(previous));
			crl::on_main(this, [=] {
				Run<Flow::Restore>([&](auto restoreStep) {
					using RestoreStep = decltype(restoreStep);
					switch (restoreStep) {
					case RestoreStep::Allowed:
						return _data.allowed();
					case RestoreStep::ApplyTaken:
						applyStash(std::move(*shared));
						return true;
					}
					return false;
				});
			});
			return true;
		}
		case Step::UpdateButton:
			updateButton();
			return true;
		}
		return false;
	});
}

void StashManager::updateButton() {
	Data::ComposeStash *stash = nullptr;
	Run<Flow::UpdateButton>([&](auto step) {
		using Step = decltype(step);
		switch (step) {
		case Step::IgnoresVisibility:
			return _data.buttons->ignoresVisibility();
		case Step::HasStash: {
			stash = current();
			return stash != nullptr;
		}
		case Step::Applicable:
			return applicable(*stash);
		case Step::ShowButton:
			_data.buttons->updateVisibility(CornerButtonType::Stash, true);
			return true;
		case Step::HideButton:
			_data.buttons->updateVisibility(CornerButtonType::Stash, false);
			return true;
		}
		return false;
	});
}

} // namespace HistoryView::Controls
