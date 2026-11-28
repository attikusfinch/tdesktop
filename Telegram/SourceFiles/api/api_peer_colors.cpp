/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "api/api_peer_colors.h"

#include "api/api_peer_colors_bridge.h"

#include "apiwrap.h"
#include "data/data_peer.h"
#include "ui/chat/chat_style.h"
#include "ui/color_int_conversion.h"
#include "window/themes/window_theme.h"

namespace Api {
namespace {

using namespace PeerColorsBridge;

static_assert(kIndexCount == Ui::kColorIndexCount);
static_assert(kPatternCount == Ui::kColorPatternsCount);

[[nodiscard]] auto ReadColorRow(const MTPhelp_PeerColorOption &option)
-> std::optional<Row> {
	const auto &data = option.data();
	const auto index = data.vcolor_id().v;
	if (!tdesktop_peer_colors_valid_index(index)) {
		LOG(("API Error: Bad color index: %1").arg(index));
		return std::nullopt;
	}
	const auto group = data.vgroup_min_level();
	const auto channel = data.vchannel_min_level();
	return Row{
		.index = uint8(index),
		.hidden = data.is_hidden(),
		.hasLight = bool(data.vcolors()),
		.hasDark = bool(data.vdark_colors()),
		.hasGroup = bool(group),
		.hasChannel = bool(channel),
		.group = group ? group->v : 0,
		.channel = channel ? channel->v : 0,
		.light = {},
		.dark = {},
	};
}

constexpr auto kRequestEach = 3600 * crl::time(1000);

} // namespace

PeerColors::PeerColors(not_null<ApiWrap*> api)
: _api(&api->instance())
, _timer([=] { request(); requestProfile(); }) {
	request();
	requestProfile();
	_timer.callEach(kRequestEach);
}

PeerColors::~PeerColors() = default;

void PeerColors::request() {
	if (_requestId) {
		return;
	}
	_requestId = _api.request(MTPhelp_GetPeerColors(
		MTP_int(_hash)
	)).done([=](const MTPhelp_PeerColors &result) {
		_requestId = 0;
		result.match([&](const MTPDhelp_peerColors &data) {
			_hash = data.vhash().v;
			apply(data);
		}, [](const MTPDhelp_peerColorsNotModified &) {
		});
	}).fail([=] {
		_requestId = 0;
	}).send();
}

void PeerColors::requestProfile() {
	if (_profileRequestId) {
		return;
	}
	_profileRequestId = _api.request(MTPhelp_GetPeerProfileColors(
		MTP_int(_profileHash)
	)).done([=](const MTPhelp_PeerColors &result) {
		_profileRequestId = 0;
		result.match([&](const MTPDhelp_peerColors &data) {
			_profileHash = data.vhash().v;
			applyProfile(data);
		}, [](const MTPDhelp_peerColorsNotModified &) {
		});
	}).fail([=] {
		_profileRequestId = 0;
	}).send();
}

std::vector<uint8> PeerColors::suggested() const {
	return _suggested.current();
}

rpl::producer<std::vector<uint8>> PeerColors::suggestedValue() const {
	return _suggested.value();
}

auto PeerColors::indicesValue() const
-> rpl::producer<Ui::ColorIndicesCompressed> {
	return rpl::single(
		indicesCurrent()
	) | rpl::then(_colorIndicesChanged.events() | rpl::map([=] {
		return indicesCurrent();
	}));
}

Ui::ColorIndicesCompressed PeerColors::indicesCurrent() const {
	return _colorIndicesCurrent
		? *_colorIndicesCurrent
		: Ui::ColorIndicesCompressed();
}

const base::flat_map<uint8, int> &PeerColors::requiredLevelsGroup() const {
	return _requiredLevelsGroup;
}

const base::flat_map<uint8, int> &PeerColors::requiredLevelsChannel() const {
	return _requiredLevelsChannel;
}

int PeerColors::requiredLevelFor(
		PeerId channel,
		uint8 index,
		bool isMegagroup,
		bool profile) const {
	if (Data::DecideColorIndex(channel) == index) {
		return tdesktop_peer_colors_level(true, false, 0);
	}
	if (profile) {
		const auto it = _profileColors.find(index);
		const auto found = (it != end(_profileColors));
		const auto level = !found
			? 0
			: (isMegagroup
				? it->second.requiredLevelsGroup
				: it->second.requiredLevelsChannel);
		return tdesktop_peer_colors_level(false, found, level);
	}
	const auto &levels = isMegagroup
		? _requiredLevelsGroup
		: _requiredLevelsChannel;
	const auto i = levels.find(index);
	return tdesktop_peer_colors_level(
		false,
		i != end(levels),
		(i != end(levels)) ? i->second : 0);
}

void PeerColors::apply(const MTPDhelp_peerColors &data) {
	const auto parseColors = [](const MTPhelp_PeerColorSet &set, auto *out) {
		set.match([&](const MTPDhelp_peerColorSet &data) {
			const auto &list = data.vcolors().v;
			if (list.empty() || list.size() > kPatternCount) {
				LOG(("API Error: Bad count for PeerColorSet.colors: %1"
					).arg(list.size()));
				return;
			}
			for (const auto &color : list) {
				*out++ = tdesktop_peer_colors_serialize(color.v);
			}
		}, [](const MTPDhelp_peerColorProfileSet &) {
			LOG(("API Error: peerColorProfileSet in colors result!"));
		});
	};

	const auto &list = data.vcolors().v;
	auto rows = std::vector<Row>();
	rows.reserve(list.size());
	for (const auto &option : list) {
		auto row = ReadColorRow(option);
		if (!row) {
			continue;
		}
		const auto &data = option.data();
		if (const auto light = data.vcolors()) {
			parseColors(*light, row->light);
			if (const auto dark = data.vdark_colors()) {
				parseColors(*dark, row->dark);
			}
		}
		rows.push_back(*row);
	}

	auto suggested = std::vector<uint8>(rows.size());
	auto indices = std::array<Index, kIndexCount>();
	suggested.resize(tdesktop_peer_colors_collect(
		rows.data(),
		rows.size(),
		false,
		indices.data(),
		suggested.data()));
	auto colors = std::make_shared<
		std::array<Ui::ColorIndexData, Ui::kColorIndexCount>>();
	_requiredLevelsGroup.clear();
	_requiredLevelsChannel.clear();
	for (auto i = 0; i != kIndexCount; ++i) {
		const auto &entry = indices[i];
		if (entry.hasGroup) {
			_requiredLevelsGroup[uint8(i)] = entry.group;
		}
		if (entry.hasChannel) {
			_requiredLevelsChannel[uint8(i)] = entry.channel;
		}
		auto &fields = (*colors)[i];
		std::copy_n(entry.light, kPatternCount, fields.light.begin());
		std::copy_n(entry.dark, kPatternCount, fields.dark.begin());
	}

	if (!_colorIndicesCurrent) {
		_colorIndicesCurrent = std::make_unique<Ui::ColorIndicesCompressed>(
			Ui::ColorIndicesCompressed{ std::move(colors) });
		_colorIndicesChanged.fire({});
	} else if (*_colorIndicesCurrent->colors != *colors) {
		_colorIndicesCurrent->colors = std::move(colors);
		_colorIndicesChanged.fire({});
	}
	_suggested = std::move(suggested);
}

void PeerColors::applyProfile(const MTPDhelp_peerColors &data) {
	const auto parseColors = [](const MTPhelp_PeerColorSet &set) {
		const auto toUint = [](const MTPint &c) {
			return tdesktop_peer_colors_serialize(c.v);
		};
		return set.match([&](const MTPDhelp_peerColorSet &) {
			LOG(("API Error: peerColorSet in profile colors result!"));
			return Data::ColorProfileSet();
		}, [&](const MTPDhelp_peerColorProfileSet &data) {
			auto set = Data::ColorProfileSet();
			set.palette.reserve(data.vpalette_colors().v.size());
			set.bg.reserve(data.vbg_colors().v.size());
			set.story.reserve(data.vstory_colors().v.size());
			for (const auto &c : data.vpalette_colors().v) {
				set.palette.push_back(Ui::ColorFromSerialized(toUint(c)));
			}
			for (const auto &c : data.vbg_colors().v) {
				set.bg.push_back(Ui::ColorFromSerialized(toUint(c)));
			}
			for (const auto &c : data.vstory_colors().v) {
				set.story.push_back(Ui::ColorFromSerialized(toUint(c)));
			}
			return set;
		});
	};

	const auto &list = data.vcolors().v;
	auto rows = std::vector<Row>();
	auto profiles = std::vector<Data::ColorProfileData>();
	rows.reserve(list.size());
	profiles.reserve(list.size());
	for (const auto &option : list) {
		const auto row = ReadColorRow(option);
		if (!row) {
			continue;
		}
		const auto &data = option.data();
		auto result = Data::ColorProfileData();
		if (const auto light = data.vcolors()) {
			result.light = parseColors(*light);
		}
		if (const auto dark = data.vdark_colors()) {
			result.dark = parseColors(*dark);
		}
		rows.push_back(*row);
		profiles.push_back(std::move(result));
	}

	auto indices = std::array<Index, kIndexCount>();
	tdesktop_peer_colors_collect(
		rows.data(),
		rows.size(),
		true,
		indices.data(),
		nullptr);
	for (auto i = 0; i != kIndexCount; ++i) {
		const auto &entry = indices[i];
		if (entry.profileSource) {
			_profileColors[uint8(i)] = {
				.data = std::move(profiles[entry.profileSource - 1]),
				.requiredLevelsChannel = entry.channel,
				.requiredLevelsGroup = entry.group,
			};
		}
	}
}

std::optional<Data::ColorProfileSet> PeerColors::colorProfileFor(
		not_null<PeerData*> peer) const {
	if (const auto colorProfileIndex = peer->colorProfileIndex()) {
		return colorProfileFor(*colorProfileIndex);
	}
	return std::nullopt;
}

std::optional<Data::ColorProfileSet> PeerColors::colorProfileFor(
		uint8 index) const {
	const auto i = _profileColors.find(index);
	if (i != end(_profileColors)) {
		const auto night = Window::Theme::IsNightMode();
		return tdesktop_peer_colors_profile_variant(night)
			? i->second.data.dark
			: i->second.data.light;
	}
	return std::nullopt;
}

std::vector<uint8> PeerColors::profileColorIndices() const {
	auto result = std::vector<uint8>();
	result.reserve(_profileColors.size());
	for (const auto &[index, option] : _profileColors) {
		result.push_back(index);
	}
	return result;
}

} // namespace Api
