/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "api/api_text_entities.h"

#include "api/api_text_entities_bridge.h"

#include "data/stickers/data_custom_emoji.h"
#include "data/stickers/data_stickers_set.h"
#include "data/data_document.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"
#include "main/main_session.h"
#include "ui/basic_click_handlers.h"

namespace Api {
namespace {

using namespace TextUtilities;
using namespace MessageEntitiesBridge;

[[nodiscard]] EntityType LocalType(Kind kind) {
	switch (kind) {
	case Kind::Mention: return EntityType::Mention;
	case Kind::Hashtag: return EntityType::Hashtag;
	case Kind::BotCommand: return EntityType::BotCommand;
	case Kind::Url: return EntityType::Url;
	case Kind::Email: return EntityType::Email;
	case Kind::Bold: return EntityType::Bold;
	case Kind::Italic: return EntityType::Italic;
	case Kind::Code: return EntityType::Code;
	case Kind::Phone: return EntityType::Phone;
	case Kind::Cashtag: return EntityType::Cashtag;
	case Kind::Underline: return EntityType::Underline;
	case Kind::StrikeOut: return EntityType::StrikeOut;
	case Kind::BankCard: return EntityType::BankCard;
	case Kind::TonAddress: return EntityType::TonAddress;
	case Kind::Spoiler: return EntityType::Spoiler;
	case Kind::Pre: return EntityType::Pre;
	case Kind::CustomUrl: return EntityType::CustomUrl;
	case Kind::MentionName: return EntityType::MentionName;
	case Kind::CustomEmoji: return EntityType::CustomEmoji;
	case Kind::Blockquote: return EntityType::Blockquote;
	case Kind::FormattedDate: return EntityType::FormattedDate;
	default: return EntityType::Invalid;
	}
}

[[nodiscard]] Kind LocalKind(EntityType type) {
	switch (type) {
	case EntityType::Mention: return Kind::Mention;
	case EntityType::Hashtag: return Kind::Hashtag;
	case EntityType::BotCommand: return Kind::BotCommand;
	case EntityType::Url: return Kind::Url;
	case EntityType::Email: return Kind::Email;
	case EntityType::Bold: return Kind::Bold;
	case EntityType::Italic: return Kind::Italic;
	case EntityType::Code: return Kind::Code;
	case EntityType::Phone: return Kind::Phone;
	case EntityType::Cashtag: return Kind::Cashtag;
	case EntityType::Underline: return Kind::Underline;
	case EntityType::StrikeOut: return Kind::StrikeOut;
	case EntityType::BankCard: return Kind::BankCard;
	case EntityType::TonAddress: return Kind::TonAddress;
	case EntityType::Spoiler: return Kind::Spoiler;
	case EntityType::Pre: return Kind::Pre;
	case EntityType::CustomUrl: return Kind::CustomUrl;
	case EntityType::MentionName: return Kind::MentionName;
	case EntityType::CustomEmoji: return Kind::CustomEmoji;
	case EntityType::Blockquote: return Kind::Blockquote;
	case EntityType::FormattedDate: return Kind::FormattedDate;
	default: return Kind::Ignore;
	}
}

[[nodiscard]] QString CustomEmojiEntityData(
		const MTPDmessageEntityCustomEmoji &data) {
	return Data::SerializeCustomEmojiId(data.vdocument_id().v);
}

[[nodiscard]] std::optional<MTPMessageEntity> CustomEmojiEntity(
		MTPint offset,
		MTPint length,
		const QString &data) {
	const auto parsed = Data::ParseCustomEmojiData(data);
	if (!td_message_entity_keep_emoji(parsed)) {
		return {};
	}
	return MTP_messageEntityCustomEmoji(
		offset,
		length,
		MTP_long(parsed));
}

[[nodiscard]] std::optional<MTPMessageEntity> MentionNameEntity(
		not_null<Main::Session*> session,
		MTPint offset,
		MTPint length,
		const QString &data) {
	const auto parsed = MentionNameDataToFields(data);
	if (!td_message_entity_valid_mention(
			parsed.userId,
			parsed.selfId,
			parsed.userId ? session->userId().bare : 0)) {
		return {};
	}
	const auto user = session->data().user(UserId(parsed.userId));
	const auto item = user->isLoaded()
		? nullptr
		: user->owner().messageWithPeer(user->id);
	const auto input = [&] {
		switch (td_message_entity_mention_input(
				item != nullptr,
				parsed.userId == parsed.selfId,
				!item && parsed.userId != parsed.selfId && user->isLoaded())) {
		case MentionInput::FromMessage:
			return MTP_inputUserFromMessage(
				item->history()->peer->input(),
				MTP_int(item->id.bare),
				MTP_long(parsed.userId));
		case MentionInput::Self: return MTP_inputUserSelf();
		case MentionInput::Loaded: return user->inputUser();
		case MentionInput::Fields:
			return MTP_inputUser(
				MTP_long(parsed.userId),
				MTP_long(parsed.accessHash));
		}
		Unexpected("Message entity mention input.");
	}();
	return MTP_inputMessageEntityMentionName(offset, length, input);
}

[[nodiscard]] bool IsInternalUrl(const QString &url) {
	return url.startsWith(u"internal:"_q, Qt::CaseInsensitive);
}

} // namespace

EntitiesInText EntitiesFromMTP(
		Main::Session *session,
		const QVector<MTPMessageEntity> &entities) {
	if (entities.isEmpty()) {
		return {};
	}
	auto result = EntitiesInText();
	result.reserve(entities.size());

	for (const auto &entity : entities) {
		const auto kind = entity.match(
			[](const MTPDmessageEntityUnknown &) { return Kind::Ignore; },
			[](const MTPDmessageEntityMention &) { return Kind::Mention; },
			[](const MTPDmessageEntityHashtag &) { return Kind::Hashtag; },
			[](const MTPDmessageEntityBotCommand &) { return Kind::BotCommand; },
			[](const MTPDmessageEntityUrl &) { return Kind::Url; },
			[](const MTPDmessageEntityEmail &) { return Kind::Email; },
			[](const MTPDmessageEntityBold &) { return Kind::Bold; },
			[](const MTPDmessageEntityItalic &) { return Kind::Italic; },
			[](const MTPDmessageEntityCode &) { return Kind::Code; },
			[](const MTPDmessageEntityPre &) { return Kind::Pre; },
			[](const MTPDmessageEntityTextUrl &) { return Kind::CustomUrl; },
			[](const MTPDmessageEntityMentionName &) { return Kind::MentionName; },
			[](const MTPDinputMessageEntityMentionName &) {
				return Kind::InputMentionName;
			},
			[](const MTPDmessageEntityPhone &) { return Kind::Phone; },
			[](const MTPDmessageEntityCashtag &) { return Kind::Cashtag; },
			[](const MTPDmessageEntityUnderline &) { return Kind::Underline; },
			[](const MTPDmessageEntityStrike &) { return Kind::StrikeOut; },
			[](const MTPDmessageEntityBankCard &) { return Kind::BankCard; },
			[](const MTPDmessageEntityTonAddress &) { return Kind::TonAddress; },
			[](const MTPDmessageEntitySpoiler &) { return Kind::Spoiler; },
			[](const MTPDmessageEntityCustomEmoji &) { return Kind::CustomEmoji; },
			[](const MTPDmessageEntityBlockquote &) { return Kind::Blockquote; },
			[](const MTPDmessageEntityFormattedDate &) { return Kind::FormattedDate; },
			[](const MTPDmessageEntityDiffInsert &) { return Kind::Ignore; },
			[](const MTPDmessageEntityDiffReplace &) { return Kind::Ignore; },
			[](const MTPDmessageEntityDiffDelete &) { return Kind::Ignore; });
		const auto type = LocalType(
			td_message_entity_from(kind, session != nullptr));
		if (type == EntityType::Invalid) {
			continue;
		}
		const auto [offset, length] = entity.match([](const auto &d) {
			return std::pair(d.voffset().v, d.vlength().v);
		});
		auto data = QString();
		switch (kind) {
		case Kind::Pre:
			data = qs(entity.c_messageEntityPre().vlanguage());
			break;
		case Kind::CustomUrl:
			data = qs(entity.c_messageEntityTextUrl().vurl());
			if (!td_message_entity_keep_url(IsInternalUrl(data))) {
				continue;
			}
			break;
		case Kind::MentionName: {
			const auto &d = entity.c_messageEntityMentionName();
			const auto userId = UserId(d.vuser_id());
			const auto user = session->data().userLoaded(userId);
			data = MentionNameDataFromFields({
				.selfId = session->userId().bare,
				.userId = userId.bare,
				.accessHash = user ? user->accessHash() : 0,
			});
		} break;
		case Kind::InputMentionName: {
			data = entity.c_inputMessageEntityMentionName().vuser_id().match(
				[&](const MTPDinputUserSelf &) {
					return MentionNameDataFromFields({
						.selfId = session->userId().bare,
						.userId = session->userId().bare,
						.accessHash = session->user()->accessHash(),
					});
				}, [&](const MTPDinputUser &user) {
					return MentionNameDataFromFields({
						.selfId = session->userId().bare,
						.userId = UserId(user.vuser_id()).bare,
						.accessHash = user.vaccess_hash().v,
					});
				}, [](const auto &) { return QString(); });
			if (data.isEmpty()) {
				continue;
			}
		} break;
		case Kind::CustomEmoji:
			data = CustomEmojiEntityData(entity.c_messageEntityCustomEmoji());
			break;
		case Kind::Blockquote:
			data = td_message_entity_quote_marker(
				entity.c_messageEntityBlockquote().is_collapsed())
				? u"1"_q
				: QString();
			break;
		case Kind::FormattedDate: {
			const auto &d = entity.c_messageEntityFormattedDate();
			auto flags = FormattedDateFlags();
			if (d.is_relative()) {
				flags |= FormattedDateFlag::Relative;
			}
			if (d.is_short_time()) {
				flags |= FormattedDateFlag::ShortTime;
			}
			if (d.is_long_time()) {
				flags |= FormattedDateFlag::LongTime;
			}
			if (d.is_short_date()) {
				flags |= FormattedDateFlag::ShortDate;
			}
			if (d.is_long_date()) {
				flags |= FormattedDateFlag::LongDate;
			}
			if (d.is_day_of_week()) {
				flags |= FormattedDateFlag::DayOfWeek;
			}
			data = SerializeFormattedDateData(d.vdate().v, flags);
		} break;
		default: break;
		}
		result.push_back({ type, offset, length, data });
	}
	return result;
}

MTPVector<MTPMessageEntity> EntitiesToMTP(
		Main::Session *session,
		const EntitiesInText &entities,
		ConvertOption option) {
	auto v = QVector<MTPMessageEntity>();
	v.reserve(entities.size());
	for (const auto &entity : entities) {
		const auto kind = td_message_entity_to(
			LocalKind(entity.type()),
			entity.length(),
			option == ConvertOption::SkipLocal);
		if (kind == Kind::Ignore) {
			continue;
		}

		auto offset = MTP_int(entity.offset());
		auto length = MTP_int(entity.length());
		switch (kind) {
		case Kind::Url: {
			v.push_back(MTP_messageEntityUrl(offset, length));
		} break;
		case Kind::CustomUrl: {
			const auto external = UrlClickHandler::ExternalUrlFromInternalUrl(
				entity.data());
			const auto &url = td_message_entity_use_external_url(external.isEmpty())
				? external
				: entity.data();
			if (td_message_entity_keep_url(IsInternalUrl(url))) {
				v.push_back(MTP_messageEntityTextUrl(
					offset,
					length,
					MTP_string(url)));
			}
		} break;
		case Kind::Email: {
			v.push_back(MTP_messageEntityEmail(offset, length));
		} break;
		case Kind::Phone: {
			v.push_back(MTP_messageEntityPhone(offset, length));
		} break;
		case Kind::BankCard: {
			v.push_back(MTP_messageEntityBankCard(offset, length));
		} break;
		case Kind::TonAddress: {
			v.push_back(MTP_messageEntityTonAddress(offset, length));
		} break;
		case Kind::Hashtag: {
			v.push_back(MTP_messageEntityHashtag(offset, length));
		} break;
		case Kind::Cashtag: {
			v.push_back(MTP_messageEntityCashtag(offset, length));
		} break;
		case Kind::Mention: {
			v.push_back(MTP_messageEntityMention(offset, length));
		} break;
		case Kind::MentionName: {
			Assert(session != nullptr);
			const auto valid = MentionNameEntity(
				session,
				offset,
				length,
				entity.data());
			if (valid) {
				v.push_back(*valid);
			}
		} break;
		case Kind::BotCommand: {
			v.push_back(MTP_messageEntityBotCommand(offset, length));
		} break;
		case Kind::Bold: {
			v.push_back(MTP_messageEntityBold(offset, length));
		} break;
		case Kind::Italic: {
			v.push_back(MTP_messageEntityItalic(offset, length));
		} break;
		case Kind::Underline: {
			v.push_back(MTP_messageEntityUnderline(offset, length));
		} break;
		case Kind::StrikeOut: {
			v.push_back(MTP_messageEntityStrike(offset, length));
		} break;
		case Kind::Code: {
			// #TODO entities.
			v.push_back(MTP_messageEntityCode(offset, length));
		} break;
		case Kind::Pre: {
			v.push_back(
				MTP_messageEntityPre(
					offset,
					length,
					MTP_string(entity.data())));
		} break;
		case Kind::Blockquote: {
			using Flag = MTPDmessageEntityBlockquote::Flag;
			const auto collapsed = td_message_entity_collapsed(entity.data().isEmpty());
			v.push_back(
				MTP_messageEntityBlockquote(
					MTP_flags(collapsed ? Flag::f_collapsed : Flag()),
					offset,
					length));
		} break;
		case Kind::Spoiler: {
			v.push_back(MTP_messageEntitySpoiler(offset, length));
		} break;
		case Kind::CustomEmoji: {
			const auto valid = CustomEmojiEntity(
				offset,
				length,
				entity.data());
			if (valid) {
				v.push_back(*valid);
			}
		} break;
		case Kind::FormattedDate: {
			const auto [date, rawFlags] = DeserializeFormattedDateData(
				entity.data());
			if (td_message_entity_keep_date(date)) {
				const auto dateFlags = FormattedDateFlags::from_raw(
					td_message_entity_date_flags(rawFlags.value()));
				using Flag = MTPDmessageEntityFormattedDate::Flag;
				auto mtpFlags = MTPDmessageEntityFormattedDate::Flags();
				if (dateFlags & FormattedDateFlag::Relative) {
					mtpFlags |= Flag::f_relative;
				}
				if (dateFlags & FormattedDateFlag::ShortTime) {
					mtpFlags |= Flag::f_short_time;
				}
				if (dateFlags & FormattedDateFlag::LongTime) {
					mtpFlags |= Flag::f_long_time;
				}
				if (dateFlags & FormattedDateFlag::ShortDate) {
					mtpFlags |= Flag::f_short_date;
				}
				if (dateFlags & FormattedDateFlag::LongDate) {
					mtpFlags |= Flag::f_long_date;
				}
				if (dateFlags & FormattedDateFlag::DayOfWeek) {
					mtpFlags |= Flag::f_day_of_week;
				}
				v.push_back(MTP_messageEntityFormattedDate(
					MTP_flags(mtpFlags),
					offset,
					length,
					MTP_int(date)));
			}
		} break;
		default: break;
		}
	}
	return MTP_vector<MTPMessageEntity>(std::move(v));
}

TextWithEntities ParseTextWithEntities(
		Main::Session *session,
		const MTPTextWithEntities &text) {
	const auto &data = text.data();
	return {
		.text = qs(data.vtext()),
		.entities = EntitiesFromMTP(session, data.ventities().v),
	};
}

} // namespace Api
