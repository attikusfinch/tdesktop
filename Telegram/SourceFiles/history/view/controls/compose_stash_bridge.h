/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstdint>

namespace HistoryView::Controls::ComposeStashBridge {

// Rust calls back synchronously. The context and all Telegram objects stay in C++.
extern "C" std::uint8_t desktop_compose_stash_run(
	std::uint8_t flow,
	void *context,
	std::uint8_t (*step)(void*, std::uint8_t));

enum class Flow : std::uint8_t {
	Applicable = 1,
	CheckApplicable = 2,
	CanExchange = 3,
	Exchange = 4,
	Apply = 5,
	KeepFiles = 6,
	Send = 7,
	CanTakeFromBox = 8,
	TakeFromBox = 9,
	Restore = 10,
	UpdateButton = 11,
	Remove = 12,
	Menu = 13,
};

template <Flow>
struct Steps;

template <>
struct Steps<Flow::Applicable> {
	enum class Step : std::uint8_t {
		History = 1,
		Allowed = 2,
		CanSendTexts = 3,
		HasText = 4,
		HasFiles = 5,
		FilesAllowed = 6,
	};
};

template <>
struct Steps<Flow::CheckApplicable> {
	enum class Step : std::uint8_t {
		Applicable = 1,
		HasFiles = 2,
		ShowFilesError = 3,
	};
};

template <>
struct Steps<Flow::CanExchange> {
	enum class Step : std::uint8_t {
		Allowed = 1,
		HasContent = 2,
		HasStash = 3,
	};
};

template <>
struct Steps<Flow::Exchange> {
	enum class Step : std::uint8_t {
		Key = 1,
		Allowed = 2,
		HasStash = 3,
		CheckApplicable = 4,
		HasContent = 5,
		TakeStash = 6,
		TakeComposer = 7,
		StoreComposer = 8,
		HasTaken = 9,
		ApplyTaken = 10,
		UpdateButton = 11,
	};
};

template <>
struct Steps<Flow::Apply> {
	enum class Step : std::uint8_t {
		ApplyText = 1,
		HasFiles = 2,
		OpenFiles = 3,
		KeepFiles = 4,
	};
};

template <>
struct Steps<Flow::KeepFiles> {
	enum class Step : std::uint8_t {
		Key = 1,
		HasStash = 2,
		ReplaceFiles = 3,
		CreateFileStash = 4,
	};
};

template <>
struct Steps<Flow::Send> {
	enum class Step : std::uint8_t {
		Key = 1,
		HasStash = 2,
		Allowed = 3,
		CheckApplicable = 4,
		TakeComposer = 5,
		TakeStash = 6,
		ResetBox = 7,
		ApplyTaken = 8,
		HasBox = 9,
		SendBox = 10,
		SendComposer = 11,
		TakeUnsent = 12,
		RecoverFiles = 13,
		StoreUnsent = 14,
		RestoreComposer = 15,
		UpdateButton = 16,
	};
};

template <>
struct Steps<Flow::CanTakeFromBox> {
	enum class Step : std::uint8_t {
		Allowed = 1,
		HasStash = 2,
		Applicable = 3,
	};
};

template <>
struct Steps<Flow::TakeFromBox> {
	enum class Step : std::uint8_t {
		Key = 1,
		TakeStash = 2,
		MakeDraft = 3,
		ReadForward = 4,
		ClearForward = 5,
		ClearComposer = 6,
		SaveCloudDraft = 7,
		StoreComposer = 8,
		QueueRestore = 9,
		UpdateButton = 10,
	};
};

template <>
struct Steps<Flow::Restore> {
	enum class Step : std::uint8_t {
		Allowed = 1,
		ApplyTaken = 2,
	};
};

template <>
struct Steps<Flow::UpdateButton> {
	enum class Step : std::uint8_t {
		IgnoresVisibility = 1,
		HasStash = 2,
		Applicable = 3,
		ShowButton = 4,
		HideButton = 5,
	};
};

template <>
struct Steps<Flow::Remove> {
	enum class Step : std::uint8_t {
		History = 1,
		DeleteStash = 2,
		UpdateButton = 3,
	};
};

template <>
struct Steps<Flow::Menu> {
	enum class Step : std::uint8_t {
		DeleteAction = 1,
		Disabled = 2,
		Reminder = 3,
		SilentAction = 4,
		Scheduled = 5,
		ScheduleAction = 6,
		ReminderAction = 7,
		SendAction = 8,
	};
};

template <Flow flow, typename Callback>
bool Run(Callback &&callback) {
	using Step = typename Steps<flow>::Step;
	return desktop_compose_stash_run(
		static_cast<std::uint8_t>(flow),
		&callback,
		[](void *context, std::uint8_t step) -> std::uint8_t {
			return (*static_cast<Callback*>(context))(static_cast<Step>(step));
		}) != 0;
}

} // namespace HistoryView::Controls::ComposeStashBridge
