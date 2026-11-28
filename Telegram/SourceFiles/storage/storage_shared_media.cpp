/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "storage/storage_shared_media.h"

#include <rpl/map.h>

namespace Storage {

static_assert(kSharedMediaTypeCount == 13);


SharedMedia::SharedMedia(SharedMedia &&other)
: _owner(std::move(other._owner))
, _banks(std::move(other._banks))
, _sliceUpdated(std::move(other._sliceUpdated))
, _oneRemoved(std::move(other._oneRemoved))
, _allRemoved(std::move(other._allRemoved))
, _bottomInvalidated(std::move(other._bottomInvalidated))
, _lifetime(std::move(other._lifetime)) {
}

SharedMedia &SharedMedia::operator=(SharedMedia &&other) {
  _owner=std::move(other._owner); _banks=std::move(other._banks);
  _sliceUpdated=std::move(other._sliceUpdated);
  _oneRemoved=std::move(other._oneRemoved);
  _allRemoved=std::move(other._allRemoved);
  _bottomInvalidated=std::move(other._bottomInvalidated);
  _lifetime=std::move(other._lifetime);
 return *this;
}

template <typename Q> void SharedMedia::drive(uint8_t command,Q &query) {
 TgSharedScope scope(_owner,command);
 Lists *cached=nullptr;
 uint64_t cachedToken=0;
 for (;;) {
  const auto a=scope.next();
  if (a.kind==TG_SHARED_COMPLETE) return;
  TgSharedMediaResponse response{};
  response.kind=TG_SHARED_UNIT;
  if (a.kind==TG_SHARED_INPUTS) {
   response.kind=TG_SHARED_INPUT_REPLY;
   response.inputs.key.peer=tgSharedPeer(query.peerId);
   if constexpr (requires { query.topicRootId; }) response.inputs.key.topic=query.topicRootId.bare;
   if constexpr (requires { query.monoforumPeerId; }) response.inputs.key.monoforum=tgSharedPeer(query.monoforumPeerId);
   if constexpr (requires { query.types; }) response.inputs.mask=tgSharedMask(query.types);
   if constexpr (requires { query.type; }) response.inputs.media_type=int32_t(query.type);
  } else if (a.kind==TG_SHARED_CREATE) {
   const auto [it,inserted]=_banks.try_emplace(a.bank);
   tgSharedCheck(inserted);
   const auto peer=tgSharedPeerFrom<PeerId>(a.key.peer);
   const auto topic=MsgId(a.key.topic);
   const auto monoforum=tgSharedPeerFrom<PeerId>(a.key.monoforum);
   for (auto index=0;index!=kSharedMediaTypeCount;++index) {
    const auto type=static_cast<SharedMediaType>(index);
    it->second[index].sliceUpdated()
    | rpl::map([=](const SparseIdsSliceUpdate &update) {
       return SharedMediaSliceUpdate(peer,topic,monoforum,type,update);
      }) | rpl::start_to_stream(_sliceUpdated,_lifetime);
   }
  } else if (a.kind==TG_SHARED_DROP) {
   tgSharedCheck(_banks.erase(a.bank)==1);
   if (cachedToken==a.bank) { cached=nullptr; cachedToken=0; }
  } else if (a.kind==TG_SHARED_LIST) {
   if (cachedToken!=a.bank) {
    const auto it=_banks.find(a.bank);tgSharedCheck(it!=_banks.end());
    cached=&it->second;cachedToken=a.bank;
   }
   tgSharedCheck(a.media_type<kSharedMediaTypeCount);
   auto &list=(*cached)[a.media_type];
   constexpr uint8_t expected =
    std::is_same_v<Q,SharedMediaAddNew> ? TG_SHARED_LIST_NEW :
    std::is_same_v<Q,SharedMediaAddExisting> ? TG_SHARED_LIST_EXISTING :
    std::is_same_v<Q,SharedMediaAddSlice> ? TG_SHARED_LIST_SLICE :
    std::is_same_v<Q,SharedMediaRemoveOne> ? TG_SHARED_LIST_REMOVE_ONE :
    std::is_same_v<Q,SharedMediaRemoveAll> ? TG_SHARED_LIST_REMOVE_ALL : TG_SHARED_LIST_INVALIDATE;
   tgSharedCheck(a.operation==expected);
   if constexpr (std::is_same_v<Q,SharedMediaAddNew>) list.addNew(query.messageId);
   else if constexpr (std::is_same_v<Q,SharedMediaAddExisting>) list.addExisting(query.messageId,query.noSkipRange,query.incrementCount);
   else if constexpr (std::is_same_v<Q,SharedMediaAddSlice>) list.addSlice(std::move(query.messageIds),query.noSkipRange,query.count);
   else if constexpr (std::is_same_v<Q,SharedMediaRemoveOne>) list.removeOne(query.messageId,query.onlyMatched);
   else if constexpr (std::is_same_v<Q,SharedMediaRemoveAll>) list.removeAll();
   else if constexpr (std::is_same_v<Q,SharedMediaInvalidateBottom>) list.invalidateBottom();
   else tgSharedCheck(false);
  } else if (a.kind==TG_SHARED_NOTIFY) {
   constexpr uint8_t expected = std::is_same_v<Q,SharedMediaRemoveOne> ? TG_SHARED_ONE_REMOVED :
    std::is_same_v<Q,SharedMediaRemoveAll> ? TG_SHARED_ALL_REMOVED : TG_SHARED_BOTTOM_INVALIDATED;
   tgSharedCheck(a.event==expected);
   scope.finish();
   if constexpr (std::is_same_v<Q,SharedMediaRemoveOne>) _oneRemoved.fire(std::move(query));
   else if constexpr (std::is_same_v<Q,SharedMediaRemoveAll>) _allRemoved.fire(std::move(query));
   else if constexpr (std::is_same_v<Q,SharedMediaInvalidateBottom>) _bottomInvalidated.fire(std::move(query));
   else tgSharedCheck(false);
   return;
  } else tgSharedCheck(false);
  scope.resume(response);
 }
}
const SharedMedia::Lists *SharedMedia::lookup(const SharedMediaKey &key) const {
 const TgSharedMediaKey k{tgSharedPeer(key.peerId),key.topicRootId.bare,tgSharedPeer(key.monoforumPeerId)};
 uint64_t bank=0;
 tgSharedCheck(tg_shared_media_lookup(_owner.get(),&k,int32_t(key.type),&bank)==TG_SHARED_OK);
 if (!bank) return nullptr;
 const auto i=_banks.find(bank);tgSharedCheck(i!=_banks.end());
 return &i->second;
}
void SharedMedia::add(SharedMediaAddNew &&query) { drive(TG_SHARED_ADD_NEW,query); }
void SharedMedia::add(SharedMediaAddExisting &&query) { drive(TG_SHARED_ADD_EXISTING,query); }
void SharedMedia::add(SharedMediaAddSlice &&query) { drive(TG_SHARED_ADD_SLICE,query); }
void SharedMedia::remove(SharedMediaRemoveOne &&query) { drive(TG_SHARED_REMOVE_ONE,query); }
void SharedMedia::remove(SharedMediaRemoveAll &&query) { drive(TG_SHARED_REMOVE_ALL,query); }
void SharedMedia::invalidate(SharedMediaInvalidateBottom &&query) { drive(TG_SHARED_INVALIDATE,query); }
void SharedMedia::unload(SharedMediaUnloadThread &&query) { drive(TG_SHARED_UNLOAD_THREAD,query); }
void SharedMedia::unload(SharedMediaUnloadAllTopics &&query) { drive(TG_SHARED_UNLOAD_TOPICS,query); }

rpl::producer<SharedMediaResult> SharedMedia::query(SharedMediaQuery &&query) const {
 if (const auto lists=lookup(query.key)) return (*lists)[int(query.key.type)].query(
  SparseIdsListQuery(query.key.messageId,query.limitBefore,query.limitAfter));
 return [](auto consumer) { consumer.put_done();return rpl::lifetime(); };
}
SharedMediaResult SharedMedia::snapshot(const SharedMediaQuery &query) const {
 if (const auto lists=lookup(query.key)) return (*lists)[int(query.key.type)].snapshot(
  SparseIdsListQuery(query.key.messageId,query.limitBefore,query.limitAfter));
 return {};
}
bool SharedMedia::empty(const SharedMediaKey &key) const {
 if (const auto lists=lookup(key)) return (*lists)[int(key.type)].empty();
 return true;
}

rpl::producer<SharedMediaSliceUpdate> SharedMedia::sliceUpdated() const {
	return _sliceUpdated.events();
}

rpl::producer<SharedMediaRemoveOne> SharedMedia::oneRemoved() const {
	return _oneRemoved.events();
}

rpl::producer<SharedMediaRemoveAll> SharedMedia::allRemoved() const {
	return _allRemoved.events();
}

rpl::producer<SharedMediaInvalidateBottom> SharedMedia::bottomInvalidated() const {
	return _bottomInvalidated.events();
}

} // namespace Storage
