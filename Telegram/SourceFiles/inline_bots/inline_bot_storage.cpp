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

#include <QtCore/QDataStream>

#include <algorithm>
#include <cstring>

namespace InlineBots {
namespace {

constexpr auto kMaxStorageSize = (5 << 20);

[[nodiscard]] uint64 KeyHash(const QString &key) {
	return XXH64(key.data(), key.size(), 0);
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
			State(Rust::tdesktop_inline_storage_load(nullptr, 0))).first;
	}
	const auto input = value ? Rust::ToUtf16(*value) : Rust::Utf16();
	switch (Rust::tdesktop_inline_storage_write(
			i->second.get(),
			KeyHash(key),
			Rust::ToUtf16(key),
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
	auto value = Rust::Utf16();
	if (i == end(_lists)
		|| !Rust::tdesktop_inline_storage_read(
			i->second.get(),
			KeyHash(key),
			Rust::ToUtf16(key),
			&value)) {
		return std::nullopt;
	}
	if (!value.data) {
		return QString();
	} else if (!value.size) {
		return u""_q;
	}
	auto result = QString(qsizetype(value.size), Qt::Uninitialized);
	std::memcpy(result.data(), value.data, value.size * sizeof(char16_t));
	return result;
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
	auto stream = QDataStream(serialized);
	stream.setVersion(QDataStream::Qt_5_1);
	auto count = quint32();
	stream >> count;
	auto strings = std::vector<std::pair<QString, QString>>();
	if (count <= kMaxStorageSize) {
		strings.reserve(std::min(qsizetype(count), serialized.size() / 8));
		for (auto i = quint32(); i != count; ++i) {
			auto &entry = strings.emplace_back();
			stream >> entry.first >> entry.second;
			if (stream.status() != QDataStream::Ok) {
				if (i + 1 < count) {
					strings.emplace_back();
				}
				break;
			}
		}
	}
	auto entries = std::vector<Rust::StorageEntry>();
	entries.reserve(strings.size());
	for (const auto &[key, value] : strings) {
		entries.push_back({
			.hash = KeyHash(key),
			.key = Rust::ToUtf16(key),
			.value = Rust::ToUtf16(value),
		});
	}
	_lists[botId] = State(Rust::tdesktop_inline_storage_load(
		entries.data(),
		entries.size()));
}

} // namespace InlineBots
