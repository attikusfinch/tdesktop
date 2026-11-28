/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "ui/chat/attach/attach_bot_webview.h"

#include <memory>

namespace Main {
class Session;
} // namespace Main

namespace InlineBots {
namespace Rust {
struct StorageState;
} // namespace Rust

class Storage final {
public:
	explicit Storage(not_null<Main::Session*> session);

	bool write(
		PeerId botId,
		const QString &key,
		const std::optional<QString> &value);
	std::optional<QString> read(PeerId botId, const QString &key);
	void clear(PeerId botId);

private:
	struct StateDeleter {
		void operator()(Rust::StorageState *state) const;
	};
	using State = std::unique_ptr<Rust::StorageState, StateDeleter>;

	void saveToDisk(PeerId botId);
	void readFromDisk(PeerId botId);

	const not_null<Main::Session*> _session;

	base::flat_map<PeerId, State> _lists;

};

} // namespace InlineBots
