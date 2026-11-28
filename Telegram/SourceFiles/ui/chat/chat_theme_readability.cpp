/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/chat/chat_theme_readability.h"

#include "ui/style/style_core_palette.h"
#include "ui/chat/chat_theme_readability_bridge.h"

#include <array>
#include <optional>

namespace Ui {
namespace {

using namespace ChatThemeReadabilityBridge;

using Getter = const style::color &(style::palette_data::*)() const;

struct Side {
	Getter bg = nullptr;
	Getter bgSelected = nullptr;
	Getter text = nullptr;
	Getter textSelected = nullptr;
	std::array<Getter, kRoles> selected = {};
	std::array<Getter, kRoles> unselected = {};
	std::vector<Getter> bgDependents;
	std::vector<Getter> dependents;
	bool names = false;
};

using P = style::palette_data;

[[nodiscard]] const Side &Incoming() {
	static const auto result = Side{
		.bg = &P::msgInBg,
		.bgSelected = &P::msgInBgSelected,
		.text = &P::historyTextInFg,
		.textSelected = &P::historyTextInFgSelected,
		.selected = {
			&P::historyLinkInFgSelected,
			&P::msgInServiceFgSelected,
			&P::msgInDateFgSelected,
			&P::msgInMonoFgSelected,
			&P::msgInReplyBarSelColor,
			nullptr,
		},
		.unselected = {
			&P::historyLinkInFg,
			&P::msgInServiceFg,
			&P::msgInDateFg,
			&P::msgInMonoFg,
			&P::msgInReplyBarColor,
			nullptr,
		},
		.bgDependents = {
			&P::historyFileInIconFg,
			&P::historyFileThumbIconFg,
			&P::historyFileInRadialFg,
		},
		.dependents = {
			&P::historyFileInIconFgSelected,
			&P::historyFileThumbIconFgSelected,
			&P::historyFileInRadialFgSelected,
		},
		.names = true,
	};
	return result;
}

[[nodiscard]] const Side &Outgoing() {
	static const auto result = Side{
		.bg = &P::msgOutBg,
		.bgSelected = &P::msgOutBgSelected,
		.text = &P::historyTextOutFg,
		.textSelected = &P::historyTextOutFgSelected,
		.selected = {
			&P::historyLinkOutFgSelected,
			&P::msgOutServiceFgSelected,
			&P::msgOutDateFgSelected,
			&P::msgOutMonoFgSelected,
			&P::msgOutReplyBarSelColor,
			&P::historyOutIconFgSelected,
		},
		.unselected = {
			&P::historyLinkOutFg,
			&P::msgOutServiceFg,
			&P::msgOutDateFg,
			&P::msgOutMonoFg,
			&P::msgOutReplyBarColor,
			&P::historyOutIconFg,
		},
		.bgDependents = {
			&P::historyFileOutIconFg,
			&P::historyFileOutRadialFg,
		},
		.dependents = {
			&P::historyFileOutIconFgSelected,
			&P::historyFileOutRadialFgSelected,
		},
	};
	return result;
}

[[nodiscard]] const std::array<Getter, 8> &PeerNames() {
	static const auto result = std::array<Getter, 8>{
		&P::historyPeer1NameFg,
		&P::historyPeer2NameFg,
		&P::historyPeer3NameFg,
		&P::historyPeer4NameFg,
		&P::historyPeer5NameFg,
		&P::historyPeer6NameFg,
		&P::historyPeer7NameFg,
		&P::historyPeer8NameFg,
	};
	return result;
}

[[nodiscard]] const std::array<Getter, 8> &PeerNamesSelected() {
	static const auto result = std::array<Getter, 8>{
		&P::historyPeer1NameFgSelected,
		&P::historyPeer2NameFgSelected,
		&P::historyPeer3NameFgSelected,
		&P::historyPeer4NameFgSelected,
		&P::historyPeer5NameFgSelected,
		&P::historyPeer6NameFgSelected,
		&P::historyPeer7NameFgSelected,
		&P::historyPeer8NameFgSelected,
	};
	return result;
}

[[nodiscard]] Color ReadColor(const QColor &color) {
	return {
		{ { color.red(), color.green(), color.blue(), color.alpha() } },
		color.redF(),
		color.greenF(),
		color.blueF(),
	};
}

[[nodiscard]] const double *QtChannels() {
	// Generated RGB colors use QColor's integer constructor. Sample its
	// fractional accessor once for each channel value on this Qt build.
	static const auto result = [] {
		auto result = std::array<double, 256>();
		for (auto i = 0; i != 256; ++i) {
			result[i] = QColor(i, 0, 0).redF();
		}
		return result;
	}();
	return result.data();
}

[[nodiscard]] QColor ChangedColor(const Rgba &rgba) {
	const auto &[r, g, b, a] = rgba.channels;
	return QColor(r, g, b, a);
}

[[nodiscard]] SideColors ReadSide(
		const style::palette &palette,
		const Side &side) {
	auto result = SideColors{
		.bubble = ReadColor((palette.*side.bg)()->c),
		.selectedBubble = ReadColor((palette.*side.bgSelected)()->c),
		.text = ReadColor((palette.*side.text)()->c),
		.selectedText = ReadColor((palette.*side.textSelected)()->c),
	};
	for (auto i = 0; i != kRoles; ++i) {
		if (side.selected[i]) {
			result.selected[i] = ReadColor((palette.*side.selected[i])()->c);
			result.unselected[i] = ReadColor((palette.*side.unselected[i])()->c);
		}
	}
	if (side.names) {
		for (auto i = 0; i != kNames; ++i) {
			result.selectedNames[i] = ReadColor((palette.*PeerNamesSelected()[i])()->c);
			result.names[i] = ReadColor((palette.*PeerNames()[i])()->c);
		}
	}
	return result;
}

void Set(const style::color &color, const QColor &value) {
	color.set(
		uchar(value.red()),
		uchar(value.green()),
		uchar(value.blue()),
		uchar(value.alpha()));
}

void Replace(
		const style::palette &palette,
		const style::color &color,
		const QColor &now,
		const std::vector<Getter> &dependents) {
	const auto was = color->c;
	if (now == was) {
		return;
	}
	Set(color, now);
	for (const auto getter : dependents) {
		if (const auto &other = (palette.*getter)(); other->c == was) {
			Set(other, now);
		}
	}
}

void Apply(const style::color &color, const Rgba &rgba) {
	if (rgba.channels[3] >= 0) {
		const auto now = ChangedColor(rgba);
		if (now != color->c) {
			Set(color, now);
		}
	}
}

void EnsureSideReadable(
		const style::palette &palette,
		const Side &side,
		const BubblesReadabilityArgs &args,
		bool outgoing) {
	auto gradient = std::vector<Color>();
	if (outgoing && args.outgoingGradient.size() > 1) {
		gradient.reserve(args.outgoingGradient.size());
		for (const auto &color : args.outgoingGradient) {
			gradient.push_back(ReadColor(color));
		}
	}
	const auto reference = args.reference
		? std::optional(ReadSide(*args.reference, side))
		: std::nullopt;
	// The generated palette stores each role in a separate ColorData slot.
	// Snapshot per side so an aliased reference sees earlier side updates.
	const auto colors = ReadSide(palette, side);
	auto changes = SideChanges();
	td_chat_readability_side(
		&colors,
		reference ? &*reference : nullptr,
		gradient.data(),
		gradient.size(),
		QtChannels(),
		args.dark,
		outgoing && args.deriveOutgoingSelection,
		side.names,
		&changes);
	if (changes.bubble.channels[3] >= 0) {
		Replace(
			palette,
			(palette.*side.bg)(),
			ChangedColor(changes.bubble),
			side.bgDependents);
	}
	if (changes.selectedBubble.channels[3] >= 0) {
		Replace(
			palette,
			(palette.*side.bgSelected)(),
			ChangedColor(changes.selectedBubble),
			side.dependents);
	}
	for (auto i = 0; i != kRoles; ++i) {
		if (side.selected[i]) {
			Apply((palette.*side.selected[i])(), changes.selected[i]);
		}
	}
	for (auto i = 0; i != kRoles; ++i) {
		if (side.unselected[i]) {
			Apply((palette.*side.unselected[i])(), changes.unselected[i]);
		}
	}
	if (side.names) {
		for (auto i = 0; i != kNames; ++i) {
			Apply((palette.*PeerNamesSelected()[i])(), changes.selectedNames[i]);
			Apply((palette.*PeerNames()[i])(), changes.names[i]);
		}
	}
}

} // namespace

void EnsureBubblesReadable(
		const style::palette &palette,
		const BubblesReadabilityArgs &args) {
	EnsureSideReadable(palette, Incoming(), args, false);
	EnsureSideReadable(palette, Outgoing(), args, true);
}

bool IsDarkPalette(const style::palette &palette) {
	const auto background = ReadColor(palette.windowBg()->c);
	return td_chat_readability_is_dark(&background);
}

QColor EnsurePeerNameReadable(
		const QColor &color,
		const QColor &background,
		bool dark) {
	const auto input = ReadColor(color);
	const auto under = ReadColor(background);
	auto change = Rgba();
	td_chat_readability_name(&input, &under, QtChannels(), dark, &change);
	return (change.channels[3] >= 0) ? ChangedColor(change) : color;
}

std::vector<QColor> DarkenUnderWhiteText(std::vector<QColor> colors) {
	auto inputs = std::vector<Color>();
	inputs.reserve(colors.size());
	for (const auto &color : colors) {
		inputs.push_back(ReadColor(color));
	}
	auto changes = std::vector<Rgba>(colors.size());
	td_chat_readability_darken(inputs.data(), inputs.size(), QtChannels(), changes.data());
	for (auto i = std::size_t(0); i != colors.size(); ++i) {
		if (changes[i].channels[3] >= 0) {
			colors[i] = ChangedColor(changes[i]);
		}
	}
	return colors;
}

} // namespace Ui
