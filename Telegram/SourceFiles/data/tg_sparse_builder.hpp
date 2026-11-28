/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * data/data_sparse_ids.{h,cpp}, e8b22f48; original LEGAL notice applies. */
#pragma once
#include "data/tg_sparse_builder.h"
#include "data/tg_sparse_builder_lifecycle.h"
#include <cstdlib>
#include <mutex>
#include <vector>

inline void SparseBuilderRequire(uint8_t status) {
	if (status != TG_BUILDER_OK)
		std::abort();
}
struct SparseBuilderOwner {
	TgSparseBuilder *handle;
	mutable std::mutex reads;
	SparseBuilderOwner(int64_t key, int before, int after)
	    : handle(tg_sparse_builder_new(key, before, after)) {
		if (!handle)
			std::abort();
	}
	SparseBuilderOwner(const SparseBuilderOwner &) = delete;
	SparseBuilderOwner &operator=(const SparseBuilderOwner &) = delete;
	~SparseBuilderOwner() {
		tg_sparse_builder_free(handle);
	}
};
struct SparseBuilderFrame {
	TgSparseBuilder *owner;
	TgSparseBuilderFrame *frame = nullptr;
	SparseBuilderFrame(TgSparseBuilder *o, const TgBuilderOperation &op) : owner(o) {
		SparseBuilderRequire(tg_sparse_builder_begin(owner, &op, &frame));
	}
	~SparseBuilderFrame() {
		SparseBuilderRequire(tg_sparse_builder_frame_free(owner, frame));
	}
	SparseBuilderFrame(const SparseBuilderFrame &) = delete;
	SparseBuilderFrame &operator=(const SparseBuilderFrame &) = delete;
};
