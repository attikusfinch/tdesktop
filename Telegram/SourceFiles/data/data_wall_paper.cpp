/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "data/data_wall_paper.h"

#include "data/data_wall_paper_rust.h"

#include <algorithm>
#include <array>
#include <limits>

#include "core/application.h"
#include "data/data_document.h"
#include "data/data_file_origin.h"
#include "data/data_session.h"
#include "main/main_session.h"
#include "ui/chat/chat_theme.h"
#include "ui/color_int_conversion.h"

#include <QtEndian>

namespace Ui {

QColor ColorFromSerialized(MTPint serialized) {
	return ColorFromSerialized(serialized.v);
}

std::optional<QColor> MaybeColorFromSerialized(
		const tl::conditional<MTPint> &mtp) {
	return mtp ? ColorFromSerialized(*mtp) : std::optional<QColor>();
}

} // namespace Ui

namespace Data {
namespace {

[[nodiscard]] quint32 SerializeColor(const QColor &color) {
	return (quint32(std::clamp(color.red(), 0, 255)) << 16)
		| (quint32(std::clamp(color.green(), 0, 255)) << 8)
		| quint32(std::clamp(color.blue(), 0, 255));
}

[[nodiscard]] WallpaperText WallpaperUnits(const QString &text) {
	return { text.utf16(), std::size_t(text.size()) };
}

[[nodiscard]] std::vector<QColor> NativeColors(const WallpaperColors &colors) {
	auto result = std::vector<QColor>();
	result.reserve(colors.count);
	for (auto i = 0U; i != colors.count; ++i) {
		result.push_back(Ui::ColorFromSerialized(quint32(colors.rgb[i])));
	}
	return result;
}

[[nodiscard]] std::vector<QColor> ColorsFromMTP(
		const MTPDwallPaperSettings &data) {
	auto rgb = std::array<std::uint32_t, 4>();
	auto present = std::uint8_t(0);
	const auto read = [&](int index, const tl::conditional<MTPint> &value) {
		if (value) {
			rgb[index] = std::uint32_t(value->v);
			present |= std::uint8_t(1 << index);
		}
	};
	read(0, data.vbackground_color());
	read(1, data.vsecond_background_color());
	read(2, data.vthird_background_color());
	read(3, data.vfourth_background_color());
	return NativeColors(tdesktop_wallpaper_mtp_colors(rgb.data(), present));
}

[[nodiscard]] WallpaperColors ParseColors(const QString &string) {
	return tdesktop_wallpaper_parse_colors(WallpaperUnits(string));
}

[[nodiscard]] QString StringFromColors(const std::vector<QColor> &colors) {
	Expects(!colors.empty());

	auto rgb = std::vector<WallpaperRgb>();
	rgb.reserve(colors.size());
	for (const auto &color : colors) {
		rgb.push_back({ color.red(), color.green(), color.blue() });
	}
	auto encoded = QByteArray(qsizetype(rgb.size() * 7), '\0');
	const auto size = tdesktop_wallpaper_encode_colors(
		rgb.data(),
		rgb.size(),
		encoded.data());
	return QString::fromLatin1(encoded.constData(), qsizetype(size));
}

} // namespace

WallPaper::WallPaper(WallPaperId id) : _id(id) {
}

void WallPaper::setLocalImageAsThumbnail(std::shared_ptr<Image> image) {
	Expects(IsDefaultWallPaper(*this)
		|| IsLegacy1DefaultWallPaper(*this)
		|| IsCustomWallPaper(*this));
	Expects(_thumbnail == nullptr);

	_thumbnail = std::move(image);
}

WallPaperId WallPaper::id() const {
	return _id;
}

QString WallPaper::emojiId() const {
	return _emojiId;
}

bool WallPaper::equals(const WallPaper &paper) const {
	return (_flags == paper._flags)
		&& (_slug == paper._slug)
		&& (_emojiId == paper._emojiId)
		&& (_backgroundColors == paper._backgroundColors)
		&& (_rotation == paper._rotation)
		&& (_intensity == paper._intensity)
		&& (_blurred == paper._blurred)
		&& (_document == paper._document);
}

const std::vector<QColor> WallPaper::backgroundColors() const {
	return _backgroundColors;
}

DocumentData *WallPaper::document() const {
	return _document;
}

Image *WallPaper::localThumbnail() const {
	return _thumbnail.get();
}

bool WallPaper::isPattern() const {
	return _flags & WallPaperFlag::Pattern;
}

bool WallPaper::isDefault() const {
	return _flags & WallPaperFlag::Default;
}

bool WallPaper::isCreator() const {
	return _flags & WallPaperFlag::Creator;
}

bool WallPaper::isDark() const {
	return _flags & WallPaperFlag::Dark;
}

bool WallPaper::isLocal() const {
	return !document() && _thumbnail;
}

bool WallPaper::isBlurred() const {
	return _blurred;
}

int WallPaper::patternIntensity() const {
	return _intensity;
}

float64 WallPaper::patternOpacity() const {
	return _intensity / 100.;
}

int WallPaper::gradientRotation() const {
	// In case of complex gradients rotation value is dynamic.
	return tdesktop_wallpaper_presentation(
		_backgroundColors.size(),
		_intensity,
		_rotation,
		isPattern()).gradientRotation;
}

bool WallPaper::hasShareUrl() const {
	return !_slug.isEmpty();
}

QStringList WallPaper::collectShareParams() const {
	const auto presentation = tdesktop_wallpaper_presentation(
		_backgroundColors.size(),
		_intensity,
		_rotation,
		isPattern());
	auto result = QStringList();
	if (presentation.shareColors) {
		result.push_back("bg_color=" + StringFromColors(_backgroundColors));
	}
	if (presentation.shareIntensity) {
		result.push_back("intensity=" + QString::number(_intensity));
	}
	if (presentation.shareRotation) {
		result.push_back("rotation=" + QString::number(_rotation));
	}
	if (_blurred) {
		result.push_back("mode=blur");
	}
	return result;
}

bool WallPaper::isNull() const {
	return !_id && _slug.isEmpty() && _backgroundColors.empty();
}

QString WallPaper::key() const {
	if (isNull()) {
		return QString();
	}
	const auto base = _slug.isEmpty()
		? (_id
			? QString::number(_id)
			: StringFromColors(backgroundColors()))
		: ("bg/" + _slug);
	auto params = collectShareParams();
	if (_document && !isPattern()) {
		params += u"&intensity="_q + QString::number(_intensity);
	}
	return params.isEmpty() ? base : (base + '?' + params.join('&'));
}

QString WallPaper::shareUrl(not_null<Main::Session*> session) const {
	if (!hasShareUrl()) {
		return QString();
	}
	const auto base = session->createInternalLinkFull("bg/" + _slug);
	const auto params = collectShareParams();
	return params.isEmpty() ? base : (base + '?' + params.join('&'));
}

void WallPaper::loadDocument() const {
	if (_document) {
		_document->save(fileOrigin(), QString());
	}
}

FileOrigin WallPaper::fileOrigin() const {
	return FileOriginWallpaper(_id, _accessHash, _ownerId, _slug);
}

UserId WallPaper::ownerId() const {
	return _ownerId;
}

MTPInputWallPaper WallPaper::mtpInput(not_null<Main::Session*> session) const {
	return (_ownerId && _ownerId != session->userId() && !_slug.isEmpty())
		? MTP_inputWallPaperSlug(MTP_string(_slug))
		: MTP_inputWallPaper(MTP_long(_id), MTP_long(_accessHash));
}

MTPWallPaperSettings WallPaper::mtpSettings() const {
	const auto serializeForIndex = [&](int index) {
		return (_backgroundColors.size() > index)
			? MTP_int(SerializeColor(_backgroundColors[index]))
			: MTP_int(0);
	};
	using Flag = MTPDwallPaperSettings::Flag;
	const auto flagForIndex = [&](int index) {
		return (_backgroundColors.size() <= index)
			? Flag(0)
			: (index == 0)
			? Flag::f_background_color
			: (index == 1)
			? Flag::f_second_background_color
			: (index == 2)
			? Flag::f_third_background_color
			: Flag::f_fourth_background_color;
	};
	return MTP_wallPaperSettings(
		MTP_flags((_blurred ? Flag::f_blur : Flag(0))
			| Flag::f_intensity
			| Flag::f_rotation
			| (_emojiId.isEmpty() ? Flag() : Flag::f_emoticon)
			| flagForIndex(0)
			| flagForIndex(1)
			| flagForIndex(2)
			| flagForIndex(3)),
		serializeForIndex(0),
		serializeForIndex(1),
		serializeForIndex(2),
		serializeForIndex(3),
		MTP_int(_intensity),
		MTP_int(_rotation),
		MTP_string(_emojiId));
}

WallPaper WallPaper::withUrlParams(
		const QMap<QString, QString> &params) const {
	const auto mode = params.value("mode");
	const auto candidates = std::array{
		_slug,
		params.value("bg_color"),
		params.value("gradient"),
		params.value("color"),
		params.value("slug"),
	};
	auto candidateViews = std::array<WallpaperText, candidates.size()>();
	std::transform(
		candidates.begin(),
		candidates.end(),
		candidateViews.begin(),
		WallpaperUnits);
	auto intensityOk = false;
	const auto intensity = params.value("intensity").toInt(&intensityOk);
	const auto settings = tdesktop_wallpaper_url_settings(
		WallpaperUnits(mode),
		candidateViews.data(),
		candidateViews.size(),
		intensityOk ? intensity : std::numeric_limits<std::int32_t>::max(),
		params.value("rotation").toInt(),
		kDefaultIntensity);
	auto result = *this;
	result._blurred = (settings.blurred != 0);
	result._backgroundColors = NativeColors(settings.colors);
	result._intensity = settings.intensity;
	result._rotation = settings.rotation;
	return result;
}

WallPaper WallPaper::withBlurred(bool blurred) const {
	auto result = *this;
	result._blurred = blurred;
	return result;
}

WallPaper WallPaper::withPatternIntensity(int intensity) const {
	auto result = *this;
	result._intensity = intensity;
	return result;
}

WallPaper WallPaper::withBackgroundColors(std::vector<QColor> colors) const {
	auto result = *this;
	result._backgroundColors = std::move(colors);
	if (ParseColors(_slug).count != 0) {
		result._slug = StringFromColors(result._backgroundColors);
	}
	return result;
}

WallPaper WallPaper::withParamsFrom(const WallPaper &other) const {
	auto result = *this;
	result._blurred = other._blurred;
	if (!other._backgroundColors.empty()) {
		result._backgroundColors = other._backgroundColors;
		if (ParseColors(_slug).count != 0) {
			result._slug = StringFromColors(result._backgroundColors);
		}
	}
	result._intensity = other._intensity;
	if (other.isPattern()) {
		result._flags |= WallPaperFlag::Pattern;
	}
	return result;
}

WallPaper WallPaper::withoutImageData() const {
	auto result = *this;
	result._thumbnail = nullptr;
	return result;
}

std::optional<WallPaper> WallPaper::Create(
		not_null<Main::Session*> session,
		const MTPWallPaper &data) {
	return data.match([&](const MTPDwallPaper &data) {
		return Create(session, data);
	}, [](const MTPDwallPaperNoFile &data) {
		return Create(data);
	});
}

std::optional<WallPaper> WallPaper::Create(
		not_null<Main::Session*> session,
		const MTPDwallPaper &data) {
	const auto document = session->data().processDocument(
		data.vdocument());
	if (!document->checkWallPaperProperties()) {
		return std::nullopt;
	}
	auto result = WallPaper(data.vid().v);
	result._accessHash = data.vaccess_hash().v;
	result._ownerId = session->userId();
	result._flags = (data.is_dark() ? WallPaperFlag::Dark : WallPaperFlag(0))
		| (data.is_pattern() ? WallPaperFlag::Pattern : WallPaperFlag(0))
		| (data.is_default() ? WallPaperFlag::Default : WallPaperFlag(0))
		| (data.is_creator() ? WallPaperFlag::Creator : WallPaperFlag(0));
	result._slug = qs(data.vslug());
	result._document = document;
	if (const auto settings = data.vsettings()) {
		settings->match([&](const MTPDwallPaperSettings &data) {
			result._blurred = data.is_blur();
			if (const auto intensity = data.vintensity()) {
				result._intensity = intensity->v;
			}
			if (result.isPattern()) {
				result._backgroundColors = ColorsFromMTP(data);
				if (const auto rotation = data.vrotation()) {
					result._rotation = rotation->v;
				}
			}
		});
	}
	return result;
}

std::optional<WallPaper> WallPaper::Create(const MTPDwallPaperNoFile &data) {
	auto result = WallPaper(data.vid().v);
	result._flags = (data.is_dark() ? WallPaperFlag::Dark : WallPaperFlag(0))
		| (data.is_default() ? WallPaperFlag::Default : WallPaperFlag(0));
	result._blurred = false;
	result._backgroundColors.clear();
	if (const auto settings = data.vsettings()) {
		settings->match([&](const MTPDwallPaperSettings &data) {
			result._blurred = data.is_blur();
			result._backgroundColors = ColorsFromMTP(data);
			if (const auto rotation = data.vrotation()) {
				result._rotation = rotation->v;
			}
			result._emojiId = qs(data.vemoticon().value_or_empty());
		});
	}
	return result;
}

QByteArray WallPaper::serialize() const {
	auto colors = std::vector<std::uint32_t>();
	colors.reserve(_backgroundColors.size());
	for (const auto &color : _backgroundColors) {
		colors.push_back(SerializeColor(color));
	}
	const auto fields = WallpaperPersistence{
		_id,
		_accessHash,
		_ownerId.bare,
		std::uint32_t(qint32(_flags)),
		_intensity,
		_rotation,
		_blurred ? 1U : 0U,
	};
	const auto slug = _slug.isNull() ? WallpaperText{} : WallpaperUnits(_slug);
	const auto encode = [&](std::uint8_t *out, std::size_t capacity) {
		return tdesktop_wallpaper_encode(
			&fields, slug, colors.data(), colors.size(), out, capacity);
	};
	using Size = decltype(QByteArray().size());
	const auto size = encode(nullptr, 0);
	if (!size || size > std::size_t(std::numeric_limits<Size>::max())) {
		return {};
	}
	auto result = QByteArray(Size(size), Qt::Uninitialized);
	const auto written = encode(
		reinterpret_cast<std::uint8_t*>(result.data()),
		std::size_t(result.size()));
	Assert(written == size);
	return result;
}

std::optional<WallPaper> WallPaper::FromSerialized(
		const QByteArray &serialized) {
	auto decoded = WallpaperDecoded();
	if (!tdesktop_wallpaper_decode(
			reinterpret_cast<const std::uint8_t*>(serialized.constData()),
			std::size_t(serialized.size()),
			&decoded)) {
		return std::nullopt;
	}
	const auto &fields = decoded.fields;
	auto result = WallPaper(fields.id);
	result._accessHash = fields.accessHash;
	result._ownerId = UserId(BareId(fields.ownerId));
	result._flags = WallPaperFlags::from_raw(qint32(fields.flags));
	if (decoded.slugOffset) {
		result._slug = QStringLiteral("");
		if (decoded.slugSize) {
			const auto count = qsizetype(decoded.slugSize / sizeof(char16_t));
			result._slug.resize(count);
			qFromBigEndian<quint16>(
				serialized.constData() + decoded.slugOffset,
				count,
				result._slug.data());
		}
	}
	result._blurred = (fields.blurred == 1);
	result._backgroundColors = NativeColors(decoded.colors);
	result._intensity = fields.intensity;
	result._rotation = fields.rotation;
	return result;
}

std::optional<WallPaper> WallPaper::FromLegacySerialized(
		quint64 id,
		quint64 accessHash,
		quint32 flags,
		QString slug) {
	auto result = WallPaper(id);
	result._accessHash = accessHash;
	result._flags = WallPaperFlags::from_raw(
		qint32(tdesktop_wallpaper_legacy_flags(flags)));
	result._slug = slug;
	if (const auto colors = ParseColors(slug); colors.count == 1) {
		result._backgroundColors = NativeColors(colors);
	}
	return result;
}

std::optional<WallPaper> WallPaper::FromLegacyId(qint32 legacyId) {
	const auto id = tdesktop_wallpaper_legacy_id(legacyId);
	auto result = WallPaper(id);
	result._flags = WallPaperFlags::from_raw(
		qint32(tdesktop_wallpaper_legacy_id_flags(id)));
	return result;
}

std::optional<WallPaper> WallPaper::FromColorsSlug(const QString &slug) {
	const auto colors = ParseColors(slug);
	if (!colors.count) {
		return std::nullopt;
	}
	auto result = CustomWallPaper();
	result._slug = slug;
	result._backgroundColors = NativeColors(colors);
	return result;
}

WallPaper WallPaper::FromEmojiId(const QString &emojiId) {
	auto result = WallPaper(0);
	result._emojiId = emojiId;
	return result;
}

WallPaper WallPaper::ConstructDefault() {
	auto result = WallPaper(
		tdesktop_wallpaper_builtin_id(WallpaperIdentity::Default)
	).withPatternIntensity(50).withBackgroundColors({
		QColor(219, 221, 187),
		QColor(107, 165, 135),
		QColor(213, 216, 141),
		QColor(136, 184, 132),
	});
	result._flags |= WallPaperFlag::Default | WallPaperFlag::Pattern;
	return result;
}

WallPaper ThemeWallPaper() {
	return WallPaper(tdesktop_wallpaper_builtin_id(WallpaperIdentity::Theme));
}

bool IsThemeWallPaper(const WallPaper &paper) {
	return tdesktop_wallpaper_classify_id(paper.id())
		== WallpaperIdentity::Theme;
}

WallPaper CustomWallPaper() {
	return WallPaper(tdesktop_wallpaper_builtin_id(WallpaperIdentity::Custom));
}

bool IsCustomWallPaper(const WallPaper &paper) {
	return tdesktop_wallpaper_classify_id(paper.id())
		== WallpaperIdentity::Custom;
}

WallPaper Legacy1DefaultWallPaper() {
	return WallPaper(
		tdesktop_wallpaper_builtin_id(WallpaperIdentity::Legacy1Default));
}

bool IsLegacy1DefaultWallPaper(const WallPaper &paper) {
	return tdesktop_wallpaper_classify_id(paper.id())
		== WallpaperIdentity::Legacy1Default;
}

bool IsLegacy2DefaultWallPaper(const WallPaper &paper) {
	return tdesktop_wallpaper_classify_id(paper.id())
		== WallpaperIdentity::Legacy2Default;
}

bool IsLegacy3DefaultWallPaper(const WallPaper &paper) {
	return tdesktop_wallpaper_classify_id(paper.id())
		== WallpaperIdentity::Legacy3Default;
}

bool IsLegacy4DefaultWallPaper(const WallPaper &paper) {
	return tdesktop_wallpaper_classify_id(paper.id())
		== WallpaperIdentity::Legacy4Default;
}

WallPaper DefaultWallPaper() {
	return WallPaper::ConstructDefault();
}

bool IsDefaultWallPaper(const WallPaper &paper) {
	return tdesktop_wallpaper_classify_id(paper.id())
		== WallpaperIdentity::Default;
}

bool IsCloudWallPaper(const WallPaper &paper) {
	return tdesktop_wallpaper_is_cloud_id(paper.id()) != 0;
}

QImage GenerateDitheredGradient(const Data::WallPaper &paper) {
	return Ui::GenerateDitheredGradient(
		paper.backgroundColors(),
		paper.gradientRotation());
}

namespace details {

WallPaper UninitializedWallPaper() {
	return WallPaper(
		tdesktop_wallpaper_builtin_id(WallpaperIdentity::Uninitialized));
}

bool IsUninitializedWallPaper(const WallPaper &paper) {
	return tdesktop_wallpaper_classify_id(paper.id())
		== WallpaperIdentity::Uninitialized;
}

WallPaper TestingThemeWallPaper() {
	return WallPaper(
		tdesktop_wallpaper_builtin_id(WallpaperIdentity::TestingTheme));
}

bool IsTestingThemeWallPaper(const WallPaper &paper) {
	return tdesktop_wallpaper_classify_id(paper.id())
		== WallpaperIdentity::TestingTheme;
}

WallPaper TestingDefaultWallPaper() {
	return WallPaper(
		tdesktop_wallpaper_builtin_id(WallpaperIdentity::TestingDefault)
	).withParamsFrom(DefaultWallPaper());
}

bool IsTestingDefaultWallPaper(const WallPaper &paper) {
	return tdesktop_wallpaper_classify_id(paper.id())
		== WallpaperIdentity::TestingDefault;
}

WallPaper TestingEditorWallPaper() {
	return WallPaper(
		tdesktop_wallpaper_builtin_id(WallpaperIdentity::TestingEditor));
}

bool IsTestingEditorWallPaper(const WallPaper &paper) {
	return tdesktop_wallpaper_classify_id(paper.id())
		== WallpaperIdentity::TestingEditor;
}

} // namespace details
} // namespace Data
