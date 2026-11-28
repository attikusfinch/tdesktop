/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "inline_bots/inline_bot_storage.h"

#include "inline_bots/inline_bot_storage_rust.h"

#include "main/main_session.h"
#include "storage/storage_account.h"

#include <xxhash.h>

namespace InlineBots {
namespace {

constexpr auto kMaxStorageSize = (5 << 20);

[[nodiscard]] std::uint64_t KeyHash(Rust::Utf16 key) {
	// The historical hash uses the UTF-16 unit count as a byte count.
	const auto empty = std::uint16_t();
	return XXH64(key.size ? key.data : &empty, key.size, 0);
}

} // namespace

Storage::Storage(not_null<Main::Session*> session)
: _session(session) {
}

bool Storage::write(
		PeerId botId,
		const QString &key,
		const std::optional<QString> &value) {
	if (value && value->size() > kMaxStorageSize) {
		return false;
	}
	readFromDisk(botId);
	auto i = _lists.find(botId);
	if (i == end(_lists)) {
		if (!value) {
			return true;
		}
		i = _lists.emplace(
			botId,
			State(Rust::tdesktop_inline_storage_new())).first;
	}
	const auto keyUnits = Rust::ToUtf16(key);
	const auto input = value ? Rust::ToUtf16(*value) : Rust::Utf16();
	switch (Rust::tdesktop_inline_storage_write(
			i->second.get(),
			KeyHash(keyUnits),
			keyUnits,
			value ? &input : nullptr)) {
	case Rust::StorageChange::Unchanged: return true;
	case Rust::StorageChange::Rejected: return false;
	case Rust::StorageChange::Emptied: _lists.erase(i); break;
	case Rust::StorageChange::Changed: break;
	}
	saveToDisk(botId);
	return true;
}

std::optional<QString> Storage::read(PeerId botId, const QString &key) {
	readFromDisk(botId);
	const auto i = _lists.find(botId);
	const auto keyUnits = Rust::ToUtf16(key);
	auto value = Rust::Utf16();
	if (i == end(_lists)
		|| !Rust::tdesktop_inline_storage_read(
			i->second.get(),
			KeyHash(keyUnits),
			keyUnits,
			&value)) {
		return std::nullopt;
	}
	return Rust::FromUtf16(value);
}

void Storage::clear(PeerId botId) {
	if (_lists.remove(botId)) {
		saveToDisk(botId);
	}
}

void Storage::StateDeleter::operator()(Rust::StorageState *state) const {
	Rust::tdesktop_inline_storage_drop(state);
}

void Storage::saveToDisk(PeerId botId) {
	const auto i = _lists.find(botId);
	auto bytes = QByteArray();
	if (i != end(_lists)) {
		Rust::tdesktop_inline_storage_serialize(
			i->second.get(),
			&bytes,
			Rust::SaveBytes);
	}
	_session->local().writeBotStorage(botId, bytes);
}

void Storage::readFromDisk(PeerId botId) {
	const auto serialized = _session->local().readBotStorage(botId);
	if (serialized.isEmpty()) {
		return;
	}
	auto state = State(Rust::tdesktop_inline_storage_deserialize(
		reinterpret_cast<const std::uint8_t*>(serialized.constData()),
		std::size_t(serialized.size()),
		KeyHash));
	if (state) {
		_lists[botId] = std::move(state);
	}
}

} // namespace InlineBots
