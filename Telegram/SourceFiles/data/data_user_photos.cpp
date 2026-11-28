/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "data/data_user_photos.h"

#include "data/user_photos_builder_ffi.h"

#include <memory>

#include "api/api_peer_photo.h"
#include "apiwrap.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "main/main_session.h"
#include "storage/storage_facade.h"
#include "storage/storage_user_photos.h"

namespace {

class UserPhotosBuilderState {
public:
	UserPhotosBuilderState(
			Storage::UserPhotosKey key,
			int limitBefore,
			int limitAfter)
	: _value(Create(key, limitBefore, limitAfter), &tg_photo_builder_free) {
		Assert(_value != nullptr);
	}

	UserPhotosBuilderState(UserPhotosBuilderState &&other)
	: _value(tg_photo_builder_take(other.get()), &tg_photo_builder_free) {
		Assert(_value != nullptr);
	}

	UserPhotosBuilderState &operator=(UserPhotosBuilderState &&other) {
		const auto status = tg_photo_builder_move_into(get(), other.get());
		Assert(status == TG_PHOTO_BUILDER_OK);
		return *this;
	}

	TgPhotoBuilder *get() const {
		return _value.get();
	}

private:
	static TgPhotoBuilder *Create(
			Storage::UserPhotosKey key,
			int limitBefore,
			int limitAfter) {
		auto input = TgPhotoBuilderKey();
		input.user = key.userId.bare;
		input.photo = key.photoId;
		input.back = key.back;
		return tg_photo_builder_new(&input, limitBefore, limitAfter);
	}

	std::unique_ptr<TgPhotoBuilder, decltype(&tg_photo_builder_free)> _value;
};

} // namespace

class UserPhotosSliceBuilder {
public:
	using Key = UserPhotosSlice::Key;

	UserPhotosSliceBuilder(Key key, int limitBefore, int limitAfter);

	bool applyUpdate(const Storage::UserPhotosResult &update);
	bool applyUpdate(const Storage::UserPhotosSliceUpdate &update);
	void checkInsufficientPhotos();
	auto insufficientPhotosAround() const {
		return _insufficientPhotosAround.events();
	}

	UserPhotosSlice snapshot() const;

private:
	bool applyTransition(TgPhotoBuilderTransition transition);

	UserPhotosBuilderState _state;

	rpl::event_stream<Api::PeerPhoto::UserPhotoId> _insufficientPhotosAround;

};

UserPhotosSlice::UserPhotosSlice(Key key)
: UserPhotosSlice(
	key,
	{},
	std::nullopt,
	std::nullopt,
	std::nullopt) {
}

UserPhotosSlice::UserPhotosSlice(
	Key key,
	std::deque<PhotoId> &&ids,
	std::optional<int> fullCount,
	std::optional<int> skippedBefore,
	std::optional<int> skippedAfter)
: AbstractSparseIds<std::deque<PhotoId>>(
	ids,
	fullCount,
	skippedBefore,
	skippedAfter)
, _key(key) {
}

std::optional<int> UserPhotosSlice::distance(
		const Key &a,
		const Key &b) const {
	if (a.userId != _key.userId
		|| b.userId != _key.userId) {
		return std::nullopt;
	}
	if (const auto i = indexOf(a.photoId)) {
		if (const auto j = indexOf(b.photoId)) {
			return *j - *i;
		}
	}
	return std::nullopt;
}

UserPhotosSliceBuilder::UserPhotosSliceBuilder(
	Key key,
	int limitBefore,
	int limitAfter)
: _state(key, limitBefore, limitAfter) {
}

bool UserPhotosSliceBuilder::applyTransition(
		TgPhotoBuilderTransition transition) {
	if (transition.has_request) {
		_insufficientPhotosAround.fire(transition.request);
	}
	return transition.applied != 0;
}

bool UserPhotosSliceBuilder::applyUpdate(
		const Storage::UserPhotosResult &update) {
	auto input = TgPhotoBuilderResult();
	if (update.count) {
		input.flags |= TG_PHOTO_BUILDER_HAS_FULL;
		input.count = *update.count;
	}
	// The native merge ignores skippedBefore, even when it is present.
	input.after = update.skippedAfter;
	const auto ids = std::vector<uint64_t>(
		update.photoIds.begin(), update.photoIds.end());
	auto transition = TgPhotoBuilderTransition();
	const auto status = tg_photo_builder_result(
		_state.get(), &input, ids.data(), ids.size(), &transition);
	Assert(status == TG_PHOTO_BUILDER_OK);
	return applyTransition(transition);
}

bool UserPhotosSliceBuilder::applyUpdate(
		const Storage::UserPhotosSliceUpdate &update) {
	auto input = TgPhotoBuilderSlice();
	input.user = update.userId.bare;
	auto matches = uint8_t(0);
	const auto matchStatus = tg_photo_builder_matches_user(
		_state.get(), input.user, &matches);
	Assert(matchStatus == TG_PHOTO_BUILDER_OK);
	if (!matches) {
		return false;
	}

	if (update.count) {
		input.has_count = 1;
		input.count = *update.count;
	}
	auto ids = std::vector<uint64_t>();
	if (update.photoIds) {
		input.has_ids = 1;
		ids.assign(update.photoIds->begin(), update.photoIds->end());
	}
	auto transition = TgPhotoBuilderTransition();
	const auto status = tg_photo_builder_slice(
		_state.get(), &input, ids.data(), ids.size(), &transition);
	Assert(status == TG_PHOTO_BUILDER_OK);
	return applyTransition(transition);
}

void UserPhotosSliceBuilder::checkInsufficientPhotos() {
	auto transition = TgPhotoBuilderTransition();
	const auto status = tg_photo_builder_check(_state.get(), &transition);
	Assert(status == TG_PHOTO_BUILDER_OK);
	applyTransition(transition);
}

UserPhotosSlice UserPhotosSliceBuilder::snapshot() const {
	auto info = TgPhotoBuilderInfo();
	const auto status = tg_photo_builder_info(_state.get(), &info);
	Assert(status == TG_PHOTO_BUILDER_OK);
	auto ids = std::vector<uint64_t>(info.length);
	auto written = size_t(0);
	const auto copyStatus = tg_photo_builder_copy_ids(
		_state.get(), ids.data(), ids.size(), &written);
	Assert(copyStatus == TG_PHOTO_BUILDER_OK && written == ids.size());
	auto key = Key(UserId(info.user), PhotoId(info.photo));
	key.back = info.back != 0;
	return UserPhotosSlice(
		key,
		std::deque<PhotoId>(ids.begin(), ids.end()),
		(info.flags & TG_PHOTO_BUILDER_HAS_FULL)
			? std::optional<int>(info.full)
			: std::nullopt,
		(info.flags & TG_PHOTO_BUILDER_HAS_BEFORE)
			? std::optional<int>(info.before)
			: std::nullopt,
		info.after);
}

rpl::producer<UserPhotosSlice> UserPhotosViewer(
		not_null<Main::Session*> session,
		UserPhotosSlice::Key key,
		int limitBefore,
		int limitAfter) {
	return [=](auto consumer) {
		auto lifetime = rpl::lifetime();
		const auto builder = lifetime.make_state<UserPhotosSliceBuilder>(
			key,
			limitBefore,
			limitAfter);
		const auto applyUpdate = [=](auto &&update) {
			if (builder->applyUpdate(std::forward<decltype(update)>(update))) {
				consumer.put_next(builder->snapshot());
			}
		};
		auto requestPhotosAround = [user = session->data().user(key.userId)](
				Api::PeerPhoto::UserPhotoId photoId) {
			user->session().api().peerPhoto().requestUserPhotos(
				user,
				photoId);
		};
		builder->insufficientPhotosAround()
			| rpl::on_next(std::move(requestPhotosAround), lifetime);

		session->storage().userPhotosSliceUpdated()
			| rpl::on_next(applyUpdate, lifetime);

		session->storage().query(Storage::UserPhotosQuery(
			key,
			limitBefore,
			limitAfter
		)) | rpl::on_next_done(
			applyUpdate,
			[=] { builder->checkInsufficientPhotos(); },
			lifetime);

		return lifetime;
	};
}


rpl::producer<UserPhotosSlice> UserPhotosReversedViewer(
		not_null<Main::Session*> session,
		UserPhotosSlice::Key key,
		int limitBefore,
		int limitAfter) {
	return UserPhotosViewer(
		session,
		key,
		limitBefore,
		limitAfter
	) | rpl::map([](UserPhotosSlice &&slice) {
		slice.reverse();
		return std::move(slice);
	});
}

std::optional<PhotoId> SyncUserFallbackPhotoViewer(not_null<UserData*> user) {
	auto syncLifetime = rpl::lifetime();
	auto result = std::optional<PhotoId>(std::nullopt);

	constexpr auto kFallbackCount = 1;
	user->session().storage().query(Storage::UserPhotosQuery(
		Storage::UserPhotosKey(peerToUser(user->id), true),
		kFallbackCount,
		kFallbackCount
	)) | rpl::on_next([&](Storage::UserPhotosResult &&slice) {
		if (slice.photoIds.empty()) {
			return;
		}
		result = slice.photoIds.front();
	}, syncLifetime);
	return result;
}
