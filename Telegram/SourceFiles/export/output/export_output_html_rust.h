/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <QtCore/QByteArray>

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace Export::Output::HtmlRust {

struct Bytes {
	const char *data = nullptr;
	std::size_t size = 0;

	Bytes() = default;
	Bytes(std::string_view value) : data(value.data()), size(value.size()) {
	}
	Bytes(const char *value) : Bytes(std::string_view(value)) {
	}
	Bytes(const QByteArray &value)
	: data(value.constData()), size(std::size_t(value.size())) {
	}
};

struct Attribute {
	Bytes name;
	Bytes value;
};

struct ButtonInput {
	Bytes type;
	Bytes style;
	Bytes value;
	Bytes forwardText;
	const Bytes *peers;
	std::size_t peerCount;
	std::uint64_t userId;
	std::int32_t buttonId;
	bool inlineButton;
	bool hasPeers;
	bool requiresPassword;
	bool samePeer;
};

struct ListInput {
	Bytes listType;
	std::int32_t start;
	bool ordered;
	bool reversed;
	bool hasStart;
};

struct ListItemInput {
	Bytes num;
	Bytes itemType;
	std::int32_t value;
	bool hasValue;
	bool blocks;
	bool task;
	bool checked;
};

struct TableCell {
	std::int32_t colspan;
	std::int32_t rowspan;
	std::uint8_t alignment;
	std::uint8_t verticalAlignment;
	bool header;
};

struct GallerySize {
	std::int32_t width;
	std::int32_t height;
};

struct GalleryRect {
	std::int32_t x;
	std::int32_t y;
	std::int32_t width;
	std::int32_t height;
};

struct SlideshowPlan {
	GallerySize size;
	std::size_t count;
	bool controls;
};

struct PollRow {
	Bytes text;
	std::int32_t votes;
	bool chosen;
};

struct PollCard {
	Bytes title;
	Bytes note;
	std::size_t depth;
	std::int32_t totalVotes;
	bool showTotal;
};

struct GiveawayTags {
	Bytes title;
	Bytes titleClose;
	Bytes body;
	Bytes bodyClose;
};

struct GiveawayStartInput {
	std::uint64_t credits;
	std::int32_t quantity;
	std::int32_t months;
	bool all;
	bool anyChannel;
	bool anyGroup;
	std::size_t channelCount;
	Bytes additionalPrize;
	Bytes date;
	const Bytes *countries;
	std::size_t countryCount;
};

struct GiveawayResultsInput {
	std::uint64_t credits;
	std::int32_t winnersCount;
	std::int32_t unclaimedCount;
	Bytes link;
	const Bytes *winners;
	std::size_t winnerCount;
};

struct ArticleInput {
	Bytes title;
	Bytes author;
	Bytes date;
	Bytes description;
	Bytes fileDescription;
	std::uint64_t webpageId;
	std::uint64_t photoId;
	std::int64_t publishedDate;
	std::int32_t index;
	bool hasPhoto;
	bool hasDate;
};

struct ArticlePlan {
	Bytes title;
	Bytes cardDescription;
};

struct SessionDates {
	Bytes lastActive;
	Bytes created;
};

struct SessionInput {
	Bytes applicationName;
	Bytes applicationVersion;
	Bytes deviceModel;
	Bytes platform;
	Bytes systemVersion;
	Bytes ip;
	Bytes region;
	Bytes country;
	SessionDates dates;
};

struct WebSessionInput {
	Bytes domain;
	Bytes platform;
	Bytes browser;
	Bytes ip;
	Bytes region;
	Bytes botUsername;
	SessionDates dates;
};

struct SessionEntry {
	Bytes name;
	Bytes subname;
	Bytes location;
	Bytes lastActive;
	Bytes created;
	Bytes info;
};

enum class DocumentMediaMode : std::uint32_t {
	Message,
	Audio,
	File,
};

enum class DocumentMediaTitle : std::uint32_t {
	Fixed,
	Name,
	Song,
};

enum class DocumentMediaStatus : std::uint32_t {
	Fixed,
	Duration,
	DurationAndSize,
	Size,
};

struct DocumentMediaInput {
	DocumentMediaMode mode;
	bool selfDestructing;
	bool hasId;
	bool hasFile;
	bool hasName;
	bool hasPerformer;
	bool hasSongTitle;
	bool sticker;
	bool videoMessage;
	bool voiceMessage;
	bool animated;
	bool videoFile;
	bool audioFile;
};

struct DocumentMediaPlan {
	const char *classes;
	const char *fixedTitle;
	const char *fixedStatus;
	DocumentMediaTitle title;
	DocumentMediaStatus status;
	bool useFile;
	bool useThumb;
};

struct CallMediaInput {
	bool outgoing;
	bool invitation;
	bool active;
	bool missed;
	bool busy;
	bool hasDuration;
};

struct CallMediaPlan {
	const char *classes;
	const char *status;
	bool titleFromPeer;
	bool showDuration;
};

struct ChannelReferenceInput {
	Bytes title;
	Bytes username;
	Bytes id;
	Bytes accessHash;
	std::uint8_t source;
	bool broadcast;
	bool megagroup;
	bool monoforum;
};

struct MapReferenceInput {
	Bytes latitudeText;
	Bytes longitudeText;
	Bytes zoom;
	Bytes width;
	Bytes height;
	Bytes accessHash;
	Bytes accuracyRadius;
	double latitude;
	double longitude;
	std::uint8_t source;
};

struct ReferencePlan {
	Attribute attributes[6];
	Bytes title;
	Bytes classes;
};

struct SavedContactInput {
	Bytes firstName;
	Bytes lastName;
	Bytes phone;
	Bytes date;
	std::uint64_t userId;
};

struct FrequentContactInput {
	Bytes firstName;
	Bytes lastName;
	Bytes rating;
	bool isSelf;
};

enum class ContactCategory : std::uint8_t {
	People = 0,
	InlineBots = 1,
	Calls = 2,
};

struct ContactEntry {
	Bytes firstName;
	Bytes lastName;
	Bytes fallbackName;
	Bytes details;
	Bytes info;
	Bytes tooltip;
};

enum class GiftAction : std::uint8_t {
	PaymentSent,
	PaymentRefunded,
	GiftPremium,
	GiftCredits,
	GiftCode,
	GiveawayLaunch,
	GiveawayResults,
	PrizeStars,
};

struct GiftActionInput {
	Bytes peer;
	Bytes amount;
	Bytes cost;
	Bytes invoice;
	std::int32_t count = 0;
	GiftAction action;
	bool recurringInit = false;
	bool recurringUsed = false;
	bool unclaimed = false;
	bool viaGiveaway = false;
	bool credits = false;
	bool ton = false;
};

enum class ProfileMediaKind : std::uint32_t {
	Photo = 0,
	Story = 1,
	Music = 2,
};

enum class ProfileMediaSkipReason : std::uint32_t {
	None = 0,
	Unavailable = 1,
	FileType = 2,
	FileSize = 3,
};

struct ProfileMediaInput {
	Bytes path;
	Bytes size;
	Bytes expires;
	Bytes title;
	Bytes filename;
	Bytes performer;
	ProfileMediaSkipReason skipReason;
	bool pinned;
};

struct ProfileMediaEntry {
	Bytes path;
	Bytes name;
	Bytes info;
	const Bytes *details;
	std::size_t detailCount;
};

struct TodoCompletionsInput {
	Bytes from;
	Bytes reply;
	const int *completed;
	std::size_t completedCount;
	const int *incompleted;
	std::size_t incompletedCount;
};

struct TodoAppendTasksInput {
	Bytes from;
	const Bytes *tasks;
	std::size_t count;
};

struct PollAnswerActionInput {
	Bytes from;
	Bytes option;
	bool added;
};

struct GiftOfferInput {
	Bytes title;
	Bytes otherName;
	Bytes deadline;
	std::int64_t whole;
	std::int64_t nano;
	std::int32_t number;
	bool ton;
	bool out;
	bool outcome;
	bool expired;
	bool accepted;
	bool declined;
};

struct ThumbnailSize {
	std::int32_t width;
	std::int32_t height;
};

struct EmbedInput {
	Bytes url;
	std::uint64_t posterPhotoId;
	std::int32_t width;
	std::int32_t height;
	bool hasUrl;
	bool hasPoster;
	bool hasWidth;
	bool hasHeight;
	bool fullWidth;
	bool allowScrolling;
};

struct EmbedCard {
	Bytes title;
	Bytes classes;
};

struct EmbedPlan {
	EmbedCard card;
	bool poster;
	bool source;
	bool cardUrl;
};

struct EmbedPostInput {
	Bytes author;
	Bytes url;
	std::uint64_t webpageId;
	std::uint64_t authorPhotoId;
	std::int64_t date;
	bool hasItems;
	bool itemsEndMedia;
};

struct PaidMessagesRefundedInput {
	Bytes peer;
	Bytes stars;
	Bytes messages;
	bool out;
};

struct PaidMessagesPriceInput {
	Bytes stars;
	bool channel;
	bool broadcastAllowed;
};

struct SuggestedPostSuccessInput {
	Bytes price;
	bool ton;
};

struct GramTransferInput {
	Bytes amount;
	Bytes peer;
	Bytes address;
	Bytes provider;
	Bytes transactionId;
	Bytes comment;
	Bytes encryptedOpen;
	Bytes encryptedClose;
	bool out;
};

struct WalletTonConnectRequestInput {
	Bytes topic;
	bool accepted;
	bool declined;
};

struct DialogCardInput {
	std::uint32_t type = 0;
	std::int32_t count = 0;
	std::uint8_t outgoing = 0;
};

struct DialogCardPlan {
	Bytes typeLabel;
	Bytes fallbackName;
	Bytes firstNameOverride;
	Bytes countText;
	std::uint8_t useLastName = 0;
	std::uint8_t savedMessagesColor = 0;
	std::uint8_t link = 0;
};

struct MessageContactInput {
	Bytes firstName;
	Bytes lastName;
	Bytes phone;
	bool hasVcard;
};

struct MessagePointInput {
	Bytes latitude;
	Bytes longitude;
	bool valid;
};

struct MessageLocationInput {
	MessagePointInput point;
	bool live;
};

struct MessageVenueInput {
	MessagePointInput point;
	Bytes title;
	Bytes address;
};

struct MessageGameInput {
	Bytes title;
	Bytes description;
	Bytes domain;
	Bytes username;
	Bytes shortName;
	bool isBot;
};

struct MessageMediaCard {
	Bytes title;
	Bytes description;
	Bytes status;
	Bytes classes;
	Bytes link;
};

using WriteMessageMediaCard = void (*)(void *, const MessageMediaCard *);

struct BotAllowedInput {
	Bytes app;
	Bytes domain;
	bool attachMenu;
	bool fromRequest;
	bool hasApp;
};

enum class MembershipAction : std::uint8_t {
	ChatCreate,
	ChatEditTitle,
	ChatEditPhoto,
	ChatDeletePhoto,
	ChatAddUser,
	ChatDeleteUser,
	ChatJoinedByLink,
	ChannelCreate,
	ChatMigrateTo,
	ChannelMigrateFrom,
};

struct MembershipInput {
	MembershipAction action;
	Bytes from;
	Bytes title;
	Bytes members;
	bool isChannel = false;
	bool hasMembers = false;
};

struct GeoProximityInput {
	Bytes from;
	Bytes to;
	std::int32_t distance;
	bool from_self;
	bool to_self;
};

struct GroupCallInput {
	Bytes from;
	Bytes duration;
	bool is_channel;
};

struct GroupCallInviteInput {
	Bytes from;
	Bytes invitees;
};

struct MessagesTtlInput {
	Bytes from;
	std::int64_t period;
	bool is_channel;
};

struct GroupCallScheduledInput {
	Bytes from;
	Bytes date;
	bool is_channel;
};

struct KeyboardButtonInput {
	Bytes text;
	Bytes copyContent;
	Bytes href;
	bool url;
};

struct KeyboardButtonPlan {
	Bytes escapedText;
	Bytes href;
	Bytes onclick;
	bool separator;
};

struct ReactionRow {
	std::size_t recentCount;
	std::uint32_t count;
	bool paid;
	bool active;
	bool showCount = false;
	const char *classes = nullptr;
};

struct PersonalRows {
	Bytes firstName;
	Bytes lastName;
	Bytes phoneNumber;
	Bytes username;
	Bytes bio;
};

struct UserpicInput {
	Bytes image;
	Bytes link;
	Bytes firstInitial;
	Bytes lastInitial;
	Bytes tooltip;
	std::size_t depth;
	std::int32_t pixelSize;
	std::uint8_t colorIndex;
	bool hasImage;
	bool hasLink;
};

struct MediaEntryRow {
	Bytes link;
	Bytes title;
	Bytes info;
	const Bytes *details;
	std::size_t detailCount;
	std::size_t depth;
	bool hasLink;
};

struct StoryEntryRow {
	MediaEntryRow row;
	Bytes image;
	Bytes caption;
	std::int32_t width;
	std::int32_t height;
	bool hasImage;
};

struct GenericListEntryBody {
	Bytes info;
	Bytes name;
	Bytes subname;
	const Bytes *details;
	std::size_t detailCount;
	std::size_t depth;
};

struct SummarySection {
	Bytes label;
	Bytes sectionType;
	Bytes link;
	std::size_t depth;
	std::int32_t count;
};

struct RichCaptionMarkup {
	Bytes text;
	Bytes credit;
	std::size_t depth = 0;
};

struct RichSourceAttribution {
	Bytes source;
	Bytes href;
	std::size_t depth = 0;
	bool embedPost = false;
};

struct GenericMediaCard {
	Bytes classes;
	Bytes href;
	Bytes thumb;
	Bytes title;
	Bytes description;
	Bytes status;
	std::size_t depth;
	bool hasLink;
	bool hasThumb;
};

enum class LinkedMediaKind : std::uint32_t {
	Sticker = 0,
	Animated = 1,
	VideoFile = 2,
	Photo = 3,
};

struct LinkedMediaInput {
	Bytes link;
	Bytes thumb;
	Bytes style;
	Bytes duration;
	std::size_t depth;
	LinkedMediaKind kind;
};

struct PageHeaderInput {
	Bytes header;
	Bytes path;
	std::size_t depth;
	bool linked;
};

struct PaginationInput {
	Bytes path;
	std::size_t depth;
	bool next;
};

struct MessageLinkInput {
	Bytes path;
	Bytes text;
	std::int32_t messageId;
	bool local;
};

struct TopicEditInput {
	Bytes actor;
	Bytes title;
	std::uint64_t iconEmojiId;
	bool hasIcon;
};

struct ForwardedHeaderInput {
	Bytes senderName;
	Bytes escapedVia;
	Bytes dateTitle;
	Bytes dateText;
	std::size_t depth;
};

struct MessageReplyInput {
	Bytes linkHtml;
	std::size_t depth;
	bool anotherChat;
};

struct TextEntityInput {
	Bytes text;
	Bytes href;
	std::uint32_t kind = 0;
	bool unavailableEmoji = false;
};

enum class RichLeafKind : std::uint8_t {
	Fallback = 0,
	Divider = 1,
	Anchor = 2,
	DisplayMath = 3,
	InlineMath = 4,
	InlineImage = 5,
};

enum class RichLinkKind : std::uint8_t {
	Plain,
	Url,
	Hashtag,
	BotCommand,
	Cashtag,
	MentionName,
};

struct RichLinkMarkup {
	Bytes href;
	Bytes action;
	std::uint64_t id;
	RichLinkKind kind;
	bool active;
};

struct RichLeafMarkup {
	Bytes text;
	Bytes fallbackKind;
	std::size_t depth = 0;
	std::uint64_t documentId = 0;
	std::int32_t width = 0;
	std::int32_t height = 0;
	RichLeafKind kind = RichLeafKind::Fallback;
};

struct RichAuthorDate {
	Bytes datetime;
	Bytes label;
	std::int64_t date;
};

struct RichFigure {
	enum Kind : std::uint8_t {
		Photo = 0,
		Video = 1,
		Audio = 2,
		File = 3,
	};

	std::uint64_t mediaId;
	std::uint64_t webpageId = 0;
	Kind kind;
	std::uint8_t hasWebpageId = 0;
	std::uint8_t autoplay = 0;
	std::uint8_t looping = 0;
	std::uint8_t spoiler = 0;
};

struct HistoryCalendarTime {
	std::int32_t hour;
	std::int32_t minute;
};

struct HistoryCalendarDateTime {
	std::int32_t day;
	std::int32_t month;
	std::int32_t year;
	HistoryCalendarTime time;
};

struct SuggestedPostApprovalInput {
	Bytes from;
	Bytes price;
	HistoryCalendarDateTime calendar;
	Bytes comment;
	bool rejected;
	bool ton;
	bool scheduled;
};

struct MessageHeaderInput {
	Bytes dateTitle;
	HistoryCalendarTime time;
	Bytes senderName;
	Bytes escapedVia;
	std::size_t depth;
	bool showSender;
};

struct RichCustomEmoji {
	Bytes documentId;
	Bytes alt;
	Bytes href;
	Bytes onclick;
	bool linked = false;
	bool inert = false;
};

struct ServiceRowInput {
	Bytes body;
	Bytes avatar;
	std::size_t depth;
	std::int32_t messageId;
	bool hasAvatar;
};

struct ProseBlock {
	enum Kind : std::uint8_t {
		Heading,
		Paragraph,
		Footer,
		Thinking,
	};

	std::int32_t level = 0;
	Kind kind = Heading;
};

struct ReplyActionInput {
	Bytes from;
	Bytes reply;
	std::int32_t score;
	bool isScore;
};

enum class AdminAction : std::uint8_t {
	DisableSharing,
	EnableSharing,
	RequestSharing,
	NewCreatorPending,
	ChangeCreator,
	ManagedBotCreated,
};

using Write = void (*)(void *, const char *, std::size_t);

// All buffers are borrowed for the duration of the call. The sink consumes
// the output synchronously and owns any storage needed after it returns.
extern "C" {

void tg_export_html_open_page_shell(
	Bytes stylesheet,
	Bytes script,
	void *context,
	Write write);

void tg_export_html_open_rich_button(
	const ButtonInput &input,
	Bytes tag,
	Bytes href,
	void *context,
	Write write);

const char *tg_export_html_open_rich_list(
	const ListInput &input,
	std::size_t depth,
	void *context,
	Write write);

const char *tg_export_html_open_rich_list_item(
	const ListItemInput &input,
	bool ordered,
	std::size_t depth,
	void *context,
	Write write);

void tg_export_html_open_rich_quote(
	bool pullquote,
	bool blocks,
	std::size_t depth,
	void *context,
	Write write);

void tg_export_html_open_rich_details(
	bool open,
	std::size_t depth,
	void *context,
	Write write);

void tg_export_html_open_table(
	bool bordered,
	bool striped,
	bool compact,
	std::size_t depth,
	void *context,
	Write write);

void tg_export_html_open_table_cells(
	const TableCell *cells,
	std::size_t count,
	std::size_t depth,
	std::size_t *sizes,
	void *context,
	Write write);

bool tg_export_html_plan_collage(
	GalleryRect *layout,
	std::size_t layoutCount,
	std::size_t itemCount,
	GallerySize *size);

bool tg_export_html_plan_slideshow(
	const GallerySize *sizes,
	std::size_t count,
	SlideshowPlan *plan);

void tg_export_html_render_slideshow_controls(
	std::size_t count,
	std::size_t depth,
	void *context,
	Write write);

void tg_export_html_poll_card(
	const PollRow *rows,
	std::size_t count,
	const PollCard &card,
	void *context,
	Write write);

void tg_export_html_giveaway_start(
	const GiveawayTags &tags,
	const GiveawayStartInput &input,
	void *context,
	Write write);

void tg_export_html_giveaway_results(
	const GiveawayTags &tags,
	const GiveawayResultsInput &input,
	void *context,
	Write write);

void tg_export_html_open_related_article(
	const ArticleInput &input,
	ArticlePlan &plan,
	std::size_t depth,
	void *opening,
	void *afterCard,
	void *status,
	Write write);

void tg_export_html_session_entries(
	const SessionInput *rows,
	std::size_t count,
	void *context,
	void (*write)(void*, std::size_t, const SessionEntry*));

void tg_export_html_web_session_entries(
	const WebSessionInput *rows,
	std::size_t count,
	void *context,
	void (*write)(void*, std::size_t, const SessionEntry*));

DocumentMediaPlan tg_export_html_plan_document_media(
	DocumentMediaInput input);

CallMediaPlan tg_export_html_plan_call_media(CallMediaInput input);

void tg_export_html_plan_channel_reference(
	const ChannelReferenceInput &input,
	ReferencePlan &plan,
	void *statusContext,
	void (*write)(void *, const char *, std::size_t));

void tg_export_html_plan_map_reference(
	const MapReferenceInput &input,
	ReferencePlan &plan,
	void *statusContext,
	void *targetContext,
	void (*write)(void *, const char *, std::size_t));

void tg_export_html_saved_contact_entries(
	const SavedContactInput *rows,
	std::size_t count,
	std::uint64_t idMask,
	void *context,
	void (*write)(void *, std::size_t, const ContactEntry *));

void tg_export_html_frequent_contact_entries(
	const FrequentContactInput *rows,
	std::size_t count,
	ContactCategory category,
	void *context,
	void (*write)(void *, std::size_t, const ContactEntry *));

void tg_export_html_gift_action(
	const GiftActionInput &input,
	void *context,
	Write write);

void tg_export_html_profile_media_entries(
	ProfileMediaKind kind,
	std::size_t count,
	void *context,
	bool (*read)(void *, std::size_t, ProfileMediaInput *),
	void (*write)(void *, std::size_t, const ProfileMediaEntry *));

void tg_export_html_todo_completions(
	const TodoCompletionsInput &input,
	void *context,
	Write write);
void tg_export_html_todo_append_tasks(
	const TodoAppendTasksInput &input,
	void *context,
	Write write);
void tg_export_html_poll_answer_action(
	const PollAnswerActionInput &input,
	void *context,
	Write write);

void tg_export_html_gift_offer(
	const GiftOfferInput &input,
	void *context,
	Write write);

ThumbnailSize tg_export_html_thumbnail_size(
	ThumbnailSize size,
	ThumbnailSize maximum,
	ThumbnailSize photoMinimum,
	bool expandForRetina,
	ThumbnailSize (*scale)(ThumbnailSize, ThumbnailSize));

void tg_export_html_open_embed(
	const EmbedInput &input,
	EmbedPlan &plan,
	std::size_t depth,
	void *context,
	Write write);
void tg_export_html_open_embed_post(
	const EmbedPostInput &input,
	EmbedCard &card,
	std::size_t depth,
	void *context,
	Write write);

void tg_export_html_paid_messages_refunded(
	const PaidMessagesRefundedInput &input,
	void *context,
	Write write);

void tg_export_html_paid_messages_price(
	const PaidMessagesPriceInput &input,
	void *context,
	Write write);

void tg_export_html_suggested_post_approval(
	const SuggestedPostApprovalInput &input,
	void *context,
	Write write);

void tg_export_html_suggested_post_success(
	const SuggestedPostSuccessInput &input,
	void *context,
	Write write);

void tg_export_html_suggested_post_refund(
	bool payerInitiated,
	void *context,
	Write write);

void tg_export_html_gram_transfer(
	const GramTransferInput &input,
	void *context,
	Write write);

void tg_export_html_wallet_ton_connect_request(
	const WalletTonConnectRequestInput &input,
	void *context,
	Write write);

void tg_export_html_plan_dialog_card(
	DialogCardInput input,
	void *context,
	void (*write)(void *, const DialogCardPlan *));

bool tg_export_html_message_contact(
	const MessageContactInput &input,
	void *context,
	WriteMessageMediaCard write);

void tg_export_html_message_location(
	const MessageLocationInput &input,
	void *context,
	WriteMessageMediaCard write);

void tg_export_html_message_venue(
	const MessageVenueInput &input,
	void *context,
	WriteMessageMediaCard write);

void tg_export_html_message_game(
	const MessageGameInput &input,
	void *context,
	WriteMessageMediaCard write);

void tg_export_html_bot_allowed(
	const BotAllowedInput &input,
	void *context,
	Write write);

void tg_export_html_secure_values_sent(
	const std::int32_t *types,
	std::size_t count,
	void *context,
	Write write);

void tg_export_html_membership(
	const MembershipInput &input,
	void *context,
	Write write);

void tg_export_html_geo_proximity(
	const GeoProximityInput &input,
	void *number_context,
	Bytes (*format_distance)(void *, std::int32_t, bool),
	void *context,
	Write write);

void tg_export_html_group_call(
	const GroupCallInput &input,
	void *context,
	Write write);

void tg_export_html_group_call_invite(
	const GroupCallInviteInput &input,
	void *context,
	Write write);

void tg_export_html_messages_ttl(
	const MessagesTtlInput &input,
	void *context,
	Write write);

void tg_export_html_group_call_scheduled(
	const GroupCallScheduledInput &input,
	void *context,
	Write write);

void tg_export_html_plan_keyboard(
	const KeyboardButtonInput *buttons,
	std::size_t buttonCount,
	const std::size_t *rowSizes,
	std::size_t rowCount,
	void *context,
	void (*write)(void *, const KeyboardButtonPlan *, std::size_t));

void tg_export_html_reactions(ReactionRow *rows, std::size_t count);

void tg_export_html_personal_rows(
	PersonalRows input,
	std::size_t depth,
	void *context,
	Write write);

void tg_export_html_userpic(
	const UserpicInput &input,
	void *context,
	Write write);

void tg_export_html_story_entry_row(
	const StoryEntryRow &input,
	void *context,
	Write write);

void tg_export_html_audio_entry_row(
	const MediaEntryRow &input,
	void *context,
	Write write);

void tg_export_html_generic_list_entry_body(
	const GenericListEntryBody &input,
	void *context,
	Write write);

void tg_export_html_summary_section(
	const SummarySection &input,
	void *context,
	Write write);

void tg_export_html_rich_caption(
	const RichCaptionMarkup &input,
	void *context,
	Write write);

void tg_export_html_source_attribution(
	const RichSourceAttribution &input,
	void *context,
	Write write);

void tg_export_html_generic_media(
	const GenericMediaCard &input,
	void *context,
	Write write);

void tg_export_html_linked_media(
	const LinkedMediaInput &input,
	void *context,
	Write write);

void tg_export_html_render_page_header(
	const PageHeaderInput &input,
	void *context,
	Write write);

void tg_export_html_render_pagination(
	const PaginationInput &input,
	void *context,
	Write write);

void tg_export_html_render_message_link(
	const MessageLinkInput &input,
	void *context,
	Write write);

void tg_export_html_topic_create(
	Bytes actor,
	Bytes title,
	void *context,
	Write write);

void tg_export_html_topic_edit(
	const TopicEditInput &input,
	void *context,
	Write write);

void tg_export_html_message_header(
	const MessageHeaderInput &input,
	void *context,
	Write write);

void tg_export_html_forwarded_header(
	const ForwardedHeaderInput &input,
	void *context,
	Write write);

void tg_export_html_message_reply(
	const MessageReplyInput &input,
	void *context,
	Write write);

void tg_export_html_text_entities(
	const TextEntityInput *parts,
	std::size_t count,
	Bytes domain,
	void *context,
	Write write);

void tg_export_html_rich_leaf(
	const RichLeafMarkup &input,
	void *context,
	Write write);

void tg_export_html_rich_author_date(
	const RichAuthorDate &input,
	void *context,
	Write write);

void tg_export_html_open_rich_figure(
	const RichFigure &input,
	std::uint64_t depth,
	void *context,
	Write write);

void tg_export_html_history_calendar(
	const HistoryCalendarDateTime &date,
	bool includeTime,
	void *context,
	Write write);

void tg_export_html_rich_custom_emoji(
	const RichCustomEmoji &input,
	void *context,
	Write write);

void tg_export_html_service_row(
	const ServiceRowInput &input,
	void *context,
	Write write);

Bytes tg_export_html_open_prose_block(
	const ProseBlock &input,
	std::uint64_t depth,
	void *context,
	Write write);

void tg_export_html_reply_action(
	const ReplyActionInput &input,
	void *context,
	Write write);

void tg_export_html_admin_action(
	AdminAction action,
	Bytes from,
	Bytes peer,
	void *context,
	Write write);

void tg_export_html_open_rich_link(
	const RichLinkMarkup &input,
	void *context,
	Write write);

void tg_export_html_escape(
	Bytes value, bool linkify, void *context, Write write);
void tg_export_html_list(
	const Bytes *values, std::size_t count, void *context, Write write);
void tg_export_html_open_tag(
	Bytes name,
	const Attribute *attributes,
	std::size_t count,
	std::size_t indent,
	bool block,
	bool empty,
	void *context,
	Write write);

} // extern "C"
} // namespace Export::Output::HtmlRust
