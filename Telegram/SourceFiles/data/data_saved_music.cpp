/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "data/data_saved_music.h"

#include "data/data_saved_music_rust.h"

#include "api/api_hash.h"
#include "apiwrap.h"
#include "base/unixtime.h"
#include "data/data_document.h"
#include "data/data_file_origin.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "main/main_session.h"
#include "ui/ui_utility.h"

namespace Data {
namespace {

constexpr auto kPerPage = 50;
constexpr auto kReloadIdsEvery = 30 * crl::time(1000);

[[nodiscard]] not_null<DocumentData*> ItemDocument(
		not_null<HistoryItem*> item) {
	return item->media()->document();
}

using ItemList = std::vector<not_null<HistoryItem*>>;

[[nodiscard]] std::uintptr_t Token(const void *pointer) {
	return reinterpret_cast<std::uintptr_t>(pointer);
}

[[nodiscard]] auto ItemTokens(const ItemList &list) {
	auto result = std::vector<std::uintptr_t>();
	result.reserve(list.size());
	for (const auto item : list) {
		result.push_back(Token(item.get()));
	}
	return result;
}

void ApplyTokens(ItemList &list, const std::vector<std::uintptr_t> &tokens) {
	list.clear();
	list.reserve(tokens.size());
	for (const auto token : tokens) {
		list.emplace_back(reinterpret_cast<HistoryItem*>(token));
	}
}

void EditItems(
		ItemList &list,
		not_null<HistoryItem*> item,
		bool prepend,
		int &total) {
	auto tokens = ItemTokens(list);
	if (prepend) {
		tokens.push_back(0);
	}
	tokens.resize(tdesktop_saved_music_edit(
		tokens.data(), list.size(), Token(item.get()), prepend, &total));
	ApplyTokens(list, tokens);
}

[[nodiscard]] std::size_t FindDocument(
		const ItemList &list,
		not_null<DocumentData*> document) {
	auto tokens = std::vector<std::uintptr_t>();
	tokens.reserve(list.size());
	for (const auto item : list) {
		tokens.push_back(Token(ItemDocument(item).get()));
	}
	return tdesktop_saved_music_find(
		tokens.data(), tokens.size(), Token(document.get()));
}

} // namespace

SavedMusic::SavedMusic(not_null<Session*> owner)
: _owner(owner) {
}

SavedMusic::~SavedMusic() {
	Expects(_entries.empty());
}

void SavedMusic::clear() {
	base::take(_entries);
}

bool SavedMusic::Supported(PeerId peerId) {
	return peerId && peerIsUser(peerId);
}

not_null<HistoryItem*> SavedMusic::musicIdToMsg(
		PeerId peerId,
		Entry &entry,
		not_null<DocumentData*> id) {
	const auto i = entry.musicIdToMsg.find(id);
	if (i != end(entry.musicIdToMsg)) {
		return i->second.get();
	} else if (!entry.history) {
		entry.history = _owner->history(peerId);
	}
	return entry.musicIdToMsg.emplace(id, entry.history->makeMessage({
		.id = entry.history->nextNonHistoryEntryId(),
		.flags = (MessageFlag::FakeHistoryItem
			| MessageFlag::HasFromId
			| MessageFlag::SavedMusicItem),
		.from = entry.history->peer->id,
		.date = base::unixtime::now(),
	}, id, TextWithEntities())).first->second.get();
}

void SavedMusic::loadIds() {
	if (_loadIdsRequest
		|| (_lastReceived
			&& (crl::now() - _lastReceived < kReloadIdsEvery))) {
		return;
	}
	const auto hash = Api::CountHash(_myIds
		| ranges::views::transform([](auto id) { return DocumentId(id); }));
	_loadIdsRequest = _owner->session().api().request(
		MTPaccount_GetSavedMusicIds(MTP_long(hash))
	).done([=](const MTPaccount_SavedMusicIds &result) {
		_loadIdsRequest = 0;
		_lastReceived = crl::now();
		result.match([&](const MTPDaccount_savedMusicIds &data) {
			_myIds = data.vids().v
				| ranges::views::transform([](const MTPlong &id) {
					return std::uint64_t(id.v);
				})
				| ranges::to_vector;
		}, [](const MTPDaccount_savedMusicIdsNotModified &) {
		});
	}).fail([=] {
		_loadIdsRequest = 0;
		_lastReceived = crl::now();
	}).send();
}

bool SavedMusic::has(not_null<DocumentData*> document) const {
	return tdesktop_saved_music_has_id(
		_myIds.data(), _myIds.size(), document->id);
}

void SavedMusic::save(
		not_null<DocumentData*> document,
		Data::FileOrigin origin) {
	const auto peerId = _owner->session().userPeerId();
	auto &entry = _entries[peerId];
	if (tdesktop_saved_music_load_before_save(
			entry.list.size(), entry.loaded)) {
		loadMore(peerId);
	}
	if (has(document)) {
		return;
	}
	const auto item = musicIdToMsg(peerId, entry, document);
	EditItems(entry.list, item, true, entry.total);
	_myIds.insert(begin(_myIds), document->id);

	const auto send = [=](auto resend) -> void {
		const auto usedFileReference = document->fileReference();
		_owner->session().api().request(MTPaccount_SaveMusic(
			MTP_flags(0),
			document->mtpInput(),
			MTPInputDocument()
		)).fail([=](const MTP::Error &error) {
			if (error.code() == 400
				&& error.type().startsWith(u"FILE_REFERENCE_"_q)) {
				document->session().api().refreshFileReference(origin, [=](
						const auto &) {
					if (document->fileReference() != usedFileReference) {
						resend(resend);
					}
				});
			}
		}).send();
	};
	send(send);

	_changed.fire_copy(peerId);
}

void SavedMusic::remove(not_null<DocumentData*> document) {
	const auto peerId = _owner->session().userPeerId();
	auto &entry = _entries[peerId];
	const auto i = entry.musicIdToMsg.find(document);
	if (i != end(entry.musicIdToMsg)) {
		const auto item = not_null(i->second.get());
		EditItems(entry.list, item, false, entry.total);
		entry.musicIdFromMsgId.remove(item->id);
		entry.musicIdToMsg.erase(i);
	}
	_myIds.resize(tdesktop_saved_music_remove_id(
		_myIds.data(), _myIds.size(), document->id));
	_owner->session().api().request(MTPaccount_SaveMusic(
		MTP_flags(MTPaccount_SaveMusic::Flag::f_unsave),
		document->mtpInput(),
		MTPInputDocument()
	)).send();
	_changed.fire_copy(peerId);
}

void SavedMusic::reorder(int oldPosition, int newPosition) {
	const auto peerId = _owner->session().userPeerId();
	auto &entry = _entries[peerId];
	auto tokens = ItemTokens(entry.list);
	auto after = std::uintptr_t();
	if (!tdesktop_saved_music_reorder(
			tokens.data(), tokens.size(), oldPosition, newPosition, &after)) {
		return;
	}

	const auto document = ItemDocument(entry.list[oldPosition]);
	ApplyTokens(entry.list, tokens);
	const auto afterDocument = after
		? ItemDocument(not_null(reinterpret_cast<HistoryItem*>(after))).get()
		: nullptr;

	_owner->session().api().request(MTPaccount_SaveMusic(
		MTP_flags(afterDocument
			? MTPaccount_SaveMusic::Flag::f_after_id
			: MTPaccount_SaveMusic::Flags(0)),
		document->mtpInput(),
		afterDocument ? afterDocument->mtpInput() : MTPInputDocument()
	)).done([=] {
	}).fail([=](const MTP::Error &error) {
	}).send();

	_changed.fire_copy(peerId);
}

void SavedMusic::apply(not_null<UserData*> user, const MTPDocument *last) {
	const auto peerId = user->id;
	auto &entry = _entries[peerId];
	if (!last) {
		if (const auto requestId = base::take(entry.requestId)) {
			_owner->session().api().request(requestId).cancel();
		}
		entry = Entry{ .total = 0, .loaded = true };
		_changed.fire_copy(peerId);
		return;
	}
	const auto document = _owner->processDocument(*last);
	const auto index = FindDocument(entry.list, document);
	if (index != entry.list.size()) {
		if (!index) {
			return;
		}
		auto tokens = ItemTokens(entry.list);
		auto after = std::uintptr_t();
		tdesktop_saved_music_reorder(
			tokens.data(), tokens.size(), int(index), 0, &after);
		ApplyTokens(entry.list, tokens);
		_changed.fire_copy(peerId);
		loadMore(peerId, true);
		return;
	}
	entry.list.insert(
		begin(entry.list),
		musicIdToMsg(peerId, entry, document));
	_changed.fire_copy(peerId);
	if (const auto current = _entries.find(peerId);
		current != end(_entries) && current->second.loaded) {
		loadMore(peerId, true);
	}
}

bool SavedMusic::countKnown(PeerId peerId) const {
	if (!Supported(peerId)) {
		return true;
	}
	const auto entry = lookupEntry(peerId);
	return entry && tdesktop_saved_music_count_known(entry->total);
}

int SavedMusic::count(PeerId peerId) const {
	if (!Supported(peerId)) {
		return 0;
	}
	const auto entry = lookupEntry(peerId);
	return entry ? tdesktop_saved_music_count(entry->total) : 0;
}

bool SavedMusic::fullyLoaded(PeerId peerId) const {
	if (!Supported(peerId)) {
		return true;
	}
	const auto entry = lookupEntry(peerId);
	return entry && entry->loaded;
}

const std::vector<not_null<HistoryItem*>> &SavedMusic::list(
		PeerId peerId) const {
	static const auto empty = std::vector<not_null<HistoryItem*>>();
	if (!Supported(peerId)) {
		return empty;
	}

	const auto entry = lookupEntry(peerId);
	return entry ? entry->list : empty;
}

void SavedMusic::loadMore(PeerId peerId) {
	loadMore(peerId, false);
}

void SavedMusic::loadMore(PeerId peerId, bool reload) {
	if (!Supported(peerId)) {
		return;
	}

	auto &entry = _entries[peerId];
	if (tdesktop_saved_music_cancel_page(reload, entry.reloading)) {
		_owner->session().api().request(
			base::take(entry.requestId)).cancel();
	}
	const auto offset = tdesktop_saved_music_page_offset(
		reload, entry.loaded, entry.requestId != 0, entry.list.size());
	if (offset < 0) {
		return;
	}
	const auto user = _owner->peer(peerId)->asUser();
	Assert(user != nullptr);

	entry.reloading = reload;
	entry.requestId = _owner->session().api().request(MTPusers_GetSavedMusic(
		user->inputUser(),
		MTP_int(offset),
		MTP_int(kPerPage),
		MTP_long(reload ? firstPageHash(entry) : 0)
	)).done([=](const MTPusers_SavedMusic &result) {
		auto &entry = _entries[peerId];
		entry.requestId = 0;
		const auto reloaded = base::take(entry.reloading);
		result.match([&](const MTPDusers_savedMusicNotModified &) {
		}, [&](const MTPDusers_savedMusic &data) {
			const auto list = data.vdocuments().v;
			entry.total = tdesktop_saved_music_page_total(
				data.vcount().v, list.size());
			if (reloaded) {
				entry.list.clear();
			}
			for (const auto &item : list) {
				const auto document = _owner->processDocument(item);
				if (FindDocument(entry.list, document) == entry.list.size()) {
					entry.list.push_back(
						musicIdToMsg(peerId, entry, document));
				}
			}
			entry.loaded = tdesktop_saved_music_page_loaded(
				entry.total, list.size(), entry.list.size());
		});
		_changed.fire_copy(peerId);
	}).fail([=](const MTP::Error &error) {
		auto &entry = _entries[peerId];
		entry.requestId = 0;
		entry.total = int(entry.list.size());
		entry.loaded = true;
		_changed.fire_copy(peerId);
	}).send();
}

uint64 SavedMusic::firstPageHash(const Entry &entry) const {
	return Api::CountHash(entry.list
		| ranges::views::transform(ItemDocument)
		| ranges::views::transform(&DocumentData::id)
		| ranges::views::take(kPerPage));
}

rpl::producer<PeerId> SavedMusic::changed() const {
	return _changed.events();
}

SavedMusic::Entry *SavedMusic::lookupEntry(PeerId peerId) {
	if (!Supported(peerId)) {
		return nullptr;
	}

	auto it = _entries.find(peerId);
	if (it == end(_entries)) {
		return nullptr;
	}
	return &it->second;
}

const SavedMusic::Entry *SavedMusic::lookupEntry(PeerId peerId) const {
	return const_cast<SavedMusic*>(this)->lookupEntry(peerId);
}

rpl::producer<SavedMusicSlice> SavedMusicList(
		not_null<PeerData*> peer,
		HistoryItem *aroundId,
		int limit) {
	if (!peer->isUser()) {
		return rpl::single(SavedMusicSlice({}, 0, 0, 0));
	}
	return [=](auto consumer) {
		auto lifetime = rpl::lifetime();

		struct State {
			SavedMusicSlice slice;
			base::has_weak_ptr guard;
			bool scheduled = false;
		};
		const auto state = lifetime.make_state<State>();

		const auto push = [=] {
			state->scheduled = false;

			const auto peerId = peer->id;
			const auto savedMusic = &peer->owner().savedMusic();
			if (!savedMusic->countKnown(peerId)) {
				return;
			}
			const auto &loaded = savedMusic->list(peerId);
			const auto count = savedMusic->count(peerId);
			auto window = SavedMusicWindow();
			{
				const auto tokens = ItemTokens(loaded);
				tdesktop_saved_music_window(
					tokens.data(), tokens.size(), Token(aroundId),
					count, limit, &window);
			}
			if (window.loadMore) {
				savedMusic->loadMore(peerId);
			}
			const auto first = begin(loaded) + window.start;
			state->slice = SavedMusicSlice(
				ItemList(first, first + window.length),
				count,
				window.skippedBefore,
				window.skippedAfter);
			consumer.put_next_copy(state->slice);
		};
		const auto schedule = [=] {
			if (state->scheduled) {
				return;
			}
			state->scheduled = true;
			Ui::PostponeCall(&state->guard, [=] {
				if (state->scheduled) {
					push();
				}
			});
		};

		const auto peerId = peer->id;
		const auto savedMusic = &peer->owner().savedMusic();
		savedMusic->changed(
		) | rpl::filter(
			rpl::mappers::_1 == peerId
		) | rpl::on_next(schedule, lifetime);

		if (!savedMusic->countKnown(peerId)) {
			savedMusic->loadMore(peerId);
		}

		push();

		return lifetime;
	};
}

} // namespace Data
