/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "data/data_cloud_themes.h"

#include "data/data_cloud_themes_bridge.h"

#include "api/api_premium.h"
#include "apiwrap.h"
#include "data/data_document.h"
#include "data/data_document_media.h"
#include "data/data_file_origin.h"
#include "data/data_session.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "media/view/media_view_open_common.h"
#include "ui/boxes/confirm_box.h"
#include "window/themes/window_theme.h"
#include "window/themes/window_theme_editor_box.h"
#include "window/themes/window_theme_preview.h"
#include "window/themes/window_themes_chat.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"

#include <array>
#include <utility>

namespace Data {
namespace {

constexpr auto kFirstReloadTimeout = 10 * crl::time(1000);
constexpr auto kReloadTimeout = 3600 * crl::time(1000);
constexpr auto kGiftThemesLimit = 24;

[[nodiscard]] bool SamePaper(
		const std::optional<WallPaper> &was,
		const std::optional<WallPaper> &now) {
	return (was.has_value() == now.has_value())
		&& (!was || was->key() == now->key());
}

constexpr auto kSettingsTypes = std::array{
	CloudThemeType::Dark,
	CloudThemeType::Light,
};

template <typename Predicate>
[[nodiscard]] std::size_t FindTheme(
		const std::vector<CloudTheme> &list,
		Predicate predicate) {
	const auto matches = [&](std::size_t index) {
		return predicate(list[index]);
	};
	return tdesktop_cloud_theme_find(
		list.size(),
		&matches,
		[](const void *context, std::size_t index) -> std::uint8_t {
			return (*static_cast<const decltype(matches)*>(context))(index);
		});
}

[[nodiscard]] std::size_t FindThemeById(
		const std::vector<CloudTheme> &list,
		uint64 id) {
	return FindTheme(list, [&](const CloudTheme &theme) {
		return theme.id == id;
	});
}

[[nodiscard]] std::size_t FindThemeByEmoji(
		const std::vector<CloudTheme> &list,
		EmojiPtr emoji) {
	return FindTheme(list, [&](const CloudTheme &theme) {
		return Ui::Emoji::Find(theme.emoticon) == emoji;
	});
}

using ThemeSettings = base::flat_map<CloudThemeType, CloudTheme::Settings>;

[[nodiscard]] bool SameThemeSettings(
		const ThemeSettings &was,
		const ThemeSettings &now) {
	const auto variants = [](const ThemeSettings &settings) {
		auto mask = std::uint8_t(0);
		for (auto index = std::size_t(0);
				index != kSettingsTypes.size();
				++index) {
			if (settings.find(kSettingsTypes[index]) != end(settings)) {
				mask |= (1 << index);
			}
		}
		return mask;
	};
	const auto equal = [&](std::size_t index) {
		const auto type = kSettingsTypes[index];
		const auto &settings = was.find(type)->second;
		const auto &other = now.find(type)->second;
		return settings.accentColor == other.accentColor
			&& settings.outgoingAccentColor == other.outgoingAccentColor
			&& settings.outgoingMessagesColors == other.outgoingMessagesColors
			&& SamePaper(settings.paper, other.paper);
	};
	return tdesktop_cloud_theme_same_settings(
		variants(was),
		variants(now),
		&equal,
		[](const void *context, std::size_t index) -> std::uint8_t {
			return (*static_cast<const decltype(equal)*>(context))(index);
		});
}

[[nodiscard]] ThemeSettings ParseThemeSettings(
		not_null<Main::Session*> session,
		const QVector<MTPThemeSettings> &list,
		bool gift) {
	auto result = ThemeSettings();
	for (const auto &fields : list) {
		const auto &data = fields.data();
		const auto dark = data.vbase_theme().match([](const MTPDbaseThemeNight &) {
			return true;
		}, [](const MTPDbaseThemeTinted &) {
			return true;
		}, [](const auto &) {
			return false;
		});
		const auto type = dark ? CloudThemeType::Dark : CloudThemeType::Light;
		auto paper = data.vwallpaper()
			? WallPaper::Create(session, *data.vwallpaper())
			: std::nullopt;
		const auto accent = Ui::ColorFromSerialized(data.vaccent_color());
		auto outgoing = Ui::MaybeColorFromSerialized(data.voutbox_accent_color());
		const auto colors = data.vmessage_colors();
		if (gift && tdesktop_cloud_theme_gift_accent_fallback(
				dark,
				outgoing.has_value(),
				bool(colors))) {
			outgoing = accent;
		}
		auto messages = std::vector<QColor>();
		if (colors) {
			for (const auto &color : colors->v) {
				messages.push_back(Ui::ColorFromSerialized(color));
			}
		}
		// Even duplicate variants materialize their wallpaper before emplace.
		result.emplace(type, CloudTheme::Settings{
			.paper = std::move(paper),
			.accentColor = accent,
			.outgoingAccentColor = outgoing,
			.outgoingMessagesColors = std::move(messages),
		});
	}
	return result;
}

bool IsTestingColors/* = false*/;

[[nodiscard]] Window::SessionController *ChatThemeWindow(
		not_null<Main::Session*> session) {
	const auto &windows = session->windows();
	if (windows.empty()) {
		return nullptr;
	}
	const auto primary = ranges::find_if(windows, [](
			not_null<Window::SessionController*> window) {
		return window->isPrimary();
	});
	return (primary != end(windows)) ? *primary : windows.front();
}

} // namespace

CloudTheme CloudTheme::Parse(
		not_null<Main::Session*> session,
		const MTPDtheme &data,
		bool parseSettings) {
	const auto document = data.vdocument();
	const auto settings = [&] {
		if (const auto fields = data.vsettings()) {
			return ParseThemeSettings(session, fields->v, false);
		}
		return ThemeSettings();
	};
	return {
		.id = data.vid().v,
		.accessHash = data.vaccess_hash().v,
		.slug = qs(data.vslug()),
		.title = qs(data.vtitle()),
		.documentId = (document
			? session->data().processDocument(*document)->id
			: DocumentId(0)),
		.createdBy = data.is_creator() ? session->userId() : UserId(0),
		.usersCount = data.vinstalls_count().value_or_empty(),
		.emoticon = qs(data.vemoticon().value_or_empty()),
		.settings = parseSettings ? settings() : ThemeSettings(),
	};
}

CloudTheme CloudTheme::Parse(
		not_null<Main::Session*> session,
		const MTPDchatThemeUniqueGift &data,
		bool parseSettings) {
	const auto gift = Api::FromTL(session, data.vgift());
	if (!gift || !gift->unique) {
		return {};
	}
	return {
		.id = gift->unique->id,
		.unique = gift->unique,
		.settings = parseSettings
			? ParseThemeSettings(session, data.vtheme_settings().v, true)
			: ThemeSettings(),
	};
}

CloudTheme CloudTheme::Parse(
		not_null<Main::Session*> session,
		const MTPTheme &data,
		bool parseSettings) {
	return data.match([&](const MTPDtheme &data) {
		return CloudTheme::Parse(session, data, parseSettings);
	});
}

QString CloudThemes::Format() {
	static const auto kResult = QString::fromLatin1("tdesktop");
	return kResult;
}

CloudThemes::CloudThemes(not_null<Main::Session*> session)
: _session(session)
, _reloadCurrentTimer([=] { reloadCurrent(); }) {
	setupReload();
}

void CloudThemes::setupReload() {
	using namespace Window::Theme;

	if (needReload()) {
		_reloadCurrentTimer.callOnce(kFirstReloadTimeout);
	} else if (!Background()->themeObject().cloud.emoticon.isEmpty()) {
		_reloadCurrentTimer.callOnce(kFirstReloadTimeout);
	}
	Background()->updates(
	) | rpl::filter([](const BackgroundUpdate &update) {
		return (update.type == BackgroundUpdate::Type::ApplyingTheme);
	}) | rpl::map([=] {
		return needReload();
	}) | rpl::on_next([=](bool need) {
		install();
		if (need) {
			scheduleReload();
		} else {
			_reloadCurrentTimer.cancel();
		}
	}, _lifetime);
}

bool CloudThemes::needReload() const {
	const auto &fields = Window::Theme::Background()->themeObject().cloud;
	return fields.id && fields.documentId;
}

void CloudThemes::install() {
	using namespace Window::Theme;

	const auto &fields = Background()->themeObject().cloud;
	auto &themeId = IsNightMode()
		? _installedNightThemeId
		: _installedDayThemeId;
	const auto cloudId = tdesktop_cloud_theme_install_id(
		fields.id,
		fields.documentId != 0,
		!fields.emoticon.isEmpty());
	if (themeId == cloudId) {
		return;
	}
	themeId = cloudId;
	using Flag = MTPaccount_InstallTheme::Flag;
	const auto flags = (IsNightMode() ? Flag::f_dark : Flag(0))
		| Flag::f_format
		| (themeId ? Flag::f_theme : Flag(0));
	_session->api().request(MTPaccount_InstallTheme(
		MTP_flags(flags),
		MTP_inputTheme(MTP_long(cloudId), MTP_long(fields.accessHash)),
		MTP_string(Format()),
		MTPBaseTheme()
	)).send();
}

void CloudThemes::reloadCurrent() {
	if (!needReload()) {
		const auto &cloud = Window::Theme::Background()->themeObject().cloud;
		if (!cloud.emoticon.isEmpty() && !cloud.settings.empty()) {
			refreshChatThemes();
		}
		return;
	}
	const auto &fields = Window::Theme::Background()->themeObject().cloud;
	_session->api().request(MTPaccount_GetTheme(
		MTP_string(Format()),
		MTP_inputTheme(MTP_long(fields.id), MTP_long(fields.accessHash))
	)).done([=](const MTPTheme &result) {
		applyUpdate(result);
	}).fail([=] {
		_reloadCurrentTimer.callOnce(kReloadTimeout);
	}).send();
}

void CloudThemes::applyUpdate(const MTPTheme &theme) {
	theme.match([&](const MTPDtheme &data) {
		const auto cloud = CloudTheme::Parse(_session, data, true);
		const auto &object = Window::Theme::Background()->themeObject();
		switch (tdesktop_cloud_theme_update(
				object.cloud.id,
				object.cloud.documentId,
				cloud.id,
				cloud.documentId,
				!cloud.settings.empty())) {
		case CloudThemeUpdate::Ignore:
			return;
		case CloudThemeUpdate::Document:
			applyFromDocument(cloud);
			return;
		case CloudThemeUpdate::Settings:
			break;
		}
		auto updated = object;
		updated.cloud = cloud;
		Window::Theme::Background()->setThemeObject(updated);
		if (const auto controller = ChatThemeWindow(_session)) {
			Window::Theme::CheckChatThemeWallPaper(controller);
		}
	});
	scheduleReload();
}

void CloudThemes::resolve(
		not_null<Window::Controller*> controller,
		const QString &slug,
		const FullMsgId &clickFromMessageId) {
	_session->api().request(_resolveRequestId).cancel();
	_resolveRequestId = _session->api().request(MTPaccount_GetTheme(
		MTP_string(Format()),
		MTP_inputThemeSlug(MTP_string(slug))
	)).done([=](const MTPTheme &result) {
		showPreview(controller, result);
	}).fail([=](const MTP::Error &error) {
		if (error.type() == u"THEME_FORMAT_INVALID"_q) {
			controller->show(Ui::MakeInformBox(tr::lng_theme_no_desktop()));
		}
	}).send();
}

void CloudThemes::showPreview(
		not_null<Window::Controller*> controller,
		const MTPTheme &data) {
	data.match([&](const MTPDtheme &data) {
		showPreview(controller, CloudTheme::Parse(_session, data, true));
	});
}

void CloudThemes::showPreview(
		not_null<Window::Controller*> controller,
		const CloudTheme &cloud) {
	if (cloud.documentId) {
		previewFromDocument(controller, cloud);
	} else if (cloud.createdBy == _session->userId()) {
		controller->show(Box(
			Window::Theme::CreateForExistingBox,
			controller,
			cloud));
	} else if (!cloud.settings.empty()) {
		const auto session = controller->sessionController();
		if (!session) {
			return;
		}
		const auto weak = base::make_weak(session);
		controller->show(Ui::MakeConfirmBox({
			.text = (cloud.title.isEmpty()
				? tr::lng_chat_theme_apply()
				: rpl::single(cloud.title)),
			.confirmed = [=](Fn<void()> close) {
				if (const auto strong = weak.get()) {
					Window::Theme::ApplyChatTheme(
						strong,
						cloud,
						Window::Theme::IsNightMode());
				}
				close();
			},
			.confirmText = tr::lng_chat_theme_apply(),
		}));
	} else {
		controller->show(Ui::MakeInformBox(tr::lng_theme_no_desktop()));
	}
}

void CloudThemes::applyFromDocument(const CloudTheme &cloud) {
	const auto document = _session->data().document(cloud.documentId);
	loadDocumentAndInvoke(_updatingFrom, cloud, document, [=](
			std::shared_ptr<Data::DocumentMedia> media) {
		const auto document = media->owner();
		auto preview = Window::Theme::PreviewFromFile(
			media->bytes(),
			document->location().name(),
			cloud);
		if (preview) {
			Window::Theme::Apply(std::move(preview));
			Window::Theme::KeepApplied();
		}
	});
}

void CloudThemes::previewFromDocument(
		not_null<Window::Controller*> controller,
		const CloudTheme &cloud) {
	const auto sessionController = controller->sessionController();
	if (!sessionController) {
		return;
	}
	const auto document = _session->data().document(cloud.documentId);
	loadDocumentAndInvoke(_previewFrom, cloud, document, [=](
			std::shared_ptr<Data::DocumentMedia> media) {
		const auto document = media->owner();
		using Open = Media::View::OpenRequest;
		controller->openInMediaView(Open(sessionController, document, cloud));
	});
}

void CloudThemes::loadDocumentAndInvoke(
		LoadingDocument &value,
		const CloudTheme &cloud,
		not_null<DocumentData*> document,
		Fn<void(std::shared_ptr<Data::DocumentMedia>)> callback) {
	const auto alreadyWaiting = (value.document != nullptr);
	if (alreadyWaiting) {
		value.document->cancel();
	}
	if (document->size > Window::Theme::kThemeFileSizeLimit) {
		value = LoadingDocument();
		return;
	}
	value.document = document;
	value.documentMedia = document->createMediaView();
	value.document->save(
		Data::FileOriginTheme(cloud.id, cloud.accessHash),
		QString());
	value.callback = std::move(callback);
	if (value.documentMedia->loaded()) {
		invokeForLoaded(value);
		return;
	}
	if (!alreadyWaiting) {
		_session->downloaderTaskFinished(
		) | rpl::filter([=, &value] {
			return value.documentMedia->loaded();
		}) | rpl::on_next([=, &value] {
			invokeForLoaded(value);
		}, value.subscription);
	}
}

void CloudThemes::invokeForLoaded(LoadingDocument &value) {
	const auto onstack = std::move(value.callback);
	auto media = std::move(value.documentMedia);
	value = LoadingDocument();
	onstack(std::move(media));
}

void CloudThemes::scheduleReload() {
	if (needReload()) {
		_reloadCurrentTimer.callOnce(kReloadTimeout);
	} else {
		_reloadCurrentTimer.cancel();
	}
}

void CloudThemes::refresh() {
	if (_refreshRequestId) {
		return;
	}
	_refreshRequestId = _session->api().request(MTPaccount_GetThemes(
		MTP_string(Format()),
		MTP_long(_hash)
	)).done([=](const MTPaccount_Themes &result) {
		_refreshRequestId = 0;
		result.match([&](const MTPDaccount_themes &data) {
			_hash = data.vhash().v;
			parseThemes(data.vthemes().v);
			_updates.fire({});
		}, [](const MTPDaccount_themesNotModified &) {
		});
	}).fail([=] {
		_refreshRequestId = 0;
	}).send();
}

void CloudThemes::parseThemes(const QVector<MTPTheme> &list) {
	_list.clear();
	_list.reserve(list.size());
	for (const auto &theme : list) {
		_list.push_back(CloudTheme::Parse(_session, theme, true));
	}
	checkCurrentTheme();
}

void CloudThemes::refreshChatThemes() {
	if (_chatThemesRequestId) {
		return;
	}
	_chatThemesRequestId = _session->api().request(MTPaccount_GetChatThemes(
		MTP_long(_chatThemesHash)
	)).done([=](const MTPaccount_Themes &result) {
		_chatThemesRequestId = 0;
		result.match([&](const MTPDaccount_themes &data) {
			_chatThemesHash = data.vhash().v;
			parseChatThemes(data.vthemes().v);
			_chatThemesUpdates.fire({});
			checkAppliedChatTheme();
		}, [](const MTPDaccount_themesNotModified &) {
		});
	}).fail([=] {
		_chatThemesRequestId = 0;
	}).send();
}

const std::vector<CloudTheme> &CloudThemes::chatThemes() const {
	return _chatThemes;
}

rpl::producer<> CloudThemes::chatThemesUpdated() const {
	return _chatThemesUpdates.events();
}

std::optional<CloudTheme> CloudThemes::themeForToken(
		const QString &token) const {
	if (token.startsWith(u"gift:"_q)) {
		const auto id = QStringView(token).mid(5).toULongLong();
		const auto i = _giftThemes.find(id);
		return (i != end(_giftThemes))
			? i->second
			: std::optional<CloudTheme>();
	}
	const auto emoji = Ui::Emoji::Find(token);
	if (!emoji) {
		return {};
	}
	const auto index = FindThemeByEmoji(_chatThemes, emoji);
	return (index != _chatThemes.size())
		? std::make_optional(_chatThemes[index])
		: std::nullopt;
}

rpl::producer<std::optional<CloudTheme>> CloudThemes::themeForTokenValue(
		const QString &token) {
	if (token.startsWith(u"gift:"_q)) {
		return rpl::single(themeForToken(token));
	}
	const auto testing = TestingColors();
	if (!Ui::Emoji::Find(token)) {
		return rpl::single<std::optional<CloudTheme>>(std::nullopt);
	} else if (auto result = themeForToken(token)) {
		if (testing) {
			return rpl::single(
				std::move(result)
			) | rpl::then(chatThemesUpdated(
			) | rpl::map([=] {
				return themeForToken(token);
			}) | rpl::filter([](const std::optional<CloudTheme> &theme) {
				return theme.has_value();
			}));
		}
		return rpl::single(std::move(result));
	}
	refreshChatThemes();
	const auto limit = tdesktop_cloud_theme_emoji_update_limit(testing);
	return rpl::single<std::optional<CloudTheme>>(
		std::nullopt
	) | rpl::then(chatThemesUpdated(
	) | rpl::map([=] {
		return themeForToken(token);
	}) | rpl::filter([](const std::optional<CloudTheme> &theme) {
		return theme.has_value();
	}) | rpl::take(limit));
}

void CloudThemes::myGiftThemesLoadMore(bool reload) {
	if (reload && !_myGiftThemesTokens.empty()) {
		_session->api().request(base::take(_myGiftThemesRequestId)).cancel();
	}
	if (_myGiftThemesRequestId || (!reload && _myGiftThemesLoaded)) {
		return;
	}
	_myGiftThemesRequestId = _session->api().request(
		MTPaccount_GetUniqueGiftChatThemes(
			MTP_string(reload ? QString() : _myGiftThemesNextOffset),
			MTP_int(kGiftThemesLimit),
			MTP_long(_myGiftThemesHash))
	).done([=](const MTPaccount_ChatThemes &result) {
		_myGiftThemesRequestId = 0;
		result.match([&](const MTPDaccount_chatThemes &data) {
			if (reload || _myGiftThemesTokens.empty()) {
				_myGiftThemesHash = data.vhash().v;
				_myGiftThemesTokens.clear();
				_myGiftThemesLoaded = false;
			}
			_session->data().processUsers(data.vusers());
			_session->data().processChats(data.vchats());
			const auto &list = data.vthemes().v;
			const auto got = int(list.size());
			_myGiftThemesTokens.reserve(_myGiftThemesTokens.size() + got);
			for (const auto &theme : list) {
				theme.match([](const MTPDchatTheme &) {
				}, [&](const MTPDchatThemeUniqueGift &data) {
					_myGiftThemesTokens.push_back(
						processGiftThemeGetToken(data));
				});
			}
			if (const auto next = data.vnext_offset()) {
				_myGiftThemesNextOffset = qs(*next);
			} else {
				_myGiftThemesLoaded = true;
			}
			_myGiftThemesUpdates.fire({});
		}, [&](const MTPDaccount_chatThemesNotModified &) {
			if (!reload) {
				_myGiftThemesLoaded = true;
				_myGiftThemesUpdates.fire({});
			}
		});
	}).fail([=] {
		_myGiftThemesRequestId = 0;
		_myGiftThemesLoaded = true;
	}).send();
}

const std::vector<QString> &CloudThemes::myGiftThemesTokens() const {
	return _myGiftThemesTokens;
}

bool CloudThemes::myGiftThemesReady() const {
	return !_myGiftThemesTokens.empty() || _myGiftThemesLoaded;
}

rpl::producer<> CloudThemes::myGiftThemesUpdated() const {
	return _myGiftThemesUpdates.events();
}

QString CloudThemes::processGiftThemeGetToken(
		const MTPDchatThemeUniqueGift &data) {
	auto parsed = CloudTheme::Parse(_session, data, true);
	if (parsed.unique) {
		const auto id = parsed.unique->id;
		_giftThemes[id] = std::move(parsed);
		return u"gift:%1"_q.arg(id);
	}
	return QString();
}

void CloudThemes::refreshChatThemesFor(const QString &token) {
	if (token.startsWith(u"gift:"_q)) {
		return;
	}
	refreshChatThemes();
}

bool CloudThemes::TestingColors() {
	return IsTestingColors;
}

void CloudThemes::SetTestingColors(bool testing) {
	IsTestingColors = testing;
}

QString CloudThemes::prepareTestingLink(const CloudTheme &theme) const {
	const auto hex = [](int value) {
		return QChar((value < 10) ? ('0' + value) : ('a' + (value - 10)));
	};
	const auto hex2 = [&](int value) {
		return QString() + hex(value / 16) + hex(value % 16);
	};
	const auto color = [&](const QColor &color) {
		return hex2(color.red()) + hex2(color.green()) + hex2(color.blue());
	};
	const auto colors = [&](const std::vector<QColor> &colors) {
		auto list = QStringList();
		for (const auto &c : colors) {
			list.push_back(color(c));
		}
		return list.join(",");
	};
	auto arguments = QStringList();
	for (const auto &[type, settings] : theme.settings) {
		const auto add = [&, type = type](const QString &value) {
			const auto prefix = (type == CloudTheme::Type::Dark)
				? u"dark_"_q
				: u""_q;
			arguments.push_back(prefix + value);
		};
		add("accent=" + color(settings.accentColor));
		if (settings.paper && !settings.paper->backgroundColors().empty()) {
			add("bg=" + colors(settings.paper->backgroundColors()));
		}
		if (settings.paper/* && settings.paper->hasShareUrl()*/) {
			add("intensity="
				+ QString::number(settings.paper->patternIntensity()));
			//const auto url = settings.paper->shareUrl(_session);
			//const auto from = url.indexOf("bg/");
			//const auto till = url.indexOf("?");
			//if (from > 0 && till > from) {
			//	add("slug=" + url.mid(from + 3, till - from - 3));
			//}
		}
		if (settings.outgoingAccentColor) {
			add("out_accent" + color(*settings.outgoingAccentColor));
		}
		if (!settings.outgoingMessagesColors.empty()) {
			add("out_bg=" + colors(settings.outgoingMessagesColors));
		}
	}
	return arguments.isEmpty()
		? QString()
		: ("tg://test_chat_theme?" + arguments.join("&"));
}

std::optional<CloudTheme> CloudThemes::updateThemeFromLink(
		const QString &emoticon,
		const QMap<QString, QString> &params) {
	const auto emoji = Ui::Emoji::Find(emoticon);
	if (!TestingColors() || !emoji) {
		return std::nullopt;
	}
	const auto index = FindThemeByEmoji(_chatThemes, emoji);
	if (index == _chatThemes.size()) {
		return std::nullopt;
	}
	const auto i = begin(_chatThemes) + index;
	const auto color = [](const QString &value) -> std::optional<QColor> {
		const auto rgb = tdesktop_cloud_theme_testing_color(
			value.utf16(),
			value.size());
		return (rgb >= 0)
			? std::make_optional(QColor(
				(rgb >> 16) & 0xFF,
				(rgb >> 8) & 0xFF,
				rgb & 0xFF))
			: std::nullopt;
	};
	const auto colors = [&](const QString &value) {
		auto list = value.split(",");
		auto result = std::vector<QColor>();
		for (const auto &single : list) {
			if (const auto c = color(single)) {
				result.push_back(*c);
			} else {
				return std::vector<QColor>();
			}
		}
		return (result.size() > 4) ? std::vector<QColor>() : result;
	};

	const auto parse = [&](CloudThemeType type) {
		const auto accent = color(params["accent"]);
		if (!accent) {
			return;
		}
		auto &settings = i->settings[type];
		settings.accentColor = *accent;
		const auto bg = colors(params["bg"]);
		settings.paper = (settings.paper && !bg.empty())
			? std::make_optional(settings.paper->withBackgroundColors(bg))
			: settings.paper;
		settings.paper = (settings.paper && params["intensity"].toInt())
			? std::make_optional(
				settings.paper->withPatternIntensity(
					params["intensity"].toInt()))
			: settings.paper;
		settings.outgoingAccentColor = color(params["out_accent"]);
		settings.outgoingMessagesColors = colors(params["out_bg"]);
	};
	const auto variants = tdesktop_cloud_theme_testing_variants(
		params.contains("dark_accent"),
		params.contains("accent"),
		!params["dark"].isEmpty());
	for (auto pending = variants; pending; pending >>= 2) {
		if (const auto variant = pending & 3) {
			parse(kSettingsTypes[variant - 1]);
		}
	}
	_chatThemesUpdates.fire({});
	return *i;
}

void CloudThemes::parseChatThemes(const QVector<MTPTheme> &list) {
	_chatThemes.clear();
	_chatThemes.reserve(list.size());
	for (const auto &theme : list) {
		_chatThemes.push_back(CloudTheme::Parse(_session, theme, true));
	}
}

void CloudThemes::checkCurrentTheme() {
	const auto &object = Window::Theme::Background()->themeObject();
	if (!object.cloud.id || !object.cloud.documentId) {
		return;
	}
	if (FindThemeById(_list, object.cloud.id) == _list.size()) {
		install();
	}
}

void CloudThemes::checkAppliedChatTheme() {
	using namespace Window::Theme;

	const auto &object = Background()->themeObject();
	const auto &cloud = object.cloud;
	if (cloud.emoticon.isEmpty() || cloud.settings.empty()) {
		return;
	}
	const auto fresh = themeForToken(cloud.emoticon);
	if (!fresh) {
		return;
	}
	const auto controller = ChatThemeWindow(_session);
	if (!controller) {
		return;
	}
	if (!SameThemeSettings(cloud.settings, fresh->settings)) {
		ApplyChatTheme(
			controller,
			*fresh,
			IsNightMode(),
			ChatThemeOwnsPaper(cloud));
		return;
	}
	auto updated = object;
	updated.cloud = *fresh;
	Background()->setThemeObject(updated);
	CheckChatThemeWallPaper(controller);
}

rpl::producer<> CloudThemes::updated() const {
	return _updates.events();
}

const std::vector<CloudTheme> &CloudThemes::list() const {
	return _list;
}

void CloudThemes::savedFromEditor(const CloudTheme &theme) {
	const auto index = FindThemeById(_list, theme.id);
	if (index != _list.size()) {
		_list[index] = theme;
	} else {
		_list.insert(begin(_list), theme);
	}
	_updates.fire({});
}

void CloudThemes::remove(uint64 cloudThemeId) {
	const auto index = FindThemeById(_list, cloudThemeId);
	if (index == _list.size()) {
		return;
	}
	const auto i = begin(_list) + index;
	_session->api().request(MTPaccount_SaveTheme(
		MTP_inputTheme(
			MTP_long(i->id),
			MTP_long(i->accessHash)),
		MTP_bool(true)
	)).send();
	_list.erase(i);
	_updates.fire({});
}

} // namespace Data
