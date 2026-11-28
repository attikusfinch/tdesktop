// Telegram Desktop Rust migration, GPL-3.0-or-later; pinned data/data_sparse_ids.
#pragma once
#include "data/tg_merged_slice.h"
#include "data/tg_merged_slice_lifecycle.h"
#include <cstdlib>
#include <utility>
#include <vector>

inline void MergedRequire(uint8_t status) {
	if (status != TG_MERGED_OK)
		std::abort();
}
struct MergedOwner {
	TgMergedSlice *handle = nullptr;
	explicit MergedOwner(const TgMergedInput &input) {
		MergedRequire(tg_merged_slice_new(&input, &handle));
	}
	MergedOwner(const MergedOwner &other) {
		MergedRequire(tg_merged_slice_clone(other.handle, &handle));
	}
	MergedOwner &operator=(const MergedOwner &other) {
		if (this != &other) {
			TgMergedSlice *copy = nullptr;
			MergedRequire(tg_merged_slice_clone(other.handle, &copy));
			tg_merged_slice_free(handle);
			handle = copy;
		}
		return *this;
	}
	MergedOwner(MergedOwner &&other) noexcept : MergedOwner(TgMergedInput{}) {
		MergedRequire(tg_merged_slice_move_into(handle, other.handle));
	}
	MergedOwner &operator=(MergedOwner &&other) noexcept {
		if (this != &other)
			MergedRequire(tg_merged_slice_move_into(handle, other.handle));
		return *this;
	}
	~MergedOwner() {
		tg_merged_slice_free(handle);
	}
};
template <typename Slice>
inline TgMergedSliceInput MergedInputSlice(const Slice &slice,
                                           std::vector<int64_t> &ids) {
	ids.reserve(size_t(slice.size()));
	for (int i = 0; i != slice.size(); ++i)
		ids.push_back(slice[i].bare);
	TgMergedSliceInput result{};
	result.ids = ids.data();
	result.length = ids.size();
	if (auto v = slice.fullCount()) {
		result.flags |= TG_MERGED_HAS_FULL;
		result.full = *v;
	}
	if (auto v = slice.skippedBefore()) {
		result.flags |= TG_MERGED_HAS_BEFORE;
		result.before = *v;
	}
	if (auto v = slice.skippedAfter()) {
		result.flags |= TG_MERGED_HAS_AFTER;
		result.after = *v;
	}
	return result;
}
inline std::optional<int> MergedOptional(TgMergedOptionalInt value) {
	return value.present ? std::optional<int>(value.value) : std::nullopt;
}
