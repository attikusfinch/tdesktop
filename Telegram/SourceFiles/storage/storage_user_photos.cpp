/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "storage/storage_user_photos.h"

#include "storage/storage_user_photos_ffi.h"

namespace Storage {

UserPhotos::List::List(std::shared_ptr<TgUserPhotos> state, UserId user)
: _state(std::move(state))
, _user(user) {
}

void UserPhotos::List::run(const TgUserPhotosOp &operation) {
	const auto state = _state;
	const auto frame = std::unique_ptr<
		TgUserPhotosFrame,
		decltype(&tg_user_photos_frame_free)>(
		tg_user_photos_frame_new(state.get(), _user.bare, &operation),
		&tg_user_photos_frame_free);
	Assert(frame != nullptr);
	while (true) {
		auto event = TgUserPhotosEvent();
		const auto status = tg_user_photos_frame_next(
			state.get(), frame.get(), &event);
		Assert(status == TG_PHOTOS_OK);
		if (!event.kind) {
			return;
		}

		auto info = TgUserPhotosInfo();
		const auto infoStatus = tg_user_photos_info(
			state.get(), _user.bare, &info);
		Assert(infoStatus == TG_PHOTOS_OK);
		auto ids = std::vector<uint64_t>(info.length);
		auto written = size_t(0);
		const auto copyStatus = tg_user_photos_copy_ids(
			state.get(), _user.bare, ids.data(), ids.size(), &written);
		Assert(copyStatus == TG_PHOTOS_OK && written == ids.size());

		// Keep the deque object stable for native subscribers. A nested
		// update changes its contents before the outer delivery resumes.
		_photoIds.assign(ids.begin(), ids.end());
		_sliceUpdated.fire(SliceUpdate{
			&_photoIds,
			event.known ? std::optional<int>(event.count) : std::nullopt,
		});
	}
}

void UserPhotos::List::setBack(PhotoId photoId) {
	auto operation = TgUserPhotosOp();
	operation.kind = TG_PHOTOS_SET_BACK;
	operation.first = photoId;
	run(operation);
}

void UserPhotos::List::addNew(PhotoId photoId) {
	auto operation = TgUserPhotosOp();
	operation.kind = TG_PHOTOS_ADD_NEW;
	operation.first = photoId;
	run(operation);
}

void UserPhotos::List::addSlice(std::vector<PhotoId> &&photoIds, int count) {
	const auto ids = std::vector<uint64_t>(photoIds.begin(), photoIds.end());
	auto operation = TgUserPhotosOp();
	operation.kind = TG_PHOTOS_ADD_SLICE;
	operation.ids = ids.data();
	operation.length = ids.size();
	operation.count = count;
	run(operation);
}

void UserPhotos::List::removeOne(PhotoId photoId) {
	auto operation = TgUserPhotosOp();
	operation.kind = TG_PHOTOS_REMOVE_ONE;
	operation.first = photoId;
	run(operation);
}

void UserPhotos::List::removeAfter(PhotoId photoId) {
	auto operation = TgUserPhotosOp();
	operation.kind = TG_PHOTOS_REMOVE_AFTER;
	operation.first = photoId;
	run(operation);
}

void UserPhotos::List::replace(PhotoId oldPhotoId, PhotoId newPhotoId) {
	auto operation = TgUserPhotosOp();
	operation.kind = TG_PHOTOS_REPLACE;
	operation.first = oldPhotoId;
	operation.second = newPhotoId;
	run(operation);
}

rpl::producer<UserPhotosResult> UserPhotos::List::query(
		UserPhotosQuery &&query) const {
	return [this, query = std::move(query)](auto consumer) {
		auto input = TgUserPhotosQuery();
		input.photo = query.key.photoId;
		input.back = query.key.back;
		input.before = query.limitBefore;
		input.after = query.limitAfter;
		const auto captured = std::unique_ptr<
			TgUserPhotosResult,
			decltype(&tg_user_photos_result_free)>(
			tg_user_photos_query_new(_state.get(), _user.bare, &input),
			&tg_user_photos_result_free);
		Assert(captured != nullptr);
		auto info = TgUserPhotosResultInfo();
		const auto status = tg_user_photos_result_info(captured.get(), &info);
		Assert(status == TG_PHOTOS_OK);
		if (info.flags & TG_PHOTOS_EMITS) {
			auto ids = std::vector<uint64_t>(info.length);
			auto written = size_t(0);
			const auto copyStatus = tg_user_photos_result_copy(
				captured.get(), ids.data(), ids.size(), &written);
			Assert(copyStatus == TG_PHOTOS_OK && written == ids.size());
			auto result = UserPhotosResult();
			if (info.flags & TG_PHOTOS_HAS_COUNT) {
				result.count = info.count;
			}
			if (info.flags & TG_PHOTOS_HAS_BEFORE) {
				result.skippedBefore = info.skipped_before;
			}
			result.skippedAfter = info.skipped_after;
			result.photoIds.assign(ids.begin(), ids.end());
			consumer.put_next(std::move(result));
		}
		consumer.put_done();
		return rpl::lifetime();
	};
}

auto UserPhotos::List::sliceUpdated() const -> rpl::producer<SliceUpdate> {
	return _sliceUpdated.events();
}

const rpl::event_stream<UserPhotosSliceUpdate> &UserPhotos::updates() const {
	if (!_sliceUpdated) {
		_sliceUpdated = std::make_unique<rpl::event_stream<UserPhotosSliceUpdate>>();
	}
	return *_sliceUpdated;
}

rpl::producer<UserPhotosSliceUpdate> UserPhotos::sliceUpdated() const {
	return updates().events();
}

std::map<UserId, UserPhotos::List>::iterator UserPhotos::enforceLists(
		UserId user) {
	auto result = _lists.find(user);
	if (result != _lists.end()) {
		return result;
	}
	if (!_state) {
		_state = std::shared_ptr<TgUserPhotos>(
			tg_user_photos_new(),
			&tg_user_photos_free);
	}
	const auto &stream = updates();
	result = _lists.try_emplace(user, _state, user).first;
	auto inserted = uint8_t(0);
	const auto status = tg_user_photos_enforce(
		_state.get(), user.bare, &inserted);
	Assert(status == TG_PHOTOS_OK && inserted);
	result->second.sliceUpdated(
	) | rpl::on_next([stream = &stream, user](
			const SliceUpdate &update) {
		stream->fire(UserPhotosSliceUpdate(
			user,
			update.photoIds,
			update.count));
	}, _lifetime);
	return result;
}

void UserPhotos::add(UserPhotosSetBack &&query) {
	auto userIt = enforceLists(query.userId);
	userIt->second.setBack(query.photoId);
}

void UserPhotos::add(UserPhotosAddNew &&query) {
	auto userIt = enforceLists(query.userId);
	userIt->second.addNew(query.photoId);
}

void UserPhotos::add(UserPhotosAddSlice &&query) {
	auto userIt = enforceLists(query.userId);
	userIt->second.addSlice(
		std::move(query.photoIds),
		query.count);
}

void UserPhotos::remove(UserPhotosRemoveOne &&query) {
	auto userIt = _lists.find(query.userId);
	if (userIt != _lists.end()) {
		userIt->second.removeOne(query.photoId);
	}
}

void UserPhotos::remove(UserPhotosRemoveAfter &&query) {
	auto userIt = _lists.find(query.userId);
	if (userIt != _lists.end()) {
		userIt->second.removeAfter(query.photoId);
	}
}

void UserPhotos::replace(UserPhotosReplace &&query) {
	auto userIt = _lists.find(query.userId);
	if (userIt != _lists.end()) {
		userIt->second.replace(query.oldPhotoId, query.newPhotoId);
	}
}

rpl::producer<UserPhotosResult> UserPhotos::query(
		UserPhotosQuery &&query) const {
	auto userIt = _lists.find(query.key.userId);
	if (userIt != _lists.end()) {
		return userIt->second.query(std::move(query));
	}
	return [](auto consumer) {
		consumer.put_done();
		return rpl::lifetime();
	};
}

} // namespace Storage
