/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "window/themes/window_themes_embedded.h"

#include "base/platform/base_platform_info.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "data/data_wall_paper.h"
#include "lang/lang_keys.h"
#include "ui/chat/chat_theme.h"
#include "ui/style/style_palette_colorizer.h"
#include "window/themes/window_theme.h"
#include "window/themes/window_theme_accent_bridge.h"

#include <QtGui/QGuiApplication>
#include <QtGui/QPalette>

namespace Window {
namespace Theme {
namespace {

// Persisted type tags and the Rust configuration use this ordering.
static_assert(int(EmbeddedType::DayBlue) == 0);
static_assert(int(EmbeddedType::Default) == 1);
static_assert(int(EmbeddedType::Night) == 2);
static_assert(int(EmbeddedType::NightGreen) == 3);
constexpr auto kMaxAccentColors = 4;
constexpr auto kDayBaseFile = ":/gui/day-custom-base.tdesktop-theme"_cs;
constexpr auto kNightBaseFile = ":/gui/night-custom-base.tdesktop-theme"_cs;

// Mirrors kMustBeContrast of the codegen style generator, in its order.
const auto kContrastPairs = std::array{
	std::pair(qstr("dialogsMenuIconFg"), qstr("dialogsBg")),
	std::pair(qstr("windowBoldFg"), qstr("windowBg")),
};

[[nodiscard]] AccentBridge::Bytes View(QLatin1String text) {
	return { text.data(), std::size_t(text.size()) };
}

[[nodiscard]] std::uint32_t Pack(const QColor &color) {
	return std::uint32_t(uchar(color.red()))
		| (std::uint32_t(uchar(color.green())) << 8)
		| (std::uint32_t(uchar(color.blue())) << 16)
		| (std::uint32_t(uchar(color.alpha())) << 24);
}

[[nodiscard]] QColor Unpack(std::uint32_t raw) {
	return QColor(raw & 255, (raw >> 8) & 255, (raw >> 16) & 255, raw >> 24);
}

style::colorizer::Color cColor(std::string_view hex) {
	const auto q = style::ColorFromHex(hex);
	auto hue = int();
	auto saturation = int();
	auto value = int();
	q.getHsv(&hue, &saturation, &value);
	return style::colorizer::Color{ hue, saturation, value };
}

[[nodiscard]] EmbeddedScheme EmbeddedSchemeOf(EmbeddedType type) {
	const auto embedded = EmbeddedThemes();
	const auto i = ranges::find(embedded, type, &EmbeddedScheme::type);
	Assert(i != end(embedded));
	return *i;
}

} // namespace

style::colorizer ColorizerFrom(
		const EmbeddedScheme &scheme,
		const QColor &color) {
	using Color = style::colorizer::Color;
	using Pair = std::pair<Color, Color>;

	auto result = style::colorizer();
	auto bounds = AccentBridge::Bounds();
	AccentBridge::td_theme_accent_configure(
		static_cast<std::int32_t>(scheme.type),
		&bounds,
		&result,
		+[](void *context, AccentBridge::Bytes name,
				AccentBridge::Bytes over, AccentBridge::Bytes under) {
			auto &result = *static_cast<style::colorizer*>(context);
			const auto key = QLatin1String(name.data, name.size);
			if (over.size == 0) {
				result.ignoreKeys.insert(key);
			} else {
				result.keepContrast.emplace(key, Pair{
					cColor({ over.data, over.size }),
					cColor({ under.data, under.size }),
				});
			}
		});
	result.hueThreshold = bounds.threshold;
	result.lightnessMin = bounds.min;
	result.lightnessMax = bounds.max;
	scheme.accentColor.getHsv(
		&result.was.hue,
		&result.was.saturation,
		&result.was.value);
	ApplyColorizerAccent(result, color);
	return result;
}

void ApplyColorizerAccent(style::colorizer &colorizer, const QColor &color) {
	color.getHsv(
		&colorizer.now.hue,
		&colorizer.now.saturation,
		&colorizer.now.value);
	const auto nowLightness = color.lightness();
	const auto limitedLightness = AccentBridge::td_theme_accent_lightness(
		nowLightness,
		colorizer.lightnessMin,
		colorizer.lightnessMax);
	if (limitedLightness != nowLightness) {
		QColor::fromHsl(
			color.hslHue(),
			color.hslSaturation(),
			limitedLightness).getHsv(
				&colorizer.now.hue,
				&colorizer.now.saturation,
				&colorizer.now.value);
	}
}

std::optional<QColor> SystemAccentColor() {
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
	if (Platform::IsWindows() && Platform::IsWindows8OrGreater()) {
		return std::nullopt;
	}
#endif // Qt < 6.0.0
	const auto accent = QPalette().color(QPalette::Highlight);
	return accent.isValid() ? std::make_optional(accent) : std::nullopt;
}

style::colorizer ColorizerForTheme(const QString &absolutePath) {
	if (!IsEmbeddedTheme(absolutePath)) {
		return {};
	}
	const auto schemes = EmbeddedThemes();
	const auto i = ranges::find(
		schemes,
		absolutePath,
		&EmbeddedScheme::path);
	if (i == end(schemes)) {
		return {};
	}
	const auto &settings = Core::App().settings();
	struct Selection {
		const Core::Settings &settings;
		EmbeddedType type;
		std::optional<QColor> accent;
	};
	auto selection = Selection{ settings, i->type, std::nullopt };
	AccentBridge::td_theme_accent_select(
		settings.systemAccentColorEnabled(),
		&selection,
		+[](void *context, bool system) {
			auto &selection = *static_cast<Selection*>(context);
			selection.accent = system
				? SystemAccentColor()
				: selection.settings.themesAccentColors().get(selection.type);
			return selection.accent.has_value();
		});
	return selection.accent
		? ColorizerFrom(*i, *selection.accent)
		: style::colorizer();
}

void Colorize(EmbeddedScheme &scheme, const style::colorizer &colorizer) {
	const auto colors = {
		&EmbeddedScheme::background,
		&EmbeddedScheme::sent,
		&EmbeddedScheme::received,
		&EmbeddedScheme::radiobuttonActive,
		&EmbeddedScheme::radiobuttonInactive
	};
	for (const auto color : colors) {
		if (const auto changed = style::colorize(scheme.*color, colorizer)) {
			scheme.*color = changed->toRgb();
		}
	}
}

std::vector<EmbeddedScheme> EmbeddedThemes() {
	const auto qColor = [](auto hex) {
		return style::ColorFromHex(hex);
	};
	const auto name = [](auto key) {
		return rpl::deferred([=] { return key(); });
	};
	return {
		EmbeddedScheme{
			EmbeddedType::Default,
			qColor("9bd494"),
			qColor("eaffdc"),
			qColor("ffffff"),
			qColor("eaffdc"),
			qColor("ffffff"),
			name(tr::lng_settings_theme_classic),
			QString(),
			qColor("40a7e3")
		},
		EmbeddedScheme{
			EmbeddedType::DayBlue,
			qColor("7ec4ea"),
			qColor("d7f0ff"),
			qColor("ffffff"),
			qColor("d7f0ff"),
			qColor("ffffff"),
			name(tr::lng_settings_theme_day),
			":/gui/day-blue.tdesktop-theme",
			qColor("40a7e3")
		},
		EmbeddedScheme{
			EmbeddedType::Night,
			qColor("485761"),
			qColor("5ca7d4"),
			qColor("6b808d"),
			qColor("6b808d"),
			qColor("5ca7d4"),
			name(tr::lng_settings_theme_tinted),
			":/gui/night.tdesktop-theme",
			qColor("5288c1")
		},
		EmbeddedScheme{
			EmbeddedType::NightGreen,
			qColor("485761"),
			qColor("6b808d"),
			qColor("6b808d"),
			qColor("6b808d"),
			qColor("75bfb5"),
			name(tr::lng_settings_theme_night),
			":/gui/night-green.tdesktop-theme",
			qColor("3fc1b0")
		},
	};
}

std::vector<QColor> DefaultAccentColors(EmbeddedType type) {
	const auto qColor = [](auto hex) {
		return style::ColorFromHex(hex);
	};
	switch (type) {
	case EmbeddedType::DayBlue:
		return {
			qColor("45bce7"),
			qColor("52b440"),
			qColor("d46c99"),
			qColor("df8a49"),
			qColor("9978c8"),
			qColor("c55245"),
			qColor("687b98"),
			qColor("dea922"),
		};
	case EmbeddedType::Default:
		return {
			qColor("45bce7"),
			qColor("52b440"),
			qColor("d46c99"),
			qColor("df8a49"),
			qColor("9978c8"),
			qColor("c55245"),
			qColor("687b98"),
			qColor("dea922"),
		};
	case EmbeddedType::Night:
		return {
			qColor("58bfe8"),
			qColor("466f42"),
			qColor("aa6084"),
			qColor("a46d3c"),
			qColor("917bbd"),
			qColor("ab5149"),
			qColor("697b97"),
			qColor("9b834b"),
		};
	case EmbeddedType::NightGreen:
		return {
			qColor("60a8e7"),
			qColor("4e9c57"),
			qColor("ca7896"),
			qColor("cc925c"),
			qColor("a58ed2"),
			qColor("d27570"),
			qColor("7b8799"),
			qColor("cbac67"),
		};
	}
	Unexpected("Type in Window::Theme::AccentColors.");
}

Fn<void(style::palette&)> PreparePaletteCallback(
		bool dark,
		std::optional<QColor> accent) {
	return [=](style::palette &palette) {
		using namespace Theme;
		const auto &embedded = EmbeddedThemes();
		const auto i = ranges::find(
			embedded,
			dark ? EmbeddedType::Night : EmbeddedType::Default,
			&EmbeddedScheme::type);
		Assert(i != end(embedded));
		const auto colorizer = accent
			? ColorizerFrom(*i, *accent)
			: style::colorizer();

		auto instance = Instance();
		const auto loaded = LoadFromFile(
			(dark ? kNightBaseFile : kDayBaseFile).utf16(),
			&instance,
			nullptr,
			nullptr,
			colorizer);
		Assert(loaded);
		palette.finalize();
		palette = instance.palette;
	};
}

Fn<void(style::palette&)> PrepareCurrentPaletteCallback() {
	return [=, data = style::main_palette::save()](style::palette &palette) {
		palette.load(data);
	};
}

std::unique_ptr<style::palette> PrepareEmbeddedPalette(
		EmbeddedType type,
		std::optional<QColor> accent) {
	const auto embedded = EmbeddedThemes();
	const auto i = ranges::find(embedded, type, &EmbeddedScheme::type);
	Assert(i != end(embedded));
	const auto colorizer = accent
		? ColorizerFrom(*i, *accent)
		: style::colorizer();

	auto result = std::make_unique<style::palette>();
	if (i->path.isEmpty()) {
		result->reset(colorizer);
		return result;
	}
	auto instance = Instance();
	const auto loaded = LoadFromFile(
		i->path,
		&instance,
		nullptr,
		nullptr,
		colorizer);
	Assert(loaded);
	result->finalize();
	*result = instance.palette;
	return result;
}

EmbeddedAccentRecipe::EmbeddedAccentRecipe(EmbeddedType type)
: _scheme(EmbeddedSchemeOf(type)) {
	using style::internal::GetPaletteIndex;
	using namespace AccentBridge;

	const auto colorizer = ColorizerFrom(_scheme, _scheme.accentColor);
	const auto count = style::palette::kCount;
	const auto rows = style::main_palette::data();
	auto defaults = std::vector<Row>(count);
	auto names = std::vector<QLatin1String>(count);
	auto rules = std::vector<std::uint8_t>(count);
	for (const auto &row : rows) {
		const auto index = GetPaletteIndex(row.name);
		Assert(index > 1);
		defaults[index] = { {}, View(row.value), View(row.fallback) };
		names[index] = row.name;
		rules[index] = (colorizer.ignoreKeys.contains(row.name) ? 1 : 0)
			| (colorizer.keepContrast.contains(row.name) ? 2 : 0);
	}

	auto owned = std::vector<std::pair<QByteArray, QByteArray>>();
	if (!_scheme.path.isEmpty()) {
		const auto content = ReadPaletteContent(_scheme.path);
		Assert(content.has_value());
		const auto read = ReadPaletteValues(*content, [&](
				QLatin1String name,
				QLatin1String value) {
			owned.emplace_back(
				QByteArray(name.data(), name.size()),
				QByteArray(value.data(), value.size()));
			return true;
		});
		Assert(read);
	}
	auto overrides = std::vector<Row>();
	overrides.reserve(owned.size());
	for (const auto &[name, value] : owned) {
		overrides.push_back({
			{ name.constData(), std::size_t(name.size()) },
			{ value.constData(), std::size_t(value.size()) },
			{},
		});
	}

	auto pairs = std::array<Pair, kContrastPairs.size()>();
	for (auto i = std::size_t(); i != pairs.size(); ++i) {
		const auto &[over, under] = kContrastPairs[i];
		pairs[i] = { GetPaletteIndex(over), GetPaletteIndex(under) };
		Assert(pairs[i].over > 1 && pairs[i].under > 1);
	}
	auto slots = std::vector<Slot>(count);
	auto leaves = std::vector<AccentBridge::Leaf>(count);
	const auto used = td_theme_accent_recipe(
		defaults.data(),
		count,
		overrides.data(),
		overrides.size(),
		pairs.data(),
		pairs.size(),
		rules.data(),
		colorizer.was.hue,
		colorizer.hueThreshold,
		+[](const char *data, std::size_t size) -> std::int32_t {
			return GetPaletteIndex(QLatin1String(data, size));
		},
		+[](std::uint32_t raw) -> std::int32_t {
			auto hue = 0;
			auto saturation = 0;
			auto value = 0;
			Unpack(raw).getHsv(&hue, &saturation, &value);
			return hue;
		},
		slots.data(),
		leaves.data());
	_leaves.reserve(used);
	for (auto i = std::size_t(); i != used; ++i) {
		_leaves.push_back({ names[leaves[i].rule], Unpack(leaves[i].raw) });
	}
	const auto operand = [&](int index) {
		const auto &slot = slots[index];
		return (slot.leaf >= 0)
			? Operand{ .leaf = slot.leaf }
			: Operand{ .fixed = Unpack(slot.raw) };
	};
	for (const auto &pair : pairs) {
		const auto over = operand(pair.over);
		const auto under = operand(pair.under);
		if (over.leaf >= 0 || under.leaf >= 0) {
			_contrast.push_back({ names[pair.over], pair.over, over, under });
		}
	}
	for (auto index = 0; index != count; ++index) {
		if (slots[index].writeKey) {
			Assert(index > 1);
			_keys.push_back({ names[index], index, slots[index].leaf });
		}
	}
}

bool EmbeddedAccentRecipe::apply(
		style::palette &palette,
		const QColor &accent) const {
	const auto colorizer = ColorizerFrom(_scheme, accent);
	auto values = std::vector<QColor>();
	values.reserve(_leaves.size());
	for (const auto &leaf : _leaves) {
		auto r = uchar(leaf.raw.red());
		auto g = uchar(leaf.raw.green());
		auto b = uchar(leaf.raw.blue());
		style::colorize(leaf.rule, r, g, b, colorizer);
		values.push_back(QColor(r, g, b, leaf.raw.alpha()));
	}
	const auto value = [&](const Operand &operand) {
		return (operand.leaf >= 0) ? values[operand.leaf] : operand.fixed;
	};
	auto written = false;
	const auto write = [&](QLatin1String name, int index, QColor color) {
		if (palette.colorAtIndex(index)->c.rgba() != color.rgba()) {
			palette.setColor(name, color);
			written = true;
		}
	};
	for (const auto &key : _keys) {
		write(key.name, key.index, values[key.leaf]);
	}
	for (const auto &pair : _contrast) {
		write(
			pair.name,
			pair.index,
			style::internal::EnsureContrast(
				value(pair.over),
				value(pair.under)));
	}
	return written;
}

const EmbeddedAccentRecipe &AccentRecipe(EmbeddedType type) {
	static auto cache = base::flat_map<
		EmbeddedType,
		std::unique_ptr<EmbeddedAccentRecipe>>();
	const auto i = cache.find(type);
	if (i != end(cache)) {
		return *i->second;
	}
	return *cache.emplace(
		type,
		std::make_unique<EmbeddedAccentRecipe>(type)).first->second;
}

Ui::ChatThemeBackground PrepareDefaultBackground(bool dark) {
	if (!dark) {
		const auto paper = Data::DefaultWallPaper();
		return Ui::PrepareBackgroundImage({
			.path = u":/gui/art/background.tgv"_q,
			.gzipSvg = true,
			.colors = paper.backgroundColors(),
			.isPattern = true,
			.patternOpacity = paper.patternOpacity(),
			.generateGradient = true,
			.gradientRotation = paper.gradientRotation(),
		});
	}
	auto instance = Instance();
	const auto loaded = LoadFromFile(
		kNightBaseFile.utf16(),
		&instance,
		nullptr,
		nullptr,
		style::colorizer());
	Assert(loaded);
	auto prepared = Ui::PreprocessBackgroundImage(
		std::move(instance.background));
	prepared.setDevicePixelRatio(style::DevicePixelRatio());
	return {
		.prepared = prepared,
		.preparedForTiled = Ui::PrepareImageForTiled(prepared),
		.colorForFill = Ui::CalculateImageMonoColor(prepared),
		.tile = instance.tiled,
	};
}

QByteArray AccentColors::serialize() const {
	auto entries = std::vector<AccentBridge::Entry>();
	entries.reserve(_data.size());
	for (const auto &[type, color] : _data) {
		entries.push_back({ static_cast<std::int32_t>(type), Pack(color) });
	}
	auto result = QByteArray();
	if (!entries.empty()) {
		result.resize(4 + entries.size() * 8);
		const auto written = AccentBridge::td_theme_accent_encode(
			entries.data(),
			entries.size(),
			result.data());
		Assert(written == std::size_t(result.size()));
	}
	return result;
}

bool AccentColors::setFromSerialized(const QByteArray &serialized) {
	auto entries = std::array<AccentBridge::Entry, kMaxAccentColors>();
	const auto count = AccentBridge::td_theme_accent_decode(
		serialized.constData(),
		serialized.size(),
		entries.data());
	if (count < 0) {
		return false;
	}
	auto data = base::flat_map<EmbeddedType, QColor>();
	for (auto i = 0; i != count; ++i) {
		data.emplace(
			static_cast<EmbeddedType>(entries[i].type),
			Unpack(entries[i].raw));
	}
	_data = std::move(data);
	return true;
}

void AccentColors::set(EmbeddedType type, const QColor &value) {
	_data.emplace_or_assign(type, value);
}

void AccentColors::clear(EmbeddedType type) {
	_data.remove(type);
}

std::optional<QColor> AccentColors::get(EmbeddedType type) const {
	const auto i = _data.find(type);
	return (i != end(_data)) ? std::make_optional(i->second) : std::nullopt;
}

} // namespace Theme
} // namespace Window
