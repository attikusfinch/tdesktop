/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <cstddef>
#include <cstdint>

namespace InlineBots::Rust {

struct PeerTypeText {
	const std::uint16_t *data;
	std::size_t size;
};

enum class PanelSource : std::uint8_t {
	Other,
	MainMenu,
	AttachMenu,
	LinkAttachMenu,
};

inline constexpr auto kInAttachMenu = 0x20;
inline constexpr auto kSameBotRecipient = 0x40;

inline constexpr auto kOpenBot = 0x01;
inline constexpr auto kRemoveFromMenu = 0x02;
inline constexpr auto kRemoveFromMainMenu = 0x04;
inline constexpr auto kReport = 0x10;
inline constexpr auto kClipboardRead = 0x20;

} // namespace InlineBots::Rust

extern "C" {

std::uint8_t td_inline_bot_peer_types_from_names(
	const InlineBots::Rust::PeerTypeText *names,
	std::size_t count);
std::uint8_t td_inline_bot_parse_choose_types(
	InlineBots::Rust::PeerTypeText choose);
void td_inline_bot_filter_attach_menu(
	std::uint8_t recipient,
	std::uint8_t *candidates,
	std::size_t count);
std::uint8_t td_inline_bot_panel_policy(
	InlineBots::Rust::PanelSource source,
	bool contextIsOtherPeer,
	bool attached,
	bool inactive,
	bool inMainMenu,
	bool inAttachMenu,
	bool canReport);

} // extern "C"
