/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "data/data_unread_value.h"

#include "core/application.h"
#include "core/core_settings.h"
#include "data/data_chat_filters.h"
#include "data/data_folder.h"
#include "data/data_session.h"
#include "data/data_unread_value_ffi.h"
#include "main/main_session.h"
#include "window/notifications_manager.h"

#include <cstddef>
#include <type_traits>

namespace Data {
namespace {

rpl::producer<Dialogs::UnreadState> MainListUnreadState(
		not_null<Dialogs::MainList*> list) {
	return rpl::single(rpl::empty) | rpl::then(
		list->unreadStateChanges() | rpl::to_empty
	) | rpl::map([=] {
		return list->unreadState();
	});
}

} // namespace

[[nodiscard]] Dialogs::UnreadState MainListMapUnreadState(
		not_null<Main::Session*> session,
		const Dialogs::UnreadState &state) {
	const auto folderId = Data::Folder::kId;
	if (const auto folder = session->data().folderLoaded(folderId)) {
		return state - folder->chatsList()->unreadState();
	}
	return state;
}

rpl::producer<Dialogs::UnreadState> UnreadStateValue(
		not_null<Main::Session*> session,
		FilterId filterId) {
	if (filterId > 0) {
		const auto filters = &session->data().chatsFilters();
		return MainListUnreadState(filters->chatsList(filterId));
	}
	return MainListUnreadState(
		session->data().chatsList()
	) | rpl::map([=](const Dialogs::UnreadState &state) {
		return MainListMapUnreadState(session, state);
	});
}

rpl::producer<bool> IncludeMutedCounterFoldersValue() {
	using namespace Window::Notifications;
	return rpl::single(rpl::empty_value()) | rpl::then(
		Core::App().notifications().settingsChanged(
		) | rpl::filter(
			rpl::mappers::_1 == ChangeType::IncludeMuted
		) | rpl::to_empty
	) | rpl::map([] {
		return Core::App().settings().includeMutedCounterFolders();
	});
}

std::optional<int> ComputeUnreadCountLocally(
		MsgId afterId,
		MsgId minReadTillId,
		const std::vector<MsgId> &list,
		std::optional<int> skippedBefore,
		std::optional<int> skippedAfter,
		std::optional<int> fullCount,
		std::optional<int> currentUnreadCountAfter,
		MsgId wasReadTillId) {
	Expects(afterId >= wasReadTillId);
	static_assert(std::is_standard_layout_v<MsgId>
		&& std::is_trivially_copyable_v<MsgId>);
	static_assert(sizeof(MsgId) == sizeof(int64_t)
		&& alignof(MsgId) == alignof(int64_t));
	static_assert(offsetof(MsgId, bare) == 0
		&& sizeof(MsgId::bare) == sizeof(int64_t)
		&& std::is_signed_v<decltype(MsgId::bare)>);
	TgUnreadComputeInput input{};
	input.after_id = afterId.bare;
	input.min_read_till_id = minReadTillId.bare;
	// Rust borrows the native MsgId array for this call.
	input.ids = list.data();
	input.length = list.size();
	input.was_read_till_id = wasReadTillId.bare;
	if (skippedBefore) {
		input.skipped_before = *skippedBefore;
		input.flags |= 1;
	}
	if (skippedAfter) {
		input.skipped_after = *skippedAfter;
		input.flags |= 2;
	}
	if (fullCount) {
		input.full_count = *fullCount;
		input.flags |= 4;
	}
	if (currentUnreadCountAfter) {
		input.current_unread_count_after = *currentUnreadCountAfter;
		input.flags |= 8;
	}
	TgUnreadOptional output{};
	const auto status = tg_unread_compute(&input, &output);
	Assert(status == TG_UNREAD_OK);
	return output.present
		? std::optional<int>(output.value)
		: std::nullopt;
}

int ReconcileSkippedCounts(
		std::optional<int> &skippedBefore,
		std::optional<int> &skippedAfter,
		bool toFront,
		int wasSize,
		int nowSize,
		int fullCount) {
	TgUnreadReconcileInput input{};
	if (skippedBefore) {
		input.skipped_before = *skippedBefore;
		input.flags |= 1;
	}
	if (skippedAfter) {
		input.skipped_after = *skippedAfter;
		input.flags |= 2;
	}
	input.was_size = wasSize;
	input.now_size = nowSize;
	input.full_count = fullCount;
	input.to_front = toFront;
	input.aliased = (&skippedBefore == &skippedAfter);
	TgUnreadReconciled output{};
	const auto status = tg_unread_reconcile(&input, &output);
	Assert(status == TG_UNREAD_OK);
	skippedBefore = (output.flags & 1)
		? std::optional<int>(output.skipped_before)
		: std::nullopt;
	skippedAfter = (output.flags & 2)
		? std::optional<int>(output.skipped_after)
		: std::nullopt;
	return output.full_count;
}

} // namespace Data
