/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "data/business/data_business_common.h"

#include "data/business/data_business_hours_ffi.h"

#include "data/data_document.h"
#include "data/data_session.h"
#include "data/data_user.h"

namespace Data {
namespace {

void StoreWorkingIntervals(
		void *context,
		const WorkingInterval *list,
		std::size_t count) {
	if (count) {
		static_cast<WorkingIntervals*>(context)->list.assign(list, list + count);
	}
}

template <typename Flag>
auto RecipientsFlags(const BusinessRecipients &data) {
	const auto &chats = data.allButExcluded
		? data.excluded
		: data.included;
	using Type = BusinessChatType;
	return Flag()
		| ((chats.types & Type::NewChats) ? Flag::f_new_chats : Flag())
		| ((chats.types & Type::ExistingChats)
			? Flag::f_existing_chats
			: Flag())
		| ((chats.types & Type::Contacts) ? Flag::f_contacts : Flag())
		| ((chats.types & Type::NonContacts) ? Flag::f_non_contacts : Flag())
		| (chats.list.empty() ? Flag() : Flag::f_users)
		| (data.allButExcluded ? Flag::f_exclude_selected : Flag());
}

} // namespace

BusinessRecipients BusinessRecipients::MakeValid(BusinessRecipients value) {
	if (value.included.empty()) {
		value.allButExcluded = true;
	}
	return value;
}

MTPInputBusinessRecipients ForMessagesToMTP(const BusinessRecipients &data) {
	using Flag = MTPDinputBusinessRecipients::Flag;
	const auto &chats = data.allButExcluded ? data.excluded : data.included;
	return MTP_inputBusinessRecipients(
		MTP_flags(RecipientsFlags<Flag>(data)),
		MTP_vector_from_range(chats.list
			| ranges::views::transform(&UserData::inputUser)));
}

MTPInputBusinessBotRecipients ForBotsToMTP(const BusinessRecipients &data) {
	using Flag = MTPDinputBusinessBotRecipients::Flag;
	const auto &chats = data.allButExcluded ? data.excluded : data.included;
	return MTP_inputBusinessBotRecipients(
		MTP_flags(RecipientsFlags<Flag>(data)
			| ((data.allButExcluded || data.excluded.empty())
				? Flag()
				: Flag::f_exclude_users)),
		MTP_vector_from_range(chats.list
			| ranges::views::transform(&UserData::inputUser)),
		MTP_vector_from_range(data.excluded.list
			| ranges::views::transform(&UserData::inputUser)));
}

BusinessRecipients FromMTP(
		not_null<Session*> owner,
		const MTPBusinessRecipients &recipients) {
	using Type = BusinessChatType;

	const auto &data = recipients.data();
	auto result = BusinessRecipients{
		.allButExcluded = data.is_exclude_selected(),
	};
	auto &chats = result.allButExcluded
		? result.excluded
		: result.included;
	chats.types = Type()
		| (data.is_new_chats() ? Type::NewChats : Type())
		| (data.is_existing_chats() ? Type::ExistingChats : Type())
		| (data.is_contacts() ? Type::Contacts : Type())
		| (data.is_non_contacts() ? Type::NonContacts : Type());
	if (const auto users = data.vusers()) {
		for (const auto &userId : users->v) {
			chats.list.push_back(owner->user(UserId(userId.v)));
		}
	}
	return result;
}

BusinessRecipients FromMTP(
		not_null<Session*> owner,
		const MTPBusinessBotRecipients &recipients) {
	using Type = BusinessChatType;

	const auto &data = recipients.data();
	auto result = BusinessRecipients{
		.allButExcluded = data.is_exclude_selected(),
	};
	auto &chats = result.allButExcluded
		? result.excluded
		: result.included;
	chats.types = Type()
		| (data.is_new_chats() ? Type::NewChats : Type())
		| (data.is_existing_chats() ? Type::ExistingChats : Type())
		| (data.is_contacts() ? Type::Contacts : Type())
		| (data.is_non_contacts() ? Type::NonContacts : Type());
	if (const auto users = data.vusers()) {
		for (const auto &userId : users->v) {
			chats.list.push_back(owner->user(UserId(userId.v)));
		}
	}
	if (!result.allButExcluded) {
		if (const auto excluded = data.vexclude_users()) {
			for (const auto &userId : excluded->v) {
				result.excluded.list.push_back(
					owner->user(UserId(userId.v)));
			}
		}
	}
	return result;
}

ChatbotsPermissions FromMTP(const MTPBusinessBotRights &rights) {
	using Flag = ChatbotsPermission;
	const auto &data = rights.data();

	return Flag::ViewMessages
		| (data.is_reply() ? Flag::ReplyToMessages : Flag())
		| (data.is_read_messages() ? Flag::MarkAsRead : Flag())
		| (data.is_delete_sent_messages() ? Flag::DeleteSent : Flag())
		| (data.is_delete_received_messages() ? Flag::DeleteReceived : Flag())
		| (data.is_edit_name() ? Flag::EditName : Flag())
		| (data.is_edit_bio() ? Flag::EditBio : Flag())
		| (data.is_edit_profile_photo() ? Flag::EditUserpic : Flag())
		| (data.is_edit_username() ? Flag::EditUsername : Flag())
		| (data.is_view_gifts() ? Flag::ViewGifts : Flag())
		| (data.is_sell_gifts() ? Flag::SellGifts : Flag())
		| (data.is_change_gift_settings() ? Flag::GiftSettings : Flag())
		| (data.is_transfer_and_upgrade_gifts() ? Flag::TransferGifts : Flag())
		| (data.is_transfer_stars() ? Flag::TransferStars : Flag())
		| (data.is_manage_stories() ? Flag::ManageStories : Flag());
}

MTPBusinessBotRights ToMTP(ChatbotsPermissions rights) {
	using Flag = MTPDbusinessBotRights::Flag;
	using Right = ChatbotsPermission;
	return MTP_businessBotRights(MTP_flags(Flag()
		| ((rights & Right::ReplyToMessages) ? Flag::f_reply : Flag())
		| ((rights & Right::MarkAsRead) ? Flag::f_read_messages : Flag())
		| ((rights & Right::DeleteSent) ? Flag::f_delete_sent_messages : Flag())
		| ((rights & Right::DeleteReceived) ? Flag::f_delete_received_messages : Flag())
		| ((rights & Right::EditName) ? Flag::f_edit_name : Flag())
		| ((rights & Right::EditBio) ? Flag::f_edit_bio : Flag())
		| ((rights & Right::EditUserpic) ? Flag::f_edit_profile_photo : Flag())
		| ((rights & Right::EditUsername) ? Flag::f_edit_username : Flag())
		| ((rights & Right::ViewGifts) ? Flag::f_view_gifts : Flag())
		| ((rights & Right::SellGifts) ? Flag::f_sell_gifts : Flag())
		| ((rights & Right::GiftSettings) ? Flag::f_change_gift_settings : Flag())
		| ((rights & Right::TransferGifts) ? Flag::f_transfer_and_upgrade_gifts : Flag())
		| ((rights & Right::TransferStars) ? Flag::f_transfer_stars : Flag())
		| ((rights & Right::ManageStories) ? Flag::f_manage_stories : Flag())));
}

BusinessDetails FromMTP(
		not_null<Session*> owner,
		const tl::conditional<MTPBusinessWorkHours> &hours,
		const tl::conditional<MTPBusinessLocation> &location,
		const tl::conditional<MTPBusinessIntro> &intro) {
	auto result = BusinessDetails();
	if (hours) {
		const auto &data = hours->data();
		result.hours.timezoneId = qs(data.vtimezone_id());
		result.hours.intervals.list = ranges::views::all(
			data.vweekly_open().v
		) | ranges::views::transform([](const MTPBusinessWeeklyOpen &open) {
			const auto &data = open.data();
			return WorkingInterval{
				data.vstart_minute().v * 60,
				data.vend_minute().v * 60,
			};
		}) | ranges::to_vector;
	}
	if (location) {
		const auto &data = location->data();
		result.location.address = qs(data.vaddress());
		if (const auto point = data.vgeo_point()) {
			result.location.point = LocationPoint::FromMTP(*point);
		}
	}
	if (intro) {
		const auto &data = intro->data();
		result.intro.title = qs(data.vtitle());
		result.intro.description = qs(data.vdescription());
		if (const auto document = data.vsticker()) {
			result.intro.sticker = owner->processDocument(*document);
			if (!result.intro.sticker->sticker()) {
				result.intro.sticker = nullptr;
			}
		}
	}
	return result;
}

[[nodiscard]] AwaySettings FromMTP(
		not_null<Session*> owner,
		const tl::conditional<MTPBusinessAwayMessage> &message) {
	if (!message) {
		return AwaySettings();
	}
	const auto &data = message->data();
	auto result = AwaySettings{
		.recipients = FromMTP(owner, data.vrecipients()),
		.shortcutId = data.vshortcut_id().v,
		.offlineOnly = data.is_offline_only(),
	};
	data.vschedule().match([&](
			const MTPDbusinessAwayMessageScheduleAlways &) {
		result.schedule.type = AwayScheduleType::Always;
	}, [&](const MTPDbusinessAwayMessageScheduleOutsideWorkHours &) {
		result.schedule.type = AwayScheduleType::OutsideWorkingHours;
	}, [&](const MTPDbusinessAwayMessageScheduleCustom &data) {
		result.schedule.type = AwayScheduleType::Custom;
		result.schedule.customInterval = WorkingInterval{
			data.vstart_date().v,
			data.vend_date().v,
		};
	});
	return result;
}

[[nodiscard]] GreetingSettings FromMTP(
		not_null<Session*> owner,
		const tl::conditional<MTPBusinessGreetingMessage> &message) {
	if (!message) {
		return GreetingSettings();
	}
	const auto &data = message->data();
	return GreetingSettings{
		.recipients = FromMTP(owner, data.vrecipients()),
		.noActivityDays = data.vno_activity_days().v,
		.shortcutId = data.vshortcut_id().v,
	};
}

WorkingIntervals WorkingIntervals::normalized() const {
	auto result = WorkingIntervals();
	tg_business_hours_normalize(
		list.data(), list.size(), &result, StoreWorkingIntervals);
	return result;
}

WorkingIntervals ExtractDayIntervals(
		const WorkingIntervals &intervals,
		int dayIndex) {
	Expects(dayIndex >= 0 && dayIndex < 7);

	auto result = WorkingIntervals();
	tg_business_hours_extract_day(
		intervals.list.data(),
		intervals.list.size(),
		dayIndex,
		&result,
		StoreWorkingIntervals);
	return result;
}

bool IsFullOpen(const WorkingIntervals &extractedDay) {
	return tg_business_hours_is_full_open(
		extractedDay.list.data(),
		extractedDay.list.size());
}

WorkingIntervals RemoveDayIntervals(
		const WorkingIntervals &intervals,
		int dayIndex) {
	auto result = WorkingIntervals();
	tg_business_hours_remove_day(
		intervals.list.data(),
		intervals.list.size(),
		dayIndex,
		&result,
		StoreWorkingIntervals);
	return result;
}

WorkingIntervals ReplaceDayIntervals(
		const WorkingIntervals &intervals,
		int dayIndex,
		WorkingIntervals replacement) {
	auto result = WorkingIntervals();
	tg_business_hours_replace_day(
		intervals.list.data(),
		intervals.list.size(),
		dayIndex,
		replacement.list.data(),
		replacement.list.size(),
		&result,
		StoreWorkingIntervals);
	return result;
}

} // namespace Data
