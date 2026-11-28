/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "api/api_transcribes.h"

#include "api/api_transcribes_bridge.h"

#include "api/api_text_entities.h"
#include "apiwrap.h"
#include "data/data_channel.h"
#include "data/data_document.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_helpers.h"
#include "lang/lang_keys.h"
#include "main/main_app_config.h"
#include "main/main_session.h"
#include "main/main_session_settings.h"
#include "spellcheck/spellcheck_types.h"

namespace Api {

using namespace TranscribesBridge;

namespace {

void NotifyTranscription(
		not_null<HistoryItem*> item,
		bool roundview,
		not_null<Main::Session*> session) {
	struct Context {
		not_null<HistoryItem*> item;
		not_null<Main::Session*> session;
	};
	auto context = Context{ item, session };
	tdesktop_transcribe_notify(roundview, &context, [](void *opaque, bool view) {
		const auto &context = *static_cast<Context*>(opaque);
		if (view) {
			context.session->data().requestItemViewRefresh(context.item);
		} else {
			context.session->data().requestItemResize(context.item);
		}
	});
}

} // namespace

Transcribes::Transcribes(not_null<ApiWrap*> api)
: _session(&api->session())
, _api(&api->instance()) {
}

bool Transcribes::isRated(not_null<HistoryItem*> item) const {
	const auto fullId = item->fullId();
	for (const auto &[transcribeId, id] : _ids) {
		if (id == fullId) {
			return _session->settings().isTranscriptionRated(transcribeId);
		}
	}
	return false;
}

void Transcribes::rate(not_null<HistoryItem*> item, bool isGood) {
	const auto fullId = item->fullId();
	for (const auto &[transcribeId, id] : _ids) {
		if (id == fullId) {
			_api.request(MTPmessages_RateTranscribedAudio(
				item->history()->peer->input(),
				MTP_int(item->id),
				MTP_long(transcribeId),
				MTP_bool(isGood))).send();
			_session->settings().markTranscriptionAsRated(transcribeId);
			_session->saveSettings();
			return;
		}
	}
}

bool Transcribes::freeFor(not_null<HistoryItem*> item) const {
	if (const auto channel = item->history()->peer->asMegagroup()) {
		const auto owner = &channel->owner();
		const auto level = channel->levelHint();
		return tdesktop_transcribe_group_free(
			level,
			owner->groupFreeTranscribeLevel());
	}
	return false;
}

bool Transcribes::trialsSupport() {
	if (!_trialsSupport) {
		const auto count = _session->appConfig().get<int>(
			u"transcribe_audio_trial_weekly_number"_q,
			0);
		const auto until = _session->appConfig().get<int>(
			u"transcribe_audio_trial_cooldown_until"_q,
			0);
		_trialsSupport = tdesktop_transcribe_trials_supported(count, until);
	}
	return *_trialsSupport;
}

TimeId Transcribes::trialsRefreshAt() {
	if (tdesktop_transcribe_read_trial_config(_trialsRefreshAt)) {
		_trialsRefreshAt = _session->appConfig().get<int>(
			u"transcribe_audio_trial_cooldown_until"_q,
			0);
	}
	return _trialsRefreshAt;
}

int Transcribes::trialsCount() {
	if (tdesktop_transcribe_read_trial_config(_trialsCount)) {
		_trialsCount = _session->appConfig().get<int>(
			u"transcribe_audio_trial_weekly_number"_q,
			-1);
		return tdesktop_transcribe_configured_count(_trialsCount);
	}
	return _trialsCount;
}

crl::time Transcribes::trialsMaxLengthMs() const {
	return tdesktop_transcribe_duration_ms(_session->appConfig().get<int>(
		u"transcribe_audio_trial_duration_max"_q,
		300));
}

void Transcribes::toggle(not_null<HistoryItem*> item) {
	const auto id = item->fullId();
	auto i = _map.find(id);
	if (i == _map.end()) {
		load(item);
		_session->data().requestItemResize(item);
	} else if (tdesktop_transcribe_toggle(
			i->second.requestId,
			&i->second.shown)) {
		NotifyTranscription(item, i->second.roundview, _session);
	}
}

void Transcribes::toggleSummary(not_null<HistoryItem*> item) {
	const auto id = item->fullId();
	auto i = _summaries.find(id);
	if (i == _summaries.end()) {
		summarize(item);
	} else if (!i->second.loading) {
		auto &entry = i->second;
		if (entry.result.empty()) {
			summarize(item);
		} else {
			tdesktop_transcribe_toggle_summary(entry.premiumRequired, &entry.shown);
			_session->data().requestItemResize(item);
			if (entry.shown) {
				_session->data().requestItemShowHighlight(item);
			}
		}
	}
}

const Transcribes::Entry &Transcribes::entry(
		not_null<HistoryItem*> item) const {
	static auto empty = Entry();
	const auto i = _map.find(item->fullId());
	return (i != _map.end()) ? i->second : empty;
}

const SummaryEntry &Transcribes::summary(
		not_null<const HistoryItem*> item) const {
	static const auto empty = SummaryEntry();
	const auto i = _summaries.find(item->fullId());
	return (i != _summaries.end()) ? i->second : empty;
}

void Transcribes::apply(const MTPDupdateTranscribedAudio &update) {
	const auto id = update.vtranscription_id().v;
	const auto i = _ids.find(id);
	if (i == _ids.end()) {
		return;
	}
	const auto j = _map.find(i->second);
	if (j == _map.end()) {
		return;
	}
	const auto text = qs(update.vtext());
	j->second.result = text;
	j->second.pending = update.is_pending();
	if (const auto item = _session->data().message(i->second)) {
		NotifyTranscription(item, j->second.roundview, _session);
	}
}

void Transcribes::load(not_null<HistoryItem*> item) {
	const auto historyEntry = item->isHistoryEntry();
	if (!tdesktop_transcribe_can_request(
			historyEntry,
			historyEntry && item->isLocal())) {
		return;
	}
	const auto toggleRound = [](not_null<HistoryItem*> item, Entry &entry) {
		if (const auto media = item->media()) {
			if (const auto document = media->document()) {
				if (document->isVideoMessage()) {
					entry.roundview = true;
					document->owner().requestItemViewRefresh(item);
				}
			}
		}
	};
	const auto id = item->fullId();
	const auto requestId = _api.request(MTPmessages_TranscribeAudio(
		item->history()->peer->input(),
		MTP_int(item->id)
	)).done([=](const MTPmessages_TranscribedAudio &result) {
		const auto &data = result.data();

		const auto trialsCountChanged = data.vtrial_remains_num()
			&& tdesktop_transcribe_trial_changed(
				_trialsCount,
				data.vtrial_remains_num()->v);
		if (trialsCountChanged) {
			_trialsCount = data.vtrial_remains_num()->v;
		}
		const auto refreshAtChanged = data.vtrial_remains_until_date()
			&& tdesktop_transcribe_trial_changed(
				_trialsRefreshAt,
				data.vtrial_remains_until_date()->v);
		if (refreshAtChanged) {
			_trialsRefreshAt = data.vtrial_remains_until_date()->v;
		}
		if (trialsCountChanged) {
			ShowTrialTranscribesToast(_trialsCount, _trialsRefreshAt);
		}

		auto &entry = _map[id];
		tdesktop_transcribe_clear_request(&entry.requestId);
		entry.pending = data.is_pending();
		entry.result = qs(data.vtext());
		_ids.emplace(data.vtranscription_id().v, id);
		if (const auto item = _session->data().message(id)) {
			toggleRound(item, entry);
			_session->data().requestItemResize(item);
		}
	}).fail([=](const MTP::Error &error) {
		auto &entry = _map[id];
		tdesktop_transcribe_fail(&entry.requestId, &entry.pending, &entry.failed);
		tdesktop_transcribe_latch_error(
			error.type() == u"MSG_VOICE_TOO_LONG"_q,
			&entry.toolong);
		if (const auto item = _session->data().message(id)) {
			toggleRound(item, entry);
			_session->data().requestItemResize(item);
		}
	}).send();
	auto &entry = _map.emplace(id).first->second;
	tdesktop_transcribe_start(
		requestId,
		&entry.requestId,
		&entry.shown,
		&entry.failed,
		&entry.pending);
}

void Transcribes::summarize(not_null<HistoryItem*> item) {
	const auto historyEntry = item->isHistoryEntry();
	if (!tdesktop_transcribe_can_request(
			historyEntry,
			historyEntry && item->isLocal())) {
		return;
	}

	const auto id = item->fullId();
	const auto translatedTo = item->history()->translatedTo();
	const auto langCode = translatedTo
		? translatedTo.twoLetterCode()
		: QString();
	const auto requestId = _api.request(MTPmessages_SummarizeText(
		langCode.isEmpty()
			? MTP_flags(0)
			: MTP_flags(MTPmessages_summarizeText::Flag::f_to_lang),
		item->history()->peer->input(),
		MTP_int(item->id),
		langCode.isEmpty() ? MTPstring() : MTP_string(langCode),
		MTPstring() // tone
	)).done([=](const MTPTextWithEntities &result) {
		const auto &data = result.data();
		auto &entry = _summaries[id];
		tdesktop_transcribe_finish_summary(
			&entry.requestId,
			&entry.loading,
			&entry.premiumRequired);
		entry.languageId = translatedTo;
		entry.result = TextWithEntities(
			qs(data.vtext()),
			Api::EntitiesFromMTP(_session, data.ventities().v));
		if (const auto item = _session->data().message(id)) {
			_session->data().requestItemTextRefresh(item);
			_session->data().requestItemShowHighlight(item);
		}
	}).fail([=](const MTP::Error &error) {
		auto &entry = _summaries[id];
		tdesktop_transcribe_latch_error(
			error.type() == u"SUMMARY_FLOOD_PREMIUM"_q,
			&entry.premiumRequired);
		tdesktop_transcribe_summary_request(
			false,
			0,
			&entry.requestId,
			&entry.shown,
			&entry.loading);
		if (const auto item = _session->data().message(id)) {
			_session->data().requestItemTextRefresh(item);
		}
	}).send();

	auto &entry = _summaries.emplace(id).first->second;
	tdesktop_transcribe_summary_request(
		true,
		requestId,
		&entry.requestId,
		&entry.shown,
		&entry.loading);

	item->setHasSummaryEntry();
	_session->data().requestItemResize(item);
}

void Transcribes::checkSummaryToTranslate(FullMsgId id) {
	const auto i = _summaries.find(id);
	if (i == _summaries.end() || i->second.result.empty()) {
		return;
	}
	const auto item = _session->data().message(id);
	if (!item) {
		return;
	}
	const auto translatedTo = item->history()->translatedTo();
	if (i->second.languageId != translatedTo) {
		i->second.result = tr::lng_contacts_loading(tr::now, tr::italic);
		summarize(item);
	}
}

} // namespace Api
