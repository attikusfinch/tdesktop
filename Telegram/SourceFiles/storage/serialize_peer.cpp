/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "storage/serialize_peer.h"

#include "data/data_channel.h"
#include "data/data_chat.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "main/main_session.h"
#include "storage/serialize_common.h"
#include "storage/serialize_peer_rust.h"
#include "ui/image/image.h"
#include "ui/text/format_values.h" // Ui::FormatPhone

#include <array>

namespace Serialize {
namespace {

using namespace PeerCodec;

struct Fields {
	QDataStream *stream = nullptr;
	int appVersion = 0;
	bool peek = false;
	PeerId peerId = {};
	std::optional<ImageLocation> image;
	const ImageLocation *imageToWrite = nullptr;
	quint64 id = {};
	quint64 versionTag = {};
	qint32 version = {};
	quint64 photoId = {};
	qint32 photoVideo = {};
	QString first = {};
	QString last = {};
	QString phone = {};
	QString username = {};
	quint64 access = {};
	quint32 flags = {};
	QString placeholder = {};
	quint32 lastseen = {};
	qint32 contact = {};
	qint32 botVersion = {};
	qint32 guest = {};
	QString name = {};
	qint32 count = {};
	qint32 date = {};
	qint32 bodyVersion = {};
	qint32 creatorLow = {};
	qint32 creatorHigh = {};
	qint32 oldForbidden = {};
	QString invite = {};
	qint32 width = {};
	qint32 height = {};
	qint32 dc = {};
	quint64 volume = {};
	qint32 local = {};
	quint64 secret = {};
	QByteArray reference = {};
	QByteArray imageBytes = {};
};

template <typename T>
std::uint64_t Read(QDataStream &stream, T &value) {
	stream >> value;
	if constexpr (sizeof(T) == sizeof(quint64)) {
		return std::uint64_t(value);
	} else {
		return quint32(value);
	}
}

template <typename T>
std::uint64_t ReadValue(QDataStream &stream, T &value) {
	stream >> value;
	return 0;
}

std::uint64_t ReadField(void *context, Field field, std::uint64_t) {
	auto &f = *static_cast<Fields*>(context);
	auto &stream = *f.stream;
	switch (field) {
	case Field::Id: return Read(stream, f.id);
	case Field::VersionTag:
		f.photoId = Read(stream, f.versionTag);
		return f.versionTag;
	case Field::ValidId:
		f.peerId = DeserializePeerId(f.id);
		if (f.peek) {
			DEBUG_LOG(("peekUserPhone.id: %1").arg(f.peerId.value));
		}
		return f.peerId && (!f.peek || peerIsUser(f.peerId));
	case Field::Image:
		f.image = readImageLocation(f.appVersion, stream);
		return f.image.has_value();
	case Field::Version: return Read(stream, f.version);
	case Field::PhotoId: return Read(stream, f.photoId);
	case Field::PhotoVideo: return Read(stream, f.photoVideo);
	case Field::First: return ReadValue(stream, f.first);
	case Field::Last: return ReadValue(stream, f.last);
	case Field::Phone: return ReadValue(stream, f.phone);
	case Field::Username: return ReadValue(stream, f.username);
	case Field::Access: return Read(stream, f.access);
	case Field::Flags: return Read(stream, f.flags);
	case Field::Placeholder: return ReadValue(stream, f.placeholder);
	case Field::Lastseen: return Read(stream, f.lastseen);
	case Field::Contact: return Read(stream, f.contact);
	case Field::BotVersion: return Read(stream, f.botVersion);
	case Field::Guest: return Read(stream, f.guest);
	case Field::Name: return ReadValue(stream, f.name);
	case Field::Count: return Read(stream, f.count);
	case Field::Date: return Read(stream, f.date);
	case Field::BodyVersion: return Read(stream, f.bodyVersion);
	case Field::CreatorLow: return Read(stream, f.creatorLow);
	case Field::CreatorHigh: return Read(stream, f.creatorHigh);
	case Field::OldForbidden: return Read(stream, f.oldForbidden);
	case Field::Invite: return ReadValue(stream, f.invite);
	case Field::Width: return Read(stream, f.width);
	case Field::Height: return Read(stream, f.height);
	case Field::Dc: return Read(stream, f.dc);
	case Field::Volume: return Read(stream, f.volume);
	case Field::Local: return Read(stream, f.local);
	case Field::Secret: return Read(stream, f.secret);
	case Field::Reference: return ReadValue(stream, f.reference);
	case Field::ImageBytes: return ReadValue(stream, f.imageBytes);
	case Field::Status: return stream.status() == QDataStream::Ok;
	case Field::ImageTag: break;
	}
	return 0;
}

template <typename T>
std::uint64_t Write(QDataStream *stream, const T &value) {
	*stream << value;
	return 0;
}

std::uint64_t Write(QDataStream *stream, const QString &value) {
	if (!stream) {
		return stringSize(value);
	}
	*stream << value;
	return 0;
}

std::uint64_t WriteField(void *context, Field field, std::uint64_t value) {
	const auto &f = *static_cast<const Fields*>(context);
	const auto stream = f.stream;
	switch (field) {
	case Field::Image:
		if (!stream) {
			return imageLocationSize(*f.imageToWrite);
		}
		writeImageLocation(*stream, *f.imageToWrite);
		return 0;
	case Field::ImageTag: return Write(stream, qint32(quint32(value)));
	case Field::ImageBytes: return Write(stream, f.imageToWrite->serialize());
	case Field::Id: return Write(stream, f.id);
	case Field::VersionTag: return Write(stream, quint64(value));
	case Field::Version: return Write(stream, qint32(value));
	case Field::PhotoId: return Write(stream, f.photoId);
	case Field::PhotoVideo: return Write(stream, f.photoVideo);
	case Field::First: return Write(stream, f.first);
	case Field::Last: return Write(stream, f.last);
	case Field::Phone: return Write(stream, f.phone);
	case Field::Username: return Write(stream, f.username);
	case Field::Access: return Write(stream, f.access);
	case Field::Flags: return Write(stream, f.flags);
	case Field::Placeholder: return Write(stream, f.placeholder);
	case Field::Lastseen: return Write(stream, f.lastseen);
	case Field::Contact: return Write(stream, f.contact);
	case Field::BotVersion: return Write(stream, f.botVersion);
	case Field::Guest: return Write(stream, f.guest);
	case Field::Name: return Write(stream, f.name);
	case Field::Count: return Write(stream, f.count);
	case Field::Date: return Write(stream, f.date);
	case Field::BodyVersion: return Write(stream, f.bodyVersion);
	case Field::CreatorLow: return Write(stream, qint32(value));
	case Field::CreatorHigh: return Write(stream, qint32(value));
	case Field::OldForbidden: return Write(stream, qint32(value));
	case Field::Invite: return Write(stream, f.invite);
	default: return 0;
	}
}

uint32 WriteOrSize(QDataStream *stream, not_null<PeerData*> peer) {
	auto f = Fields();
	f.stream = stream;
	f.id = SerializePeerId(peer->id);
	f.photoId = peer->userpicPhotoId();
	const auto image = peer->userpicLocation();
	f.imageToWrite = &image;
	f.photoVideo = peer->userpicHasVideo() ? 1 : 0;
	auto kind = Kind::Unknown;
	auto creator = uint64(0);
	if (const auto user = peer->asUser()) {
		kind = Kind::User;
		f.first = user->firstName;
		f.last = user->lastName;
		f.phone = user->phone();
		f.username = user->username();
		f.access = user->accessHash();
		f.flags = quint32(user->flags());
		f.placeholder = user->isBot()
			? user->botInfo->inlinePlaceholder
			: QString();
		f.lastseen = user->lastseen().serialize();
		f.contact = user->isContact() ? 1 : 0;
		f.botVersion = user->isBot() ? user->botInfo->version : -1;
		f.guest = user->isBot() && user->botInfo
			&& user->botInfo->supportsGuestChat;
	} else if (const auto chat = peer->asChat()) {
		kind = Kind::Chat;
		f.name = chat->name();
		f.count = chat->count;
		f.date = chat->date;
		f.bodyVersion = chat->version();
		creator = chat->creator.bare;
		f.flags = quint32(chat->flags());
		f.invite = chat->inviteLink();
	} else if (const auto channel = peer->asChannel()) {
		kind = Kind::Channel;
		f.name = channel->name();
		f.access = channel->accessHash();
		f.date = channel->date;
		f.flags = quint32(channel->flags());
		f.invite = channel->inviteLink();
	}
	return tdesktop_storage_peer_write_or_size(
		&f, WriteField, kind, creator, !stream);
}

template <typename Saved, typename Flag>
constexpr FlagMapping MapFlag(Saved saved, Flag current) {
	return { std::uint64_t(saved), std::uint64_t(current) };
}

} // namespace

int imageLocationSize(const ImageLocation &location) {
	return tdesktop_storage_peer_image_size(location.serializeSize());
}

void writeImageLocation(QDataStream &stream, const ImageLocation &location) {
	auto fields = Fields();
	fields.stream = &stream;
	fields.imageToWrite = &location;
	tdesktop_storage_peer_write_image(&fields, WriteField);
}

std::optional<ImageLocation> readImageLocation(
		int streamAppVersion,
		QDataStream &stream) {
	auto f = Fields();
	f.stream = &stream;
	const auto format = tdesktop_storage_peer_read_image(
		&f, ReadField, streamAppVersion);
	if (format == ImageFormat::Legacy) {
		return ImageLocation(
			DownloadLocation{ StorageFileLocation(
				f.dc,
				UserId(0), // self
				MTP_inputFileLocation(
					MTP_long(f.volume),
					MTP_int(f.local),
					MTP_long(f.secret),
					MTP_bytes(f.reference))) },
			f.width,
			f.height);
	} else if (format == ImageFormat::Modern) {
		return ImageLocation::FromSerialized(f.imageBytes);
	}
	return std::nullopt;
}

uint32 peerSize(not_null<PeerData*> peer) {
	return WriteOrSize(nullptr, peer);
}

void writePeer(QDataStream &stream, not_null<PeerData*> peer) {
	WriteOrSize(&stream, peer);
}

PeerData *readPeer(
		not_null<Main::Session*> session,
		int streamAppVersion,
		QDataStream &stream) {
	auto f = Fields();
	f.stream = &stream;
	f.appVersion = streamAppVersion;
	if (!tdesktop_storage_peer_read_header(&f, ReadField)) {
		return nullptr;
	}
	const auto peerId = f.peerId;
	auto userpicAccessHash = uint64(0);

	const auto selfId = session->userPeerId();
	const auto loaded = (peerId == selfId)
		? session->user().get()
		: session->data().peerLoaded(peerId);
	const auto apply = !loaded || !loaded->isLoaded();
	const auto result = loaded ? loaded : session->data().peer(peerId).get();
	if (apply) {
		result->setLoadedStatus(PeerData::LoadedStatus::Normal);
	}
	if (const auto user = result->asUser()) {
		const auto modernLastseen = tdesktop_storage_peer_read_body(
			&f, ReadField, Kind::User, streamAppVersion, f.version);
		userpicAccessHash = f.access;

		if (apply) {
			const auto showPhone = !user->isServiceUser()
				&& (user->id != selfId)
				&& (f.contact <= 0);
			const auto pname = (showPhone && !f.phone.isEmpty())
				? Ui::FormatPhone(f.phone)
				: QString();

			user->setPhone(f.phone);
			user->setName(f.first, f.last, pname, f.username);
			using Saved = MTPDuser::Flag;
			using Flag = UserDataFlag;
			static constexpr auto kMappings = std::array{
				MapFlag(Saved::f_deleted, Flag::Deleted),
				MapFlag(Saved::f_verified, Flag::Verified),
				MapFlag(Saved::f_scam, Flag::Scam),
				MapFlag(Saved::f_fake, Flag::Fake),
				MapFlag(Saved::f_bot_inline_geo, Flag::BotInlineGeo),
				MapFlag(Saved::f_support, Flag::Support),
				MapFlag(Saved::f_contact, Flag::Contact),
				MapFlag(Saved::f_mutual_contact, Flag::MutualContact),
			};
			const auto flags = tdesktop_storage_peer_flags(
				Kind::User,
				streamAppVersion,
				f.flags,
				user->flags().value(),
				0,
				0,
				0,
				kMappings.data(),
				kMappings.size());
			user->setFlags(UserDataFlags::from_raw(uint32(flags)));
			user->setAccessHash(f.access);
			user->updateLastseen(modernLastseen
				? Data::LastseenStatus::FromSerialized(f.lastseen)
				: Data::LastseenStatus::FromLegacy(f.lastseen));
			user->setIsContact(f.contact == 1);
			user->setBotInfoVersion(f.botVersion);
			if (user->isBot() && user->botInfo) {
				user->botInfo->supportsGuestChat = (f.guest == 1);
			}
			if (!f.placeholder.isEmpty() && user->isBot()) {
				user->botInfo->inlinePlaceholder = f.placeholder;
			}
		}
	} else if (const auto chat = result->asChat()) {
		tdesktop_storage_peer_read_body(
			&f, ReadField, Kind::Chat, streamAppVersion, f.version);
		if (apply) {
			const auto creator = UserId(tdesktop_storage_peer_creator(
				uint32(f.creatorLow), uint32(f.creatorHigh)));
			chat->setName(f.name);
			chat->count = f.count;
			chat->date = f.date;

			// We don't save participants, admin status and banned rights.
			// So we don't restore the version field, info is still unknown.
			chat->setVersion(0);

			using Saved = MTPDchat::Flag;
			using Flag = ChatDataFlag;
			static constexpr auto kMappings = std::array{
				MapFlag(Saved::f_left, Flag::Left),
				MapFlag(Saved::f_creator, Flag::Creator),
				MapFlag(Saved::f_deactivated, Flag::Deactivated),
				MapFlag(Saved(1U << 31), Flag::Forbidden),
				MapFlag(Saved::f_call_active, Flag::CallActive),
				MapFlag(Saved::f_call_not_empty, Flag::CallNotEmpty),
			};
			const auto flags = tdesktop_storage_peer_flags(
				Kind::Chat,
				streamAppVersion,
				f.flags,
				chat->flags().value(),
				f.creatorHigh,
				uint64(Flag::Left),
				uint64(Flag::Forbidden),
				kMappings.data(),
				kMappings.size());
			chat->setFlags(ChatDataFlags::from_raw(int(flags)));

			chat->creator = creator;
			chat->setInviteLink(f.invite);
		}
	} else if (const auto channel = result->asChannel()) {
		tdesktop_storage_peer_read_body(
			&f, ReadField, Kind::Channel, streamAppVersion, f.version);
		userpicAccessHash = f.access;

		if (apply) {
			channel->setName(f.name, QString());
			channel->setAccessHash(f.access);
			channel->date = f.date;

			using Saved = MTPDchannel::Flag;
			using Flag = ChannelDataFlag;
			static constexpr auto kMappings = std::array{
				MapFlag(Saved::f_broadcast, Flag::Broadcast),
				MapFlag(Saved::f_verified, Flag::Verified),
				MapFlag(Saved::f_scam, Flag::Scam),
				MapFlag(Saved::f_fake, Flag::Fake),
				MapFlag(Saved::f_megagroup, Flag::Megagroup),
				MapFlag(Saved::f_gigagroup, Flag::Gigagroup),
				MapFlag(Saved::f_username, Flag::Username),
				MapFlag(Saved::f_signatures, Flag::Signatures),
				MapFlag(Saved::f_has_link, Flag::HasLink),
				MapFlag(Saved::f_slowmode_enabled, Flag::SlowmodeEnabled),
				MapFlag(Saved::f_call_active, Flag::CallActive),
				MapFlag(Saved::f_call_not_empty, Flag::CallNotEmpty),
				MapFlag(Saved(1U << 31), Flag::Forbidden),
				MapFlag(Saved::f_left, Flag::Left),
				MapFlag(Saved::f_creator, Flag::Creator),
			};
			const auto flags = tdesktop_storage_peer_flags(
				Kind::Channel,
				streamAppVersion,
				f.flags,
				channel->flags().value(),
				f.oldForbidden,
				0,
				uint64(Flag::Forbidden),
				kMappings.data(),
				kMappings.size());
			channel->setFlags(ChannelDataFlags::from_raw(uint64(flags)));

			channel->setInviteLink(f.invite);
		}
	}
	if (apply) {
		const auto location = f.image->convertToModernPeerPhoto(
			result->id.value,
			userpicAccessHash,
			f.photoId);
		result->setUserpic(f.photoId, location, (f.photoVideo == 1));
	}
	return result;
}

QString peekUserPhone(int streamAppVersion, QDataStream &stream) {
	auto f = Fields();
	f.stream = &stream;
	f.appVersion = streamAppVersion;
	f.peek = true;
	if (!tdesktop_storage_peer_read_header(&f, ReadField)) {
		return nullptr;
	}
	tdesktop_storage_peer_read_body(
		&f, ReadField, Kind::PeekUserPhone, streamAppVersion, f.version);
	DEBUG_LOG(("peekUserPhone.data: %1 %2 %3"
		).arg(f.first, f.last, f.phone));
	return f.phone;
}

} // namespace Serialize
