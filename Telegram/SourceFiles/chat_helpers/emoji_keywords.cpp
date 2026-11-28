/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "chat_helpers/emoji_keywords.h"

#include "chat_helpers/emoji_keywords_rust.h"

#include "apiwrap.h"
#include "base/platform/base_platform_info.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "emoji_suggestions_helper.h"
#include "lang/lang_cloud_manager.h"
#include "lang/lang_instance.h"
#include "lang/lang_keys.h"
#include "main/main_domain.h"
#include "main/main_session.h"
#include "ui/emoji_config.h"

#include <QtGui/QGuiApplication>

namespace ChatHelpers {
namespace {

constexpr auto kRefreshEach = 60 * 60 * crl::time(1000); // 1 hour.
constexpr auto kKeepNotUsedLangPacksCount = 4;
constexpr auto kKeepNotUsedInputLanguagesCount = 4;

using namespace Ui::Emoji;

using Result = EmojiKeywords::Result;

using namespace EmojiKeywordsRust;
using LangPackData = std::unique_ptr<
	Dictionary,
	decltype(&td_emoji_keywords_free)>;

[[nodiscard]] LangPackData EmptyDictionary() {
	return { td_emoji_keywords_new(), &td_emoji_keywords_free };
}

[[nodiscard]] Text ViewText(const QString &text) {
	return {
		text.isNull()
			? nullptr
			: reinterpret_cast<const char16_t*>(text.constData()),
		std::size_t(text.size()),
	};
}

[[nodiscard]] QString CopyText(Text text) {
	if (!text.size) {
		return text.data ? u""_q : QString();
	}
	return QString(reinterpret_cast<const QChar*>(text.data), text.size);
}

[[nodiscard]] std::uintptr_t EmojiToken(EmojiPtr emoji) {
	return emoji ? reinterpret_cast<std::uintptr_t>(emoji) : 0;
}

class KeywordChanges final {
public:
	void addKey(QString key, bool remove) {
		_changes.push_back({
			store(std::move(key)),
			nullptr,
			0,
			std::uint8_t(remove),
		});
	}

	void addEntry(QString text, EmojiPtr emoji) {
		_entries.push_back({ EmojiToken(emoji), store(std::move(text)) });
		++_changes.back().count;
	}

	void apply(Dictionary *dictionary, int version) {
		auto offset = std::size_t(0);
		for (auto &change : _changes) {
			if (change.count) {
				change.entries = _entries.data() + offset;
				offset += change.count;
			}
		}
		td_emoji_keywords_apply(
			dictionary, version, _changes.data(), _changes.size());
	}

private:
	[[nodiscard]] Text store(QString text) {
		_text.push_back(std::move(text));
		return ViewText(_text.back());
	}

	std::deque<QString> _text;
	std::vector<Entry> _entries;
	std::vector<Change> _changes;
};

[[nodiscard]] bool MustAddPostfix(const QString &text) {
	if (text.size() != 1) {
		return false;
	}
	const auto code = text[0].unicode();
	return (code == 0x2122U) || (code == 0xA9U) || (code == 0xAEU);
}

[[nodiscard]] bool SkipExactKeyword(
		const QString &language,
		const QString &word) {
	if ((word.size() == 1) && !word[0].isLetter()) {
		return true;
	} else if (word == u"10"_q) {
		return true;
	} else if (language != u"en"_q) {
		return false;
	} else if ((word.size() == 1)
		&& (word[0] != '$')
		&& (word[0].unicode() != 8364)) { // Euro.
		return true;
	} else if ((word.size() == 2)
		&& (word != u"us"_q)
		&& (word != u"uk"_q)
		&& (word != u"hi"_q)
		&& (word != u"ok"_q)) {
		return true;
	}
	return false;
}

[[nodiscard]] EmojiPtr FindExact(const QString &text) {
	auto length = 0;
	const auto result = Find(text, &length);
	return (length < text.size()) ? nullptr : result;
}

void CreateCacheFilePath() {
	QDir().mkpath(internal::CacheFileFolder() + u"/keywords"_q);
}

[[nodiscard]] QString CacheFilePath(QString id) {
	static const auto BadSymbols = QRegularExpression("[^a-zA-Z0-9_\\.\\-]");
	id.replace(BadSymbols, QString());
	if (id.isEmpty()) {
		return QString();
	}
	return internal::CacheFileFolder() + u"/keywords/"_q + id;
}

[[nodiscard]] EmojiPtr ResolveKeywordEmoji(const QString &text) {
	return FindExact(MustAddPostfix(text)
		? (text + QChar(Ui::Emoji::kPostfix))
		: text);
}

[[nodiscard]] LangPackData ReadLocalCache(const QString &id) {
	auto result = EmptyDictionary();
	auto file = QFile(CacheFilePath(id));
	if (!file.open(QIODevice::ReadOnly)) {
		return result;
	}
	auto changes = KeywordChanges();
	auto stream = QDataStream(&file);
	stream.setVersion(QDataStream::Qt_5_1);
	auto version = qint32();
	auto count = qint32();
	stream
		>> version
		>> count;
	if (version < 0 || count < 0 || stream.status() != QDataStream::Ok) {
		return result;
	}
	for (auto i = 0; i != count; ++i) {
		auto key = QString();
		auto size = qint32();
		stream
			>> key
			>> size;
		if (size < 0 || stream.status() != QDataStream::Ok) {
			return result;
		}
		changes.addKey(std::move(key), false);
		for (auto j = 0; j != size; ++j) {
			auto text = QString();
			stream >> text;
			if (stream.status() != QDataStream::Ok) {
				return result;
			}
			const auto emoji = ResolveKeywordEmoji(text);
			if (!emoji) {
				return result;
			}
			changes.addEntry(std::move(text), emoji);
		}
	}
	changes.apply(result.get(), version);
	return result;
}

void WriteLocalCache(const QString &id, const Dictionary *dictionary) {
	td_emoji_keywords_snapshot(dictionary, &id, [](
			const void *context,
			std::int32_t version,
			const Change *keys,
			std::size_t count) noexcept {
		if (!version && !count) {
			return;
		}
		CreateCacheFilePath();
		auto file = QFile(CacheFilePath(*static_cast<const QString*>(context)));
		if (!file.open(QIODevice::WriteOnly)) {
			return;
		}
		auto stream = QDataStream(&file);
		stream.setVersion(QDataStream::Qt_5_1);
		stream << qint32(version) << qint32(count);
		for (auto i = std::size_t(0); i != count; ++i) {
			const auto &key = keys[i];
			stream << CopyText(key.key) << qint32(key.count);
			for (auto j = std::size_t(0); j != key.count; ++j) {
				stream << CopyText(key.entries[j].text);
			}
		}
	});
}

[[nodiscard]] std::vector<Result> LegacySuggestions(const QString &query) {
	const auto badSuggestionChar = [](QChar ch) {
		return (ch < 'a' || ch > 'z')
			&& (ch < 'A' || ch > 'Z')
			&& (ch < '0' || ch > '9')
			&& (ch != '_')
			&& (ch != '-')
			&& (ch != '+');
	};
	if (ranges::any_of(query, badSuggestionChar)) {
		return {};
	}

	const auto suggestions = GetSuggestions(QStringToUTF16(query));
	auto result = std::vector<Result>();
	result.reserve(suggestions.size());
	for (const auto &suggestion : suggestions) {
		result.push_back({
			Find(QStringFromUTF16(suggestion.emoji())),
			QStringFromUTF16(suggestion.label()),
			QStringFromUTF16(suggestion.replacement()),
		});
	}
	return result;
}

void ApplyDifference(
		Dictionary *dictionary,
		const QVector<MTPEmojiKeyword> &keywords,
		int version) {
	auto changes = KeywordChanges();
	const auto append = [&](const auto &keyword, bool remove) {
		const auto word = qs(keyword.vkeyword()).toLower().trimmed();
		if (word.isEmpty()) {
			return;
		}
		changes.addKey(word, remove);
		for (const auto &value : keyword.vemoticons().v) {
			auto text = qs(value);
			const auto emoji = remove ? nullptr : ResolveKeywordEmoji(text);
			if (!remove && !emoji) {
				LOG(("API Warning: emoji %1 is not supported, word: %2."
					).arg(text, word));
			} else {
				changes.addEntry(std::move(text), emoji);
			}
		}
	};
	for (const auto &keyword : keywords) {
		keyword.match([&](const MTPDemojiKeyword &keyword) {
			append(keyword, false);
		}, [&](const MTPDemojiKeywordDeleted &keyword) {
			append(keyword, true);
		});
	}
	changes.apply(dictionary, version);
}

} // namespace

class EmojiKeywords::LangPack final {
public:
	using Delegate = details::EmojiKeywordsLangPackDelegate;

	LangPack(not_null<Delegate*> delegate, const QString &id);
	LangPack(const LangPack &other) = delete;
	LangPack &operator=(const LangPack &other) = delete;
	~LangPack();

	[[nodiscard]] QString id() const;

	void refresh();
	void apiChanged();

	[[nodiscard]] Locale queryLocale(
		const QString &normalized,
		bool exact) const;
	[[nodiscard]] int maxQueryLength() const;

private:
	enum class State {
		ReadingCache,
		PendingRequest,
		Requested,
		Refreshed,
	};

	void readLocalCache();
	void applyDifference(const MTPEmojiKeywordsDifference &result);
	void applyData(LangPackData &&data);

	not_null<Delegate*> _delegate;
	QString _id;
	State _state = State::ReadingCache;
	LangPackData _data = EmptyDictionary();
	crl::time _lastRefreshTime = 0;
	mtpRequestId _requestId = 0;
	base::binary_guard _guard;

};

EmojiKeywords::LangPack::LangPack(
	not_null<Delegate*> delegate,
	const QString &id)
: _delegate(delegate)
, _id(id) {
	readLocalCache();
}

EmojiKeywords::LangPack::~LangPack() {
	if (_requestId) {
		if (const auto api = _delegate->api()) {
			api->request(_requestId).cancel();
		}
	}
}

void EmojiKeywords::LangPack::readLocalCache() {
	const auto id = _id;
	auto callback = crl::guard(_guard.make_guard(), [=](
			LangPackData &&result) {
		applyData(std::move(result));
		refresh();
	});
	crl::async([id, callback = std::move(callback)]() mutable {
		crl::on_main([
			callback = std::move(callback),
			result = ReadLocalCache(id)
		]() mutable {
			callback(std::move(result));
		});
	});
}

QString EmojiKeywords::LangPack::id() const {
	return _id;
}

void EmojiKeywords::LangPack::refresh() {
	if (_state != State::Refreshed) {
		return;
	} else if (_lastRefreshTime > 0
		&& crl::now() - _lastRefreshTime < kRefreshEach) {
		return;
	}
	const auto api = _delegate->api();
	if (!api) {
		_state = State::PendingRequest;
		return;
	}
	_state = State::Requested;
	const auto send = [&](auto &&request) {
		return api->request(
			std::move(request)
		).done([=](const MTPEmojiKeywordsDifference &result) {
			_requestId = 0;
			_lastRefreshTime = crl::now();
			applyDifference(result);
		}).fail([=] {
			_requestId = 0;
			_lastRefreshTime = crl::now();
		}).send();
	};
	const auto version = td_emoji_keywords_version(_data.get());
	_requestId = (version > 0)
		? send(MTPmessages_GetEmojiKeywordsDifference(
			MTP_string(_id),
			MTP_int(version)))
		: send(MTPmessages_GetEmojiKeywords(
			MTP_string(_id)));
}

void EmojiKeywords::LangPack::applyDifference(
		const MTPEmojiKeywordsDifference &result) {
	result.match([&](const MTPDemojiKeywordsDifference &data) {
		const auto code = qs(data.vlang_code());
		const auto version = data.vversion().v;
		const auto &keywords = data.vkeywords().v;
		if (code != _id) {
			LOG(("API Error: Bad lang_code for emoji keywords %1 -> %2").arg(
				_id,
				code));
			td_emoji_keywords_reset_version(_data.get());
			_state = State::Refreshed;
			return;
		} else if (keywords.isEmpty()
			&& td_emoji_keywords_version(_data.get()) >= version) {
			_state = State::Refreshed;
			return;
		}
		const auto id = _id;
		// Rust shares the immutable dictionary until the worker applies changes.
		auto copy = LangPackData(
			td_emoji_keywords_clone(_data.get()),
			&td_emoji_keywords_free);
		auto callback = crl::guard(_guard.make_guard(), [=](
				LangPackData &&result) {
			applyData(std::move(result));
		});
		crl::async([=,
			copy = std::move(copy),
			callback = std::move(callback)]() mutable {
			ApplyDifference(copy.get(), keywords, version);
			WriteLocalCache(id, copy.get());
			crl::on_main([
				result = std::move(copy),
				callback = std::move(callback)
			]() mutable {
				callback(std::move(result));
			});
		});
	});
}

void EmojiKeywords::LangPack::applyData(LangPackData &&data) {
	_data = std::move(data);
	_state = State::Refreshed;
	_delegate->langPackRefreshed();
}

void EmojiKeywords::LangPack::apiChanged() {
	if (_state == State::Requested && !_delegate->api()) {
		_requestId = 0;
	} else if (_state != State::PendingRequest) {
		return;
	}
	_state = State::Refreshed;
	refresh();
}

Locale EmojiKeywords::LangPack::queryLocale(
		const QString &normalized,
		bool exact) const {
	return {
		_data.get(),
		std::uint8_t(exact && SkipExactKeyword(_id, normalized)),
	};
}

int EmojiKeywords::LangPack::maxQueryLength() const {
	return int(td_emoji_keywords_max_length(_data.get()));
}

EmojiKeywords::EmojiKeywords() {
	crl::on_main(&_guard, [=] {
		handleSessionChanges();
	});
}

EmojiKeywords::~EmojiKeywords() = default;

not_null<details::EmojiKeywordsLangPackDelegate*> EmojiKeywords::delegate() {
	return static_cast<details::EmojiKeywordsLangPackDelegate*>(this);
}

ApiWrap *EmojiKeywords::api() {
	return _api;
}

void EmojiKeywords::langPackRefreshed() {
	_refreshed.fire({});
}

void EmojiKeywords::handleSessionChanges() {
	Core::App().domain().activeSessionValue( // #TODO multi someSessionValue
	) | rpl::map([](Main::Session *session) {
		return session ? &session->api() : nullptr;
	}) | rpl::on_next([=](ApiWrap *api) {
		apiChanged(api);
	}, _lifetime);
}

void EmojiKeywords::apiChanged(ApiWrap *api) {
	_api = api;
	if (_api) {
		crl::on_main(&_api->session(), crl::guard(&_guard, [=] {
			Lang::CurrentCloudManager().firstLanguageSuggestion(
			) | rpl::filter([=] {
				// Refresh with the suggested language if we already were asked.
				return !_data.empty();
			}) | rpl::on_next([=] {
				refresh();
			}, _suggestedChangeLifetime);
		}));
	} else {
		_langsRequestId = 0;
		_suggestedChangeLifetime.destroy();
	}
	for (const auto &[language, item] : _data) {
		item->apiChanged();
	}
}

void EmojiKeywords::refresh() {
	auto list = languages();
	if (_localList != list) {
		_localList = std::move(list);
		refreshRemoteList();
	} else {
		refreshFromRemoteList();
	}
}

std::vector<QString> EmojiKeywords::languages() {
	if (!_api) {
		return {};
	}
	refreshInputLanguages();

	auto result = std::vector<QString>();
	const auto yield = [&](const QString &language) {
		result.push_back(language);
	};
	const auto yieldList = [&](const QStringList &list) {
		result.insert(end(result), list.begin(), list.end());
	};
	yield(Lang::Id());
	yield(Lang::DefaultLanguageId());
	yield(Lang::CurrentCloudManager().suggestedLanguage());
	yield(Platform::SystemLanguage());
	yieldList(QLocale::system().uiLanguages());
	for (const auto &list : _inputLanguages) {
		yieldList(list);
	}
	ranges::sort(result);
	return result;
}

void EmojiKeywords::refreshInputLanguages() {
	const auto method = QGuiApplication::inputMethod();
	if (!method) {
		return;
	}
	const auto list = method->locale().uiLanguages();
	const auto i = ranges::find(_inputLanguages, list);
	if (i != end(_inputLanguages)) {
		std::rotate(i, i + 1, end(_inputLanguages));
	} else {
		if (_inputLanguages.size() >= kKeepNotUsedInputLanguagesCount) {
			_inputLanguages.pop_front();
		}
		_inputLanguages.push_back(list);
	}
}

rpl::producer<> EmojiKeywords::refreshed() const {
	return _refreshed.events();
}

std::vector<Result> EmojiKeywords::query(
		const QString &query,
		bool exact) const {
	const auto normalized = query.toLower();
	if (normalized.isEmpty()) {
		return {};
	}
	auto locales = std::vector<Locale>();
	locales.reserve(_data.size());
	for (const auto &[language, item] : _data) {
		locales.push_back(item->queryLocale(normalized, exact));
	}
	const auto legacy = exact ? std::vector<Result>() : LegacySuggestions(query);
	auto suggestions = std::vector<Match>();
	suggestions.reserve(legacy.size());
	for (const auto &entry : legacy) {
		suggestions.push_back({
			EmojiToken(entry.emoji),
			ViewText(entry.label),
			ViewText(entry.replacement),
		});
	}
	auto result = std::vector<Result>();
	td_emoji_keywords_query(
		locales.data(),
		locales.size(),
		ViewText(normalized),
		std::uint8_t(exact),
		suggestions.data(),
		suggestions.size(),
		&result,
		[](void *context, const Match *matches, std::size_t count) noexcept {
			auto &result = *static_cast<std::vector<Result>*>(context);
			result.reserve(count);
			for (auto i = std::size_t(0); i != count; ++i) {
				const auto &match = matches[i];
				result.push_back({
					reinterpret_cast<EmojiPtr>(match.emoji),
					CopyText(match.label),
					CopyText(match.replacement),
				});
			}
		});
	return result;
}

std::vector<Result> EmojiKeywords::queryMine(
		const QString &query,
		bool exact) const {
	return ApplyVariants(PrioritizeRecent(this->query(query, exact)));
}

std::vector<Result> EmojiKeywords::PrioritizeRecent(
		std::vector<Result> list) {
	const auto &recent = Core::App().settings().recentEmoji();
	auto recentTokens = std::vector<std::uintptr_t>();
	recentTokens.reserve(recent.size());
	for (const auto &item : recent) {
		if (const auto emoji = std::get_if<EmojiPtr>(&item.id.data)) {
			const auto original = (*emoji)->original();
			recentTokens.push_back(EmojiToken(original ? original : *emoji));
		}
	}
	auto matches = std::vector<std::uintptr_t>();
	matches.reserve(list.size());
	for (const auto &item : list) {
		matches.push_back(EmojiToken(item.emoji));
	}
	auto order = std::vector<std::size_t>(list.size());
	td_emoji_keywords_rank(
		matches.data(),
		matches.size(),
		recentTokens.data(),
		recentTokens.size(),
		order.data());
	auto result = std::vector<Result>();
	result.reserve(list.size());
	for (const auto index : order) {
		result.push_back(std::move(list[index]));
	}
	return result;
}

std::vector<Result> EmojiKeywords::ApplyVariants(std::vector<Result> list) {
	const auto &settings = Core::App().settings();
	for (auto &item : list) {
		item.emoji = settings.lookupEmojiVariant(item.emoji);
	}
	return list;
}

int EmojiKeywords::maxQueryLength() const {
	if (_data.empty()) {
		return 0;
	}
	auto &&lengths = _data | ranges::views::transform([](const auto &pair) {
		return pair.second->maxQueryLength();
	});
	return *ranges::max_element(lengths);
}

void EmojiKeywords::refreshRemoteList() {
	if (!_api) {
		_localList.clear();
		setRemoteList({});
		return;
	}
	_api->request(base::take(_langsRequestId)).cancel();
	auto languages = QVector<MTPstring>();
	for (const auto &id : _localList) {
		languages.push_back(MTP_string(id));
	}
	_langsRequestId = _api->request(MTPmessages_GetEmojiKeywordsLanguages(
		MTP_vector<MTPstring>(languages)
	)).done([=](const MTPVector<MTPEmojiLanguage> &result) {
		setRemoteList(ranges::views::all(
			result.v
		) | ranges::views::transform([](const MTPEmojiLanguage &language) {
			return language.match([&](const MTPDemojiLanguage &language) {
				return qs(language.vlang_code());
			});
		}) | ranges::to_vector);
		_langsRequestId = 0;
	}).fail([=] {
		_langsRequestId = 0;
	}).send();
}

void EmojiKeywords::setRemoteList(std::vector<QString> &&list) {
	if (_remoteList == list) {
		return;
	}
	_remoteList = std::move(list);
	for (auto i = begin(_data); i != end(_data);) {
		if (ranges::find(_remoteList, i->first) != end(_remoteList)) {
			++i;
		} else {
			if (_notUsedData.size() >= kKeepNotUsedLangPacksCount) {
				_notUsedData.pop_front();
			}
			_notUsedData.push_back(std::move(i->second));
			i = _data.erase(i);
		}
	}
	refreshFromRemoteList();
}

void EmojiKeywords::refreshFromRemoteList() {
	for (const auto &id : _remoteList) {
		if (const auto i = _data.find(id); i != end(_data)) {
			i->second->refresh();
			continue;
		}
		const auto i = ranges::find(
			_notUsedData,
			id,
			[](const std::unique_ptr<LangPack> &p) { return p->id(); });
		if (i != end(_notUsedData)) {
			_data.emplace(id, std::move(*i));
			_notUsedData.erase(i);
		} else {
			_data.emplace(
				id,
				std::make_unique<LangPack>(delegate(), id));
		}
	}
}

} // namespace ChatHelpers
