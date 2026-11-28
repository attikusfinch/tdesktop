/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace Export::Output::details {

struct JsonBytes {
	const char *data;
	std::size_t size;
};

struct JsonField {
	JsonBytes key;
	JsonBytes value;
};

struct JsonRichField {
	JsonBytes key;
	JsonBytes value;
	std::uint8_t isString;
};

struct JsonTextPart {
	JsonBytes text;
	JsonBytes additional;
	std::uint8_t kind;
};

enum class JsonRichKind : std::uint8_t {
	Empty = 0,
	Plain = 1,
	Concat = 2,
	Bold = 3,
	Italic = 4,
	Underline = 5,
	Strike = 6,
	Fixed = 7,
	Url = 8,
	Email = 9,
	Phone = 10,
	Subscript = 11,
	Superscript = 12,
	Marked = 13,
	Anchor = 14,
	Math = 15,
	CustomEmoji = 16,
	Spoiler = 17,
	Mention = 18,
	Hashtag = 19,
	BotCommand = 20,
	Cashtag = 21,
	AutoUrl = 22,
	AutoEmail = 23,
	AutoPhone = 24,
	BankCard = 25,
	TonAddress = 26,
	MentionName = 27,
	FormattedDate = 28,
	InlineImage = 29,
	Diff = 30,
	Button = 31,
};

struct JsonButtonAction {
	JsonBytes type;
	JsonBytes text;
	JsonBytes forwardText;
	const JsonBytes *peers;
	std::size_t peerCount;
	std::uint64_t userId;
	std::int32_t buttonId;
	std::uint8_t hasForwardText;
	std::uint8_t hasPeerTypes;
	std::uint8_t requiresPassword;
	std::uint8_t samePeer;
};

struct JsonRichListItem {
	JsonBytes content;
	JsonBytes num;
	JsonBytes itemType;
	std::int32_t value;
	std::uint8_t taskState;
	std::uint8_t hasBlocks;
	std::uint8_t hasValue;
};

struct JsonTableCell {
	JsonBytes text;
	std::int32_t colspan;
	std::int32_t rowspan;
	std::uint8_t hasColspan;
	std::uint8_t hasRowspan;
	std::uint8_t header;
	std::uint8_t alignment;
	std::uint8_t verticalAlignment;
};

struct JsonKeyboardButton {
	JsonBytes type;
	JsonBytes text;
	JsonBytes data;
	JsonBytes forwardText;
	std::int64_t buttonId;
	std::uint8_t isCallback;
};

struct JsonReaction {
	JsonBytes type;
	JsonBytes valueKey;
	JsonBytes value;
	std::size_t recentCount;
	std::uint32_t count;
};

struct JsonRecentReaction {
	JsonBytes from;
	JsonBytes fromId;
	JsonBytes date;
};

struct JsonPollAnswer {
	JsonBytes text;
	std::int32_t voters;
	std::uint8_t chosen;
};

struct JsonTodoItem {
	JsonBytes text;
	std::int32_t id;
};

struct JsonSession {
	JsonBytes lastActiveDate;
	JsonBytes ip;
	JsonBytes country;
	JsonBytes region;
	JsonBytes applicationName;
	JsonBytes applicationVersion;
	JsonBytes deviceModel;
	JsonBytes platform;
	JsonBytes systemVersion;
	JsonBytes createdDate;
	std::int64_t lastActive;
	std::int64_t created;
};

struct JsonWebSession {
	JsonBytes lastActiveDate;
	JsonBytes ip;
	JsonBytes region;
	JsonBytes botUsername;
	JsonBytes domain;
	JsonBytes browser;
	JsonBytes platform;
	JsonBytes createdDate;
	std::int64_t lastActive;
	std::int64_t created;
};

struct JsonSavedContact {
	JsonBytes userId;
	JsonBytes firstName;
	JsonBytes lastName;
	JsonBytes phoneNumber;
	JsonBytes date;
	JsonBytes dateUnixtime;
	std::uint8_t hasDetails;
};

struct JsonFrequentContact {
	JsonBytes id;
	JsonBytes category;
	JsonBytes peerType;
	JsonBytes name;
	JsonBytes rating;
};

struct JsonOtherDataToken {
	JsonBytes key;
	JsonBytes value;
	std::uint8_t kind;
};

struct JsonOtherDataState {
	std::size_t depth;
	std::uint8_t started;
	std::uint8_t hadItem;
};

struct JsonRelatedArticle {
	JsonBytes url;
	JsonBytes title;
	JsonBytes description;
	JsonBytes author;
	JsonBytes date;
	JsonBytes unixtime;
	const JsonRichField *photoFields;
	std::size_t photoFieldCount;
	std::uint64_t webpageId;
	std::uint64_t photoId;
	std::uint8_t hasPhoto;
	std::uint8_t hasDate;
};

struct JsonRichChannel {
	JsonBytes title;
	JsonBytes username;
	std::uint64_t id;
	std::int64_t accessHash;
	std::uint8_t source;
	std::uint8_t hasTitle;
	std::uint8_t hasUsername;
	std::uint8_t hasAccessHash;
	std::uint8_t broadcast;
	std::uint8_t megagroup;
	std::uint8_t monoforum;
};

struct JsonRichMapPoint {
	JsonBytes latitude;
	JsonBytes longitude;
	std::int64_t accessHash;
	std::int32_t accuracyRadius;
	std::uint8_t source;
	std::uint8_t hasAccessHash;
	std::uint8_t hasAccuracyRadius;
};

struct JsonUserpicSliceItem {
	JsonBytes date;
	JsonBytes date_unixtime;
	JsonBytes path;
	std::uint8_t skip_reason;
};

struct JsonStorySliceItem {
	JsonBytes date;
	JsonBytes date_unixtime;
	JsonBytes expires;
	JsonBytes expires_unixtime;
	JsonBytes path;
	std::uint8_t skip_reason;
	std::uint8_t pinned;
};

struct JsonGiveawayStart {
	const std::uint64_t *channels;
	std::size_t channelCount;
	const JsonBytes *countries;
	std::size_t countryCount;
	JsonBytes additionalPrize;
	JsonBytes untilDate;
	std::uint64_t stars;
	std::int32_t quantity;
	std::int32_t months;
	std::uint8_t onlyNewSubscribers;
};

struct JsonGiveawayResults {
	const std::uint64_t *winners;
	std::size_t winnerCount;
	JsonBytes additionalPrize;
	JsonBytes untilDate;
	std::uint64_t channel;
	std::uint64_t stars;
	std::int32_t launchMessageId;
	std::int32_t additionalPeersCount;
	std::int32_t winnersCount;
	std::int32_t unclaimedCount;
	std::int32_t months;
	std::uint8_t refunded;
	std::uint8_t onlyNewSubscribers;
};

struct JsonDocumentMetadata {
	JsonBytes filePath;
	JsonBytes name;
	JsonBytes fileSize;
	JsonBytes thumbnailPath;
	JsonBytes thumbnailSize;
	JsonBytes stickerEmoji;
	JsonBytes performer;
	JsonBytes title;
	JsonBytes mime;
	JsonBytes duration;
	JsonBytes width;
	JsonBytes height;
	JsonBytes ttl;
	std::uint8_t sticker;
	std::uint8_t videoMessage;
	std::uint8_t voiceMessage;
	std::uint8_t animated;
	std::uint8_t videoFile;
	std::uint8_t audioFile;
	std::uint8_t spoilered;
};

using JsonWriteFields = void (*)(
	void *,
	const JsonField *,
	std::size_t) noexcept;

struct JsonActionPrice {
	std::int64_t whole;
	std::int64_t nano;
	std::uint8_t ton;
};

struct JsonStarGiftAction {
	JsonActionPrice price;
	std::uint64_t giftId;
	std::int64_t stars;
	std::int64_t expires;
	std::uint8_t limited;
	std::uint8_t anonymous;
	std::uint8_t offer;
	std::uint8_t outcome;
	std::uint8_t expired;
	std::uint8_t accepted;
	std::uint8_t declined;
};

struct JsonSuggestedPostApproval {
	JsonActionPrice price;
	JsonBytes comment;
	std::int64_t scheduledDate;
	std::uint8_t rejected;
};

struct JsonEmbed {
	JsonBytes url;
	JsonBytes html;
	JsonBytes caption;
	const JsonRichField *photoFields;
	std::size_t photoFieldCount;
	std::uint64_t posterPhotoId;
	std::int32_t width;
	std::int32_t height;
	std::uint8_t hasPosterPhoto;
	std::uint8_t hasWidth;
	std::uint8_t hasHeight;
	std::uint8_t fullWidth;
	std::uint8_t allowScrolling;
};

struct JsonEmbedPost {
	JsonBytes url;
	JsonBytes author;
	JsonBytes date;
	JsonBytes unixtime;
	JsonBytes blocks;
	JsonBytes caption;
	const JsonRichField *photoFields;
	std::size_t photoFieldCount;
	std::uint64_t webpageId;
	std::uint64_t authorPhotoId;
};

struct JsonGramTransfer {
	std::int64_t amount;
	JsonBytes peerAddress;
	JsonBytes transactionId;
	JsonBytes comment;
	JsonBytes onrampProviderName;
	std::uint8_t commentEncrypted;
	std::uint8_t out;
};

struct JsonWalletTonConnectRequest {
	std::uint64_t sessionId;
	std::int64_t expires;
	JsonBytes topic;
	JsonBytes traceId;
	std::uint8_t accepted;
	std::uint8_t declined;
};

struct JsonPaidMessagesRefunded {
	std::int32_t messages;
	std::int64_t stars;
};

struct JsonPaidMessagesPrice {
	std::int32_t stars;
	std::uint8_t broadcastAllowed;
};

struct JsonMessageSharedContact {
	JsonBytes firstName;
	JsonBytes lastName;
	JsonBytes phoneNumber;
	JsonBytes vcardPath;
	JsonBytes vcardSize;
	std::size_t depth;
};

struct JsonMessageGeoPoint {
	JsonBytes latitude;
	JsonBytes longitude;
	JsonBytes ttl;
	std::size_t depth;
};

struct JsonMessageVenue {
	JsonBytes title;
	JsonBytes address;
	JsonBytes latitude;
	JsonBytes longitude;
	std::size_t depth;
};

struct JsonMessageGame {
	JsonBytes title;
	JsonBytes description;
	JsonBytes link;
};

struct JsonMessageInvoice {
	JsonBytes title;
	JsonBytes description;
	JsonBytes amount;
	JsonBytes currency;
	JsonBytes receiptMsgId;
	std::size_t depth;
};

struct JsonBotAllowed {
	std::uint64_t appId;
	JsonBytes app;
	JsonBytes domain;
	std::uint8_t attachMenu;
	std::uint8_t fromRequest;
};

struct JsonPhoneCall {
	std::int32_t duration;
	std::uint8_t conference;
	std::uint8_t state;
};

struct JsonGroupCall {
	std::int32_t duration;
};

struct JsonInviteToGroupCall {
	JsonBytes members;
};

struct JsonGroupCallScheduled {
	std::int64_t date;
};

struct JsonMembershipAction {
	enum Kind : std::uint8_t {
		CreateGroup = 0,
		EditGroupTitle = 1,
		InviteMembers = 2,
		RemoveMembers = 3,
		JoinGroupByLink = 4,
		CreateChannel = 5,
		MigrateFromGroup = 6,
	};

	JsonBytes title;
	JsonBytes names;
	std::uint8_t kind;
};

enum class JsonMessagePhotoKind : std::uint8_t {
	Media = 0,
	GroupEdit = 1,
	Suggestion = 2,
};

struct JsonMessagePhotoFields {
	JsonBytes path;
	std::int64_t size;
	std::int64_t ttl;
	std::int32_t width;
	std::int32_t height;
	std::uint8_t spoilered;
	JsonMessagePhotoKind kind;
};

struct JsonMessageOrigins {
	JsonBytes from;
	JsonBytes fromId;
	JsonBytes author;
	JsonBytes forwardedFrom;
	JsonBytes forwardedFromId;
	JsonBytes savedFrom;
	JsonBytes replyToMessageId;
	JsonBytes replyToPeerId;
	JsonBytes viaBot;
};

struct JsonDialogHeader {
	JsonBytes name;
	std::uint64_t id;
	std::int32_t type;
};

struct JsonListBlock {
	JsonBytes items;
	JsonBytes listType;
	std::int32_t start;
	std::uint8_t ordered;
	std::uint8_t reversed;
	std::uint8_t hasStart;
};

struct JsonQuoteBlock {
	JsonBytes content;
	JsonBytes caption;
	std::uint8_t hasBlocks;
	std::uint8_t pullquote;
};

struct JsonTableBlock {
	JsonBytes title;
	JsonBytes rows;
	std::uint8_t bordered;
	std::uint8_t striped;
	std::uint8_t compact;
};

struct JsonDetailsBlock {
	JsonBytes title;
	JsonBytes blocks;
	std::uint8_t open;
};

struct JsonPersonalInfo {
	std::uint64_t userId;
	JsonBytes firstName;
	JsonBytes lastName;
	JsonBytes phoneNumber;
	JsonBytes username;
	JsonBytes bio;
};

struct JsonPhotoBlock {
	JsonBytes url;
	JsonBytes caption;
	const JsonRichField *fields;
	std::size_t fieldCount;
	std::uint64_t photoId;
	std::uint64_t webpageId;
	std::uint8_t hasWebpageId;
	std::uint8_t spoiler;
};

enum class JsonDocumentBlockKind : std::uint8_t {
	Video = 0,
	Audio = 1,
	File = 2,
};

struct JsonDocumentBlock {
	JsonBytes caption;
	const JsonRichField *fields;
	std::size_t fieldCount;
	std::uint64_t documentId;
	JsonDocumentBlockKind kind;
	std::uint8_t autoplay;
	std::uint8_t loop;
	std::uint8_t spoiler;
};

struct JsonPaymentSent {
	std::uint64_t amount;
	JsonBytes currency;
	JsonBytes replyToPeerId;
	std::int32_t replyToMsgId;
	std::uint8_t recurringUsed;
	std::uint8_t recurringInit;
};

struct JsonPaymentRefunded {
	std::uint64_t amount;
	JsonBytes currency;
	JsonBytes peerName;
	JsonBytes peerId;
	JsonBytes chargeId;
};

struct JsonGiftPremium {
	JsonBytes cost;
	std::int32_t days;
};

struct JsonGiftCode {
	JsonBytes code;
	JsonBytes boostPeerId;
	std::int32_t days;
	std::uint8_t unclaimed;
	std::uint8_t viaGiveaway;
};

struct JsonGiftCredits {
	JsonBytes cost;
	std::int64_t whole;
	std::int64_t nano;
	std::uint8_t ton;
	std::uint8_t hasAmount;
};

struct JsonPrizeStars {
	JsonBytes peerId;
	JsonBytes peerName;
	std::uint64_t amount;
	JsonBytes transactionId;
	std::int32_t giveawayMsgId;
	std::uint8_t isUnclaimed;
};

struct JsonGiveawayServiceResults {
	std::int32_t winners;
	std::int32_t unclaimed;
	std::uint8_t credits;
};

struct JsonRichCaption {
	JsonBytes text;
	JsonBytes credit;
};

struct JsonRichMessage {
	JsonBytes blocks;
	std::uint8_t rtl;
	std::uint8_t part;
};

struct JsonRichGalleryBlock {
	JsonBytes content;
	JsonBytes caption;
	std::uint8_t kind;
};

struct JsonRichMapBlock {
	JsonBytes geo;
	JsonBytes zoom;
	JsonBytes width;
	JsonBytes height;
	JsonBytes caption;
	std::uint8_t input;
};

struct JsonRequestedPeer {
	const std::uint64_t *peers;
	std::size_t count;
	std::size_t depth;
	std::int32_t buttonId;
};

struct JsonGeoProximityReached {
	JsonBytes from;
	JsonBytes fromId;
	JsonBytes to;
	JsonBytes toId;
	std::int32_t distance;
};

enum class JsonProseBlockKind : std::uint8_t {
	Heading = 0,
	Paragraph = 1,
	Footer = 2,
	Thinking = 3,
	AuthorDate = 4,
	Code = 5,
	Divider = 6,
	Anchor = 7,
	Math = 8,
	Channel = 9,
	RelatedArticles = 10,
	ButtonRow = 11,
	Unsupported = 12,
	Unknown = 13,
};

struct JsonProseBlock {
	JsonBytes first;
	JsonBytes second;
	JsonBytes third;
	JsonProseBlockKind kind;
};

struct JsonMessageHeader {
	JsonBytes id;
	JsonBytes date;
	JsonBytes dateUnixtime;
	JsonBytes edited;
	JsonBytes editedUnixtime;
	std::uint8_t unsupported;
	std::uint8_t service;
	std::uint8_t hasEdited;
};

struct JsonTopicEdit {
	JsonBytes title;
	std::uint64_t iconEmojiId;
	std::uint8_t hasIcon;
};

enum class JsonReplyActionKind : std::uint8_t {
	Pin,
	Score,
	SetWallpaper,
	SetSameWallpaper,
};

struct JsonReplyAction {
	JsonBytes replyToPeerId;
	std::int32_t replyToMsgId;
	std::int32_t score;
	JsonReplyActionKind action;
};

struct JsonRichNode {
	JsonBytes text;
	JsonBytes additional;
	std::uint64_t id;
	std::uint64_t subtreeSize;
	std::uint64_t firstExtra;
	std::uint64_t extraCount;
	std::int32_t width;
	std::int32_t height;
	JsonRichKind kind;
	std::uint8_t dateFlags;
};

extern "C" {

// Each call borrows its input and invokes the sink once with temporary bytes.
using JsonWrite = void (*)(void *, const char *, std::size_t) noexcept;

void desktop_export_json_string(
	JsonBytes value,
	JsonWrite write,
	void *context);
void desktop_export_json_object(
	const JsonField *fields,
	std::size_t count,
	std::size_t depth,
	JsonWrite write,
	void *context);
void desktop_export_json_array_parts(
	std::size_t depth,
	JsonWrite write,
	void *context) noexcept;
void desktop_export_json_array(
	const JsonBytes *items,
	std::size_t count,
	std::size_t depth,
	JsonWrite write,
	void *context);
void desktop_export_json_text(
	const JsonTextPart *parts,
	std::size_t count,
	std::size_t depth,
	std::uint8_t serializeToObjects,
	JsonWrite write,
	void *context);
void desktop_export_json_text_pair(
	const JsonTextPart *parts,
	std::size_t count,
	std::size_t depth,
	JsonWriteFields write,
	void *context);
void desktop_export_json_rich_text(
	const JsonRichNode *nodes,
	std::uint64_t count,
	const JsonRichField *extras,
	std::uint64_t extraCount,
	std::uint64_t depth,
	std::uint8_t omitType,
	JsonWrite write,
	void *context);
void desktop_export_json_button_action(
	const JsonButtonAction *action,
	std::size_t depth,
	JsonWrite write,
	void *context) noexcept;
void desktop_export_json_list_items(
	const JsonRichListItem *items,
	std::size_t count,
	std::size_t depth,
	JsonWrite write,
	void *context) noexcept;
void desktop_export_json_table_rows(
	const std::size_t *rowSizes,
	std::size_t rowCount,
	const JsonTableCell *cells,
	std::size_t cellCount,
	std::size_t depth,
	JsonWrite write,
	void *context);
void desktop_export_json_keyboard_rows(
	const std::size_t *rowSizes,
	std::size_t rowCount,
	const JsonKeyboardButton *buttons,
	std::size_t buttonCount,
	std::size_t depth,
	JsonWrite write,
	void *context);
void desktop_export_json_reactions(
	const JsonReaction *reactions,
	std::size_t reactionCount,
	const JsonRecentReaction *recents,
	std::size_t recentCount,
	std::size_t depth,
	JsonWrite write,
	void *context);
void desktop_export_json_poll(
	JsonBytes question,
	std::uint8_t closed,
	std::int32_t totalVoters,
	const JsonPollAnswer *answers,
	std::size_t count,
	std::size_t depth,
	JsonWrite write,
	void *context);

void desktop_export_json_todo_list(
	JsonBytes title,
	std::uint8_t othersCanAppend,
	std::uint8_t othersCanComplete,
	const JsonTodoItem *items,
	std::size_t count,
	std::size_t depth,
	JsonWrite write,
	void *context);

void desktop_export_json_todo_items(
	const JsonTodoItem *items,
	std::size_t count,
	std::size_t depth,
	JsonWrite write,
	void *context);

void desktop_export_json_todo_completion_ids(
	const std::int32_t *ids,
	std::size_t count,
	JsonWrite write,
	void *context);
void desktop_export_json_sessions(
	const JsonSession *items,
	std::size_t count,
	std::size_t depth,
	JsonWrite write,
	void *context);

void desktop_export_json_web_sessions(
	const JsonWebSession *items,
	std::size_t count,
	std::size_t depth,
	JsonWrite write,
	void *context);
void desktop_export_json_saved_contacts(
	const JsonSavedContact *contacts,
	std::size_t count,
	std::size_t depth,
	JsonWrite write,
	void *context);

void desktop_export_json_frequent_contacts(
	const JsonFrequentContact *contacts,
	std::size_t count,
	std::size_t depth,
	JsonWrite write,
	void *context);
void desktop_export_json_other_data_batch(
	const JsonOtherDataToken *tokens,
	std::size_t count,
	JsonOtherDataState *state,
	JsonWrite write,
	void *context) noexcept;
void desktop_export_json_related_articles(
	const JsonRelatedArticle *articles,
	std::size_t count,
	std::size_t depth,
	JsonWrite write,
	void *context);
void desktop_export_json_rich_channel(
	const JsonRichChannel *channel,
	std::size_t depth,
	JsonWrite write,
	void *context) noexcept;
void desktop_export_json_rich_map_point(
	const JsonRichMapPoint *point,
	std::size_t depth,
	JsonWrite write,
	void *context) noexcept;
void desktop_export_json_userpics_slice(
	const JsonUserpicSliceItem *items,
	std::size_t count,
	std::size_t depth,
	std::uint8_t had_item,
	JsonWrite write,
	void *context);

void desktop_export_json_stories_slice(
	const JsonStorySliceItem *items,
	std::size_t count,
	std::size_t depth,
	std::uint8_t had_item,
	JsonWrite write,
	void *context);
void desktop_export_json_giveaway_start(
	const JsonGiveawayStart *input,
	std::size_t depth,
	JsonWrite write,
	void *context);

void desktop_export_json_giveaway_results(
	const JsonGiveawayResults *input,
	std::size_t depth,
	JsonWrite write,
	void *context);
void desktop_export_json_document_metadata(
	const JsonDocumentMetadata *input,
	JsonWriteFields write,
	void *context) noexcept;
void desktop_export_json_star_gift_action(
	const JsonStarGiftAction *input,
	JsonWriteFields write,
	void *context) noexcept;

void desktop_export_json_suggested_post_approval(
	const JsonSuggestedPostApproval *input,
	JsonWriteFields write,
	void *context) noexcept;

void desktop_export_json_suggested_post_success(
	const JsonActionPrice *price,
	JsonWriteFields write,
	void *context) noexcept;

void desktop_export_json_suggested_post_refund(
	std::uint8_t payerInitiated,
	JsonWriteFields write,
	void *context) noexcept;
void desktop_export_json_embed(
	const JsonEmbed *embed,
	std::size_t depth,
	JsonWrite write,
	void *context) noexcept;

void desktop_export_json_embed_post(
	const JsonEmbedPost *post,
	std::size_t depth,
	JsonWrite write,
	void *context) noexcept;
void desktop_export_json_gram_transfer(
	const JsonGramTransfer *input,
	JsonWriteFields write,
	void *context) noexcept;

void desktop_export_json_ton_connect_request(
	const JsonWalletTonConnectRequest *input,
	JsonWriteFields write,
	void *context) noexcept;

void desktop_export_json_paid_messages_refund(
	const JsonPaidMessagesRefunded *input,
	JsonWriteFields write,
	void *context) noexcept;

void desktop_export_json_paid_messages_price_change(
	const JsonPaidMessagesPrice *input,
	JsonWriteFields write,
	void *context) noexcept;
void desktop_export_json_message_shared_contact(
	const JsonMessageSharedContact *input,
	JsonWriteFields write,
	void *context) noexcept;

void desktop_export_json_message_geo_point(
	const JsonMessageGeoPoint *input,
	JsonWriteFields write,
	void *context) noexcept;

void desktop_export_json_message_venue(
	const JsonMessageVenue *input,
	JsonWriteFields write,
	void *context) noexcept;

void desktop_export_json_message_game(
	const JsonMessageGame *input,
	JsonWriteFields write,
	void *context) noexcept;

void desktop_export_json_message_invoice(
	const JsonMessageInvoice *input,
	JsonWriteFields write,
	void *context) noexcept;
void desktop_export_json_bot_allowed(
	const JsonBotAllowed *input,
	JsonWriteFields write,
	void *context);

void desktop_export_json_secure_values_sent(
	const std::int32_t *types,
	std::size_t count,
	std::size_t depth,
	JsonWriteFields write,
	void *context);
void desktop_export_json_phone_call(
	const JsonPhoneCall *input,
	JsonWriteFields write,
	void *context) noexcept;

void desktop_export_json_group_call(
	const JsonGroupCall *input,
	JsonWriteFields write,
	void *context) noexcept;

void desktop_export_json_invite_to_group_call(
	const JsonInviteToGroupCall *input,
	JsonWriteFields write,
	void *context) noexcept;

void desktop_export_json_group_call_scheduled(
	const JsonGroupCallScheduled *input,
	JsonWriteFields write,
	void *context) noexcept;
void desktop_export_json_membership_action(
	const JsonMembershipAction *input,
	JsonWriteFields write,
	void *context);

void desktop_export_json_message_photo_fields(
	const JsonMessagePhotoFields *input,
	JsonWriteFields write,
	void *context);
void desktop_export_json_message_origins(
	const JsonMessageOrigins *input,
	JsonWriteFields write,
	void *context);
void desktop_export_json_dialog_header(
	const JsonDialogHeader *input,
	std::size_t depth,
	std::uint8_t singlePeer,
	std::uint8_t hadItem,
	JsonWrite write,
	void *context);
void desktop_export_json_list_block(
	const JsonListBlock *block,
	std::size_t depth,
	JsonWrite write,
	void *context) noexcept;

void desktop_export_json_quote_block(
	const JsonQuoteBlock *block,
	std::size_t depth,
	JsonWrite write,
	void *context) noexcept;

void desktop_export_json_table_block(
	const JsonTableBlock *block,
	std::size_t depth,
	JsonWrite write,
	void *context) noexcept;

void desktop_export_json_details_block(
	const JsonDetailsBlock *block,
	std::size_t depth,
	JsonWrite write,
	void *context) noexcept;
void desktop_export_json_personal(
	JsonPersonalInfo input,
	std::size_t depth,
	bool hadItem,
	JsonWrite write,
	void *context);
void desktop_export_json_photo_block(
	const JsonPhotoBlock *block,
	std::size_t depth,
	JsonWrite write,
	void *context) noexcept;

void desktop_export_json_document_block(
	const JsonDocumentBlock *block,
	std::size_t depth,
	JsonWrite write,
	void *context) noexcept;
void desktop_export_json_payment_sent(
	const JsonPaymentSent *input,
	JsonWriteFields write,
	void *context);

void desktop_export_json_payment_refunded(
	const JsonPaymentRefunded *input,
	JsonWriteFields write,
	void *context);

void desktop_export_json_gift_premium(
	const JsonGiftPremium *input,
	JsonWriteFields write,
	void *context);

void desktop_export_json_gift_code(
	const JsonGiftCode *input,
	JsonWriteFields write,
	void *context);

void desktop_export_json_gift_credits(
	const JsonGiftCredits *input,
	JsonWriteFields write,
	void *context);

void desktop_export_json_prize_stars(
	const JsonPrizeStars *input,
	JsonWriteFields write,
	void *context);

void desktop_export_json_giveaway_service_results(
	const JsonGiveawayServiceResults *input,
	JsonWriteFields write,
	void *context);
void desktop_export_json_rich_caption(
	const JsonRichCaption *value,
	std::size_t depth,
	JsonWrite write,
	void *context) noexcept;

void desktop_export_json_rich_message(
	const JsonRichMessage *value,
	std::size_t depth,
	JsonWrite write,
	void *context) noexcept;

void desktop_export_json_rich_gallery_block(
	const JsonRichGalleryBlock *value,
	std::size_t depth,
	JsonWrite write,
	void *context) noexcept;

void desktop_export_json_rich_map_block(
	const JsonRichMapBlock *value,
	std::size_t depth,
	JsonWrite write,
	void *context) noexcept;
void desktop_export_json_requested_peer(
	const JsonRequestedPeer *input,
	JsonWriteFields write,
	void *context);

void desktop_export_json_geo_proximity_reached(
	const JsonGeoProximityReached *input,
	JsonWriteFields write,
	void *context);
void desktop_export_json_prose_block(
	const JsonProseBlock *block,
	std::size_t depth,
	JsonWrite write,
	void *context);
void desktop_export_json_message_header(
	const JsonMessageHeader *input,
	JsonWriteFields write,
	void *context);
void desktop_export_json_topic_create(
	JsonBytes title,
	JsonWriteFields write,
	void *context);

void desktop_export_json_topic_edit(
	const JsonTopicEdit *input,
	JsonWriteFields write,
	void *context);
void desktop_export_json_section_start(
	JsonBytes name,
	JsonBytes about,
	std::size_t depth,
	std::uint8_t hadItem,
	std::uint8_t streamed,
	JsonWrite write,
	void *context);
void desktop_export_json_reply_action(
	const JsonReplyAction *input,
	JsonWriteFields write,
	void *context);
void desktop_export_json_item_start(
	const JsonBytes *key,
	std::size_t depth,
	std::uint8_t hadItem,
	JsonWrite write,
	void *context);
void desktop_export_json_close(
	std::size_t depth,
	std::uint8_t delimiter,
	JsonWrite write,
	void *context);

} // extern "C"
} // namespace Export::Output::details
