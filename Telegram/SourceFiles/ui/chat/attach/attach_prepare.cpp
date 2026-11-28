/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/chat/attach/attach_prepare.h"

#include "ui/chat/attach/attach_prepare_bridge.h"

#include "core/mime_type.h"
#include "editor/scene/scene.h"
#include "lang/lang_keys.h"
#include "ui/chat/attach/attach_send_files_way.h"
#include "ui/image/image_prepare.h"
#include "ui/widgets/popup_menu.h"
#include "ui/painter.h"
#include "ui/rect.h"
#include "ui/rp_widget.h"
#include "ui/ui_utility.h"

#include "styles/style_chat.h"
#include "styles/style_chat_helpers.h"
#include "styles/style_chat_style.h"
#include "styles/style_media_player.h"

#include <QFileInfo>

namespace Ui {
namespace {

using namespace AttachPrepareBridge;
using SendFilesBoxBridge::tdesktop_send_files_album;
using SendFilesBoxBridge::tdesktop_send_files_group_type;
using SendFilesBoxBridge::tdesktop_send_files_split;

[[nodiscard]] PreparedFile::Type ReadPreparedFileType(
		const void *context,
		std::size_t index) {
	return (*static_cast<const std::vector<PreparedFile> *>(context))[index].type;
}

constexpr auto kMaxAlbumCount = 10;
constexpr auto kStandardPhotoSideLimit = 1280;

struct GroupRange {
	int from = 0;
	int till = 0;
	AlbumType type = AlbumType::None;

	[[nodiscard]] int size() const {
		return till - from;
	}
};

struct MediaBadgeCache {
	QRgb bg = 0;
	QRgb fg = 0;
	qreal ratio = 0.;
	int width = 0;
	int height = 0;
	QImage image;
};

[[nodiscard]] const QImage &MediaBadgeImage(
		MediaBadgeCache &cache,
		const QString &text) {
	const auto &font = st::mediaPlayerSpeedButton.font;
	const auto xpadding = style::ConvertScale(2.);
	const auto ypadding = 0;
	const auto stroke = style::ConvertScaleExact(1.);
	const auto width = font->width(text);
	const auto height = font->height;
	const auto ratio = style::DevicePixelRatio();
	const auto bg = st::roundedBg->c.rgba();
	const auto fg = st::roundedFg->c.rgba();
	if (cache.image.isNull()
		|| (cache.bg != bg)
		|| (cache.fg != fg)
		|| (cache.ratio != ratio)
		|| (cache.width != width)
		|| (cache.height != height)) {
		cache.bg = bg;
		cache.fg = fg;
		cache.ratio = ratio;
		cache.width = width;
		cache.height = height;
		cache.image = QImage(
			(width + 2 * xpadding + stroke) * ratio,
			(height + 2 * ypadding + stroke) * ratio,
			QImage::Format_ARGB32_Premultiplied);
		cache.image.setDevicePixelRatio(ratio);
		cache.image.fill(Qt::transparent);
		auto painter = QPainter(&cache.image);
		auto hq = PainterHighQualityEnabler(painter);
		painter.setCompositionMode(QPainter::CompositionMode_Source);
		painter.setPen(QPen(Qt::transparent, stroke));
		painter.setBrush(st::roundedBg);
		painter.setFont(font);
		painter.drawRoundedRect(
			QRectF(
				0,
				0,
				width + 2 * xpadding + stroke,
				height + 2 * ypadding + stroke),
			height / 3.,
			height / 3.);
		painter.setPen(st::roundedFg);
		painter.drawText(
			QPointF(
				xpadding + stroke / 2.,
				ypadding + font->ascent + stroke / 2.),
			text);
	}
	return cache.image;
}

[[nodiscard]] const QImage &HighQualityBadgeImage() {
	static auto cache = MediaBadgeCache();
	return MediaBadgeImage(cache, u"HD"_q);
}

[[nodiscard]] const QImage &AnimatedBadgeImage() {
	static auto cache = MediaBadgeCache();
	return MediaBadgeImage(cache, u"GIF"_q);
}

void PaintMediaBadge(
		QPainter &p,
		const style::ComposeControls &st,
		QRect rect,
		RectPart origin,
		const QImage &badge) {
	const auto outerSkip = st.photoQualityBadgeOuterSkip;
	const auto size = badge.size() / badge.devicePixelRatio();
	const auto left = (origin == RectPart::TopLeft)
		|| (origin == RectPart::BottomLeft);
	const auto top = (origin == RectPart::TopLeft)
		|| (origin == RectPart::TopRight);
	const auto x = left
		? (rect.x() + outerSkip)
		: (rect.x() + rect.width() - size.width() - outerSkip);
	const auto y = top
		? (rect.y() + outerSkip)
		: (rect.y() + rect.height() - size.height() - outerSkip);
	p.drawImage(QPointF(x, y), badge);
}

[[nodiscard]] bool SendsAnimationAsGif(const PreparedFile &file) {
	const auto job = file.animationJob.get();
	const auto still = job
		? std::get_if<Media::Encode::StillSource>(&job->source)
		: nullptr;
	return job && (!still || still->music.empty());
}

[[nodiscard]] std::vector<GroupRange> GroupRanges(
		const std::vector<PreparedFile> &files,
		SendFilesWay way,
		bool slowmode) {
	const auto sendImagesAsPhotos = way.sendImagesAsPhotos();
	const auto groupFiles = way.groupFiles() || slowmode;

	auto result = std::vector<GroupRange>();
	if (files.empty()) {
		return result;
	}
	auto from = 0;
	auto groupType = AlbumType::None;
	for (auto i = 0; i != int(files.size()); ++i) {
		const auto separate = SendsAnimationAsGif(files[i])
			|| files[i].sendsVideoAsGif();
		const auto fileGroupType = tdesktop_send_files_group_type(
			files[i].type,
			separate,
			groupFiles,
			sendImagesAsPhotos);
		const auto count = (i - from);
		if (tdesktop_send_files_split(
				groupType,
				fileGroupType,
				count,
				kMaxAlbumCount)) {
			result.push_back(GroupRange{
				.from = from,
				.till = i,
				.type = tdesktop_send_files_album(groupType, count),
			});
			from = i;
		}
		groupType = fileGroupType;
	}
	const auto till = int(files.size());
	const auto count = (till - from);
	result.push_back(GroupRange{
		.from = from,
		.till = till,
		.type = tdesktop_send_files_album(groupType, count),
	});
	return result;
}

} // namespace

PreparedFile::PreparedFile(const QString &path) : path(path) {
	const auto fileInfo = QFileInfo(path);
	displayName = fileInfo.fileName();
}

PreparedFile::PreparedFile(PreparedFile &&other) = default;

PreparedFile &PreparedFile::operator=(PreparedFile &&other) = default;

PreparedFile::~PreparedFile() = default;

bool PreparedFile::canBeInAlbumType(AlbumType album) const {
	return CanBeInAlbumType(type, album);
}

bool PreparedFile::isSticker() const {
	Expects(information != nullptr);

	return (type == PreparedFile::Type::Photo)
		&& Core::IsMimeSticker(information->filemime);
}

bool PreparedFile::isVideoFile() const {
	Expects(information != nullptr);

	using Video = Ui::PreparedFileInformation::Video;
	return (type == PreparedFile::Type::Video)
		&& v::is<Video>(information->media)
		&& !v::get<Video>(information->media).isGifv;
}

bool PreparedFile::isGifv() const {
	Expects(information != nullptr);

	using Video = Ui::PreparedFileInformation::Video;
	return (type == PreparedFile::Type::Video)
		&& v::is<Video>(information->media)
		&& v::get<Video>(information->media).isGifv;
}

bool PreparedFile::canUseHighQualityPhoto() const {
	return (type == PreparedFile::Type::Photo)
		&& (information != nullptr)
		&& !isSticker()
		&& ((originalDimensions.width() > kStandardPhotoSideLimit)
			|| (originalDimensions.height() > kStandardPhotoSideLimit));
}

int PreparedFile::videoQuality() const {
	using Video = PreparedFileInformation::Video;
	const auto video = information
		? std::get_if<Video>(&information->media)
		: nullptr;
	return video ? video->modifications.quality : 0;
}

bool PreparedFile::canEditVideo() const {
	Expects(information != nullptr);

	using Video = PreparedFileInformation::Video;
	const auto video = std::get_if<Video>(&information->media);
	// Soundless clips are sent as GIFs, but stay editable; isVideoFile() is
	// too narrow here. Playback streams either from a file or from bytes.
	return (type == PreparedFile::Type::Video)
		&& video
		&& !video->isWebmSticker
		&& (!path.isEmpty() || !content.isEmpty());
}

bool PreparedFile::sendsVideoAsGif() const {
	const auto video = information
		? std::get_if<PreparedFileInformation::Video>(&information->media)
		: nullptr;
	// A source without audio already is a GIF and grouping it has always been
	// allowed, so only a video turned into one has to leave the album.
	return video && video->hasAudio && video->modifications.gif;
}

int64 PreparedFile::memoryUsage() const {
	using Image = PreparedFileInformation::Image;
	using Song = PreparedFileInformation::Song;
	using Video = PreparedFileInformation::Video;
	auto result = int64(content.size()) + int64(preview.sizeInBytes());
	if (information) {
		v::match(information->media, [&](const Image &data) {
			result += int64(data.data.sizeInBytes())
				+ int64(data.bytes.size());
		}, [&](const Song &data) {
			result += int64(data.cover.sizeInBytes());
		}, [&](const Video &data) {
			result += int64(data.thumbnail.sizeInBytes());
		}, [](v::null_t) {
		});
	}
	if (videoCover) {
		result += videoCover->memoryUsage();
	}
	return result;
}

bool PreparedFile::hasAnimatedEditScene() const {
	const auto image = information
		? std::get_if<PreparedFileInformation::Image>(&information->media)
		: nullptr;
	return image
		&& image->modifications.paint
		&& image->modifications.paint->hasAnimatedResult();
}

bool PreparedFile::hasAudioEditScene() const {
	const auto image = information
		? std::get_if<PreparedFileInformation::Image>(&information->media)
		: nullptr;
	return image
		&& image->modifications.paint
		&& image->modifications.paint->hasSoundResult();
}

AlbumType PreparedFile::albumType(bool sendImagesAsPhotos) const {
	return tdesktop_attach_prepare_album(type, sendImagesAsPhotos);
}

bool CanBeInAlbumType(PreparedFile::Type type, AlbumType album) {
	Expects(album != AlbumType::None);

	return tdesktop_attach_prepare_album_compatible(type, album);
}

bool InsertTextOnImageCancel(const QString &text) {
	return !text.isEmpty() && !text.startsWith(u"data:image"_q);
}

int64 PreparedList::memoryUsage() const {
	auto result = int64();
	for (const auto &file : files) {
		result += file.memoryUsage();
	}
	for (const auto &file : filesToProcess) {
		result += file.memoryUsage();
	}
	return result;
}

bool PreparedList::canBeSentInSlowmode() const {
	return canBeSentInSlowmodeWith(PreparedList());
}

bool PreparedList::canBeSentInSlowmodeWith(const PreparedList &other) const {
	return tdesktop_attach_prepare_slowmode(
		&files,
		files.size(),
		&other.files,
		other.files.size(),
		!filesToProcess.empty() || !other.filesToProcess.empty(),
		kMaxAlbumCount,
		ReadPreparedFileType);
}

bool PreparedList::canAddCaption(bool compress) const {
	if (files.empty()) {
		return false;
	}
	const auto &last = files.back();
	const auto tgs = last.path.endsWith(u".tgs"_q, Qt::CaseInsensitive);
	const auto stickerMime = !tgs
		&& !compress
		&& last.information
		&& Core::IsMimeSticker(last.information->filemime);
	return tdesktop_attach_prepare_add_caption(tgs, stickerMime, compress);
}

bool PreparedList::canMoveCaption(bool sendingAlbum, bool compress) const {
	return canAddCaption(compress)
		&& tdesktop_attach_prepare_move_caption(
			&files,
			files.size(),
			kMaxAlbumCount,
			sendingAlbum,
			compress,
			ReadPreparedFileType);
}

bool PreparedList::canChangePrice(bool sendingAlbum, bool compress) const {
	return canMoveCaption(sendingAlbum, compress);
}

bool PreparedList::hasGroupOption(bool slowmode) const {
	return tdesktop_attach_prepare_group_option(
		&files, files.size(), slowmode, ReadPreparedFileType);
}

bool PreparedList::hasSendImagesAsPhotosOption(bool slowmode) const {
	return tdesktop_attach_prepare_photos_option(
		&files, files.size(), slowmode, ReadPreparedFileType);
}

bool PreparedList::canHaveEditorHintLabel() const {
	for (const auto &file : files) {
		if ((file.type == PreparedFile::Type::Photo)
			&& !Core::IsMimeSticker(file.information->filemime)) {
			return true;
		}
	}
	return false;
}

bool PreparedList::hasSticker() const {
	return ranges::any_of(files, &PreparedFile::isSticker);
}

bool PreparedList::hasSpoilerMenu(bool compress) const {
	return tdesktop_attach_prepare_spoiler(
		&files, files.size(), compress, ReadPreparedFileType);
}

bool PreparedList::hasSendLargePhotosOption(bool compress) const {
	return compress
		&& ranges::any_of(files, &PreparedFile::canUseHighQualityPhoto);
}

std::shared_ptr<PreparedBundle> PrepareFilesBundle(
		std::vector<PreparedGroup> groups,
		SendFilesWay way,
		bool ctrlShiftEnter) {
	auto totalCount = 0;
	for (const auto &group : groups) {
		totalCount += group.list.files.size();
	}
	return std::make_shared<PreparedBundle>(PreparedBundle{
		.groups = std::move(groups),
		.way = way,
		.totalCount = totalCount,
		.ctrlShiftEnter = ctrlShiftEnter,
	});
}

std::shared_ptr<PreparedBundle> MakeSingleFileBundle(PreparedList &&list) {
	const auto way = SendFilesWay();
	const auto slowmode = false;
	const auto ctrlShiftEnter = false;
	return PrepareFilesBundle(
		DivideByGroups(std::move(list), way, slowmode),
		way,
		ctrlShiftEnter);
}

int MaxAlbumItems() {
	return kMaxAlbumCount;
}

bool ValidateThumbDimensions(int width, int height) {
	return tdesktop_attach_prepare_thumb_dimensions(width, height);
}

std::vector<PreparedGroup> DivideByGroups(
		PreparedList &&list,
		SendFilesWay way,
		bool slowmode) {
	const auto ranges = GroupRanges(list.files, way, slowmode);
	auto result = std::vector<PreparedGroup>();
	result.reserve(ranges.size());
	for (const auto &range : ranges) {
		auto grouped = Ui::PreparedList();
		grouped.files.reserve(range.size());
		for (auto i = range.from; i != range.till; ++i) {
			grouped.files.push_back(std::move(list.files[i]));
		}
		result.push_back(PreparedGroup{
			.list = std::move(grouped),
			.type = range.type,
		});
	}
	return result;
}

QPixmap PrepareSongCoverForThumbnail(QImage image, int size) {
	const auto scaledSize = image.size().scaled(
		size,
		size,
		Qt::KeepAspectRatioByExpanding);
	using Option = Images::Option;
	const auto ratio = style::DevicePixelRatio();
	return PixmapFromImage(Images::Prepare(
		std::move(image),
		scaledSize * ratio,
		{
			.colored = &st::songCoverOverlayFg,
			.options = Option::RoundCircle,
			.outer = { size, size },
		}));
}

QPixmap BlurredPreviewFromPixmap(QPixmap pixmap, RectParts corners) {
	const auto image = pixmap.toImage();
	const auto skip = st::roundRadiusLarge * image.devicePixelRatio();
	auto small = image.copy(
		skip,
		skip,
		image.width() - 2 * skip,
		image.height() - 2 * skip
	).scaled(
		40,
		40,
		Qt::KeepAspectRatioByExpanding,
		Qt::SmoothTransformation);

	using namespace Images;
	return PixmapFromImage(Prepare(
		Blur(std::move(small), true),
		image.size(),
		{ .options = RoundOptions(ImageRoundRadius::Large, corners) }));
}

void PaintHighQualityBadge(
		QPainter &p,
		const style::ComposeControls &st,
		QRect rect,
		RectPart origin) {
	PaintMediaBadge(p, st, rect, origin, HighQualityBadgeImage());
}

void PaintAnimatedBadge(
		QPainter &p,
		const style::ComposeControls &st,
		QRect rect,
		RectPart origin) {
	PaintMediaBadge(p, st, rect, origin, AnimatedBadgeImage());
}

void PaintVideoQualityBadge(QPainter &p, QRect preview, int quality) {
	if (quality <= 0) {
		return;
	}
	const auto text = QString::number(quality) + 'p';
	const auto delta = st::msgDateImgDelta;
	const auto &padding = st::msgDateImgPadding;
	const auto size = QSize(
		st::normalFont->width(text) + 2 * padding.x(),
		st::normalFont->height + 2 * padding.y());
	if (preview.width() < 2 * size.width()
		|| preview.height() < 2 * size.height()) {
		return;
	}
	const auto rect = Rect(
		preview.x() + delta,
		preview.y() + preview.height() - delta - size.height(),
		size);
	auto hq = PainterHighQualityEnabler(p);
	p.setPen(Qt::NoPen);
	p.setBrush(st::msgDateImgBg);
	const auto radius = rect.height() / 2.;
	p.drawRoundedRect(rect, radius, radius);
	p.setFont(st::normalFont);
	p.setPen(st::msgDateImgFg);
	p.drawText(rect, Qt::AlignCenter, text);
}

void PaintMediaTtlBadge(QPainter &p, QRect preview, crl::time ttlSeconds) {
	if (!ttlSeconds) {
		return;
	}
	const auto singleView = (ttlSeconds == crl::time(0x7FFFFFFF));
	const auto delta = st::msgDateImgDelta;
	const auto &padding = st::msgDateImgPadding;
	const auto size = singleView
		? QSize(
			st::historyVideoMessageTtlIcon.width() + 2 * padding.y(),
			st::historyVideoMessageTtlIcon.height() + 2 * padding.y())
		: QSize(
			(st::normalFont->width(
				tr::lng_seconds_tiny(tr::now, lt_count, ttlSeconds))
				+ 2 * padding.x()),
			st::normalFont->height + 2 * padding.y());
	if (preview.width() < 2 * size.width()
		|| preview.height() < 2 * size.height()) {
		return;
	}
	const auto rect = Rect(preview.x() + delta, preview.y() + delta, size);
	auto hq = PainterHighQualityEnabler(p);
	p.setPen(Qt::NoPen);
	p.setBrush(st::msgDateImgBg);
	if (singleView) {
		p.drawEllipse(rect);
		st::historyVideoMessageTtlIcon.paintInCenter(p, rect);
	} else {
		const auto radius = rect.height() / 2.;
		p.drawRoundedRect(rect, radius, radius);
		p.setFont(st::normalFont);
		p.setPen(st::msgDateImgFg);
		p.drawText(
			rect,
			Qt::AlignCenter,
			tr::lng_seconds_tiny(tr::now, lt_count, ttlSeconds));
	}
}

} // namespace Ui
