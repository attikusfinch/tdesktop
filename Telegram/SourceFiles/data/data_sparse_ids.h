/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "data/data_abstract_sparse_ids.h"
#include "data/data_messages.h"
#include "data/tg_merged_slice.hpp"
#include "data/tg_sparse_builder.hpp"

namespace Storage {
struct SparseIdsListResult;
struct SparseIdsSliceUpdate;
} // namespace Storage

class SparseIdsSlice final : public AbstractSparseIds<base::flat_set<MsgId>> {
public:
	using Key = MsgId;
	using AbstractSparseIds<base::flat_set<MsgId>>::AbstractSparseIds;

};

using SparseUnsortedIdsSlice = AbstractSparseIds<std::vector<MsgId>>;

class SparseIdsMergedSlice {
public:
	using UniversalMsgId = MsgId;
	static constexpr MsgId kScheduledTopicId = ScheduledMaxMsgId;
	static constexpr MsgId kSavedMusicTopicId = ScheduledMaxMsgId + 1;

	struct Key {
		Key(
			PeerId peerId,
			MsgId topicRootId,
			PeerId monoforumPeerId,
			PeerId migratedPeerId,
			UniversalMsgId universalId)
		: peerId(peerId)
		, topicRootId(topicRootId)
		, monoforumPeerId(monoforumPeerId)
		, migratedPeerId((topicRootId || monoforumPeerId) ? 0 : migratedPeerId)
		, universalId(universalId) {
		}

		friend inline constexpr bool operator==(
			const Key &,
			const Key &) = default;

		PeerId peerId = 0;
		MsgId topicRootId = 0;
		PeerId monoforumPeerId = 0;
		PeerId migratedPeerId = 0;
		UniversalMsgId universalId = 0;
	};

	SparseIdsMergedSlice(Key key);
	SparseIdsMergedSlice(
		Key key,
		SparseIdsSlice part,
		std::optional<SparseIdsSlice> migrated);
	SparseIdsMergedSlice(
		Key key,
		SparseUnsortedIdsSlice unsorted);

	std::optional<int> fullCount() const;
	std::optional<int> skippedBefore() const;
	std::optional<int> skippedAfter() const;
	std::optional<int> indexOf(FullMsgId fullId) const;
	int size() const;
	FullMsgId operator[](int index) const;
	std::optional<int> distance(const Key &a, const Key &b) const;
	std::optional<FullMsgId> nearest(UniversalMsgId id) const;

	using SimpleViewerFunction = rpl::producer<SparseIdsSlice>(
		PeerId peerId,
		MsgId topicRootId,
		PeerId monoforumPeerId,
		SparseIdsSlice::Key simpleKey,
		int limitBefore,
		int limitAfter);
	static rpl::producer<SparseIdsMergedSlice> CreateViewer(
		SparseIdsMergedSlice::Key key,
		int limitBefore,
		int limitAfter,
		Fn<SimpleViewerFunction> simpleViewer);

private:
	static TgMergedKey Raw(const Key &key);
	static TgMergedMapping Map(const Key &key);
	static SparseIdsSlice::Key PartKey(const Key &key);
	static SparseIdsSlice::Key MigratedKey(const Key &key);
	static MergedOwner Make(Key key);
	static MergedOwner Make(
		Key key,
		const SparseIdsSlice &part,
		const std::optional<SparseIdsSlice> &migrated);
	static MergedOwner Make(Key key, const SparseUnsortedIdsSlice &part);

	std::optional<int> count(uint32_t kind) const;

	MergedOwner _owner;
};

class SparseIdsSliceBuilder {
public:
	using Key = SparseIdsSlice::Key;

	SparseIdsSliceBuilder(Key key, int limitBefore, int limitAfter);
	SparseIdsSliceBuilder(SparseIdsSliceBuilder &&other);
	SparseIdsSliceBuilder &operator=(SparseIdsSliceBuilder &&other);

	bool applyInitial(const Storage::SparseIdsListResult &result);
	bool applyUpdate(const Storage::SparseIdsSliceUpdate &update);
	bool removeOne(MsgId messageId);
	bool removeAll();
	bool invalidateBottom();

	void checkInsufficient();
	struct AroundData {
		MsgId aroundId = 0;
		Data::LoadDirection direction = Data::LoadDirection::Around;

		inline bool operator<(const AroundData &other) const {
			return (aroundId < other.aroundId)
				|| ((aroundId == other.aroundId)
					&& (direction < other.direction));
		}
	};
	auto insufficientAround() const {
		return _insufficientAround.events();
	}

	SparseIdsSlice snapshot() const;

private:
	bool run(const TgBuilderOperation &operation);
	SparseBuilderOwner _owner;
	rpl::event_stream<AroundData> _insufficientAround;
};
