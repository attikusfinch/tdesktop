/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "api/api_authorizations.h"

#include "api/api_authorization_sessions_bridge.h"

#include "apiwrap.h"
#include "base/unixtime.h"
#include "core/application.h"
#include "core/changelogs.h"
#include "core/core_settings.h"
#include "data/business/data_business_chatbots.h"
#include "data/business/data_business_info.h"
#include "data/data_changes.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "lang/lang_keys.h"
#include "main/main_app_config.h"
#include "main/main_session.h"
#include "main/main_session_settings.h"

namespace Api {
namespace {

namespace Bridge = AuthorizationSessionsBridge;

Bridge::Utf16 TextView(const QString &text) {
	return { text.utf16(), std::size_t(text.size()) };
}

Authorizations::Entry ParseEntry(
		const MTPDauthorization &data,
		const Bridge::Entry &entry,
		const QString &version) {
	auto result = Authorizations::Entry();
	result.hash = entry.hash;
	result.incomplete = entry.incomplete;
	result.callsDisabled = entry.callsDisabled;
	result.apiId = data.vapi_id().v;

	const auto appName = (entry.client == Bridge::Client::GitHub)
		? u"Telegram Desktop (GitHub)"_q
		: (entry.client == Bridge::Client::Desktop)
		? u"Telegram Desktop"_q
		: qs(data.vapp_name());
	const auto appVer = entry.version.formatDesktop
		? Core::FormatVersionDisplay(entry.version.value)
		: entry.version.offset
		? version.mid(qsizetype(entry.version.offset))
		: version;

	result.name = result.hash
		? qs(data.vdevice_model())
		: Core::App().settings().deviceModel();

	const auto country = qs(data.vcountry());
	result.system = qs(data.vsystem_version());
	result.platform = qs(data.vplatform());
	result.activeTime = entry.active;
	result.info = QString("%1%2").arg(
		appName,
		appVer.isEmpty() ? QString() : (' ' + appVer));
	result.ip = qs(data.vip());
	result.active = result.hash
		? Authorizations::ActiveDateString(result.activeTime)
		: tr::lng_status_online(tr::now);
	result.location = country;

	return result;
}

Authorizations::List ParseList(const auto &list) {
	auto versions = std::vector<QString>();
	versions.reserve(list.size());
	auto input = std::vector<Bridge::Session>();
	input.reserve(list.size());
	for (const auto &auth : list) {
		const auto &data = auth.data();
		versions.push_back(qs(data.vapp_version()));
		const auto active = data.vdate_active().v;
		input.push_back({
			std::uint64_t(data.vhash().v),
			std::uint32_t(data.vflags().v.value()),
			data.vapi_id().v,
			active,
			active ? 0 : data.vdate_created().v,
			TextView(versions.back()),
		});
	}
	auto entries = std::vector<Bridge::Entry>(input.size());
	Bridge::td_authorization_entries(input.data(), input.size(), entries.data());
	auto result = Authorizations::List();
	result.reserve(entries.size());
	for (auto i = std::size_t(); i != entries.size(); ++i) {
		result.push_back(ParseEntry(list[i].data(), entries[i], versions[i]));
	}
	return result;
}

Bridge::UpdateKey UpdateKey(const Data::UnreviewedAuth &auth) {
	return { auth.hash, auth.botId, auth.date, auth.unconfirmed };
}

void Reconcile(
		std::vector<Data::UnreviewedAuth> &current,
		const std::vector<Data::UnreviewedAuth> &snapshot,
		const std::vector<std::uint64_t> &pending,
		bool bots) {
	const auto project = [=](const auto &list) {
		return list | ranges::views::transform([=](const auto &auth) {
			auto row = Bridge::Review{};
			row.hash = auth.hash;
			row.botId = auth.botId;
			row.date = auth.date;
			if (!bots && !auth.botId) {
				row.botAccessHash = auth.botAccessHash;
				row.unconfirmed = auth.unconfirmed;
				row.device = TextView(auth.device);
				row.location = TextView(auth.location);
				row.botName = TextView(auth.botName);
			}
			return row;
		}) | ranges::to<std::vector<Bridge::Review>>;
	};
	const auto now = project(current);
	const auto before = project(snapshot);
	auto remove = std::vector<std::uint8_t>(now.size());
	Bridge::td_authorization_reconcile(
		now.data(),
		now.size(),
		before.data(),
		before.size(),
		pending.data(),
		pending.size(),
		bots,
		remove.data());
	// The decision is complete before moving any of the borrowed QStrings.
	auto index = std::size_t();
	current.erase(std::remove_if(begin(current), end(current), [&](const auto &) {
		return remove[index++] != 0;
	}), end(current));
}

} // namespace

Authorizations::Authorizations(not_null<ApiWrap*> api)
: _session(&api->session())
, _api(&api->instance())
, _autoconfirmPeriod([=] {
	constexpr auto kFallbackCount = 604800;
	return api->session().appConfig().get<int>(
		u"authorization_autoconfirm_period"_q,
		kFallbackCount);
})
, _saveUnreviewed([=] {
	api->session().settings().setUnreviewed(_unreviewed);
	api->session().saveSettingsDelayed();
})
, _unreviewedTimer([=] {
	removeExpiredUnreviewed();
	_unreviewedChanges.fire({});
}) {
	_unreviewed = api->session().settings().unreviewed();
	crl::on_main(&api->session(), [=] {
		removeExpiredUnreviewed();
		if (!_unreviewed.empty()) {
			reload();
			_session->data().chatbots().preload();
		}
		_session->changes().peerUpdates(
			Data::PeerUpdate::Flag::Name | Data::PeerUpdate::Flag::Username
		) | rpl::on_next([=] {
			refreshBotNames();
		}, _lifetime);
	});
	_reviewTimer.setCallback([=] { reviewTimedOut(); });
	Core::App().settings().deviceModelChanges(
	) | rpl::on_next([=](const QString &model) {
		auto changed = false;
		for (auto &entry : _list) {
			if (!entry.hash) {
				entry.name = model;
				changed = true;
			}
		}
		if (changed) {
			_listChanges.fire({});
		}
	}, _lifetime);

	if (Core::App().settings().disableCallsLegacy()) {
		toggleCallsDisabledHere(true);
	}
}

void Authorizations::reload() {
	if (_requestId) {
		return;
	}

	const auto snapshot = _unreviewed;
	_requestId = _api.request(MTPaccount_GetAuthorizations(
	)).done([=](const MTPaccount_Authorizations &result) {
		_requestId = 0;
		_lastReceived = crl::now();
		const auto &data = result.data();
		_ttlDays = data.vauthorization_ttl_days().v;
		_list = ParseList(data.vauthorizations().v);
		reconcileAuthorizations(result, snapshot);
		refreshCallsDisabledHereFromCloud();
		_listChanges.fire({});
	}).fail([=] {
		_requestId = 0;
	}).send();
}

void Authorizations::cancelCurrentRequest() {
	_api.request(base::take(_requestId)).cancel();
}

void Authorizations::refreshCallsDisabledHereFromCloud() {
	const auto that = ranges::find(_list, 0, &Entry::hash);
	if (that != end(_list)
		&& !_toggleCallsDisabledRequests.contains(0)) {
		_callsDisabledHere = that->callsDisabled;
	}
}

void Authorizations::requestTerminate(
		Fn<void(const MTPBool &result)> &&done,
		Fn<void(const MTP::Error &error)> &&fail,
		std::optional<uint64> hash) {
	const auto send = [&](auto request) {
		_api.request(
			std::move(request)
		).done([=, done = std::move(done)](const MTPBool &result) {
			done(result);
			if (mtpIsTrue(result)) {
				if (hash) {
					_list.erase(
						ranges::remove(_list, *hash, &Entry::hash),
						end(_list));
				} else {
					_list.clear();
				}
				_listChanges.fire({});
			}
		}).fail(
			std::move(fail)
		).send();
	};
	if (hash) {
		send(MTPaccount_ResetAuthorization(MTP_long(*hash)));
	} else {
		send(MTPauth_ResetAuthorizations());
	}
}

Authorizations::List Authorizations::list() const {
	return _list;
}

auto Authorizations::listValue() const
-> rpl::producer<Authorizations::List> {
	return rpl::single(
		list()
	) | rpl::then(
		_listChanges.events() | rpl::map([=] { return list(); })
	);
}

rpl::producer<int> Authorizations::totalValue() const {
	return rpl::single(
		total()
	) | rpl::then(
		_listChanges.events() | rpl::map([=] { return total(); })
	);
}

void Authorizations::SortByActiveTime(List &list, List &incomplete) {
	auto times = std::vector<std::int32_t>();
	times.reserve(list.size() + incomplete.size());
	for (const auto *entries : { &list, &incomplete }) {
		for (const auto &entry : *entries) {
			times.push_back(entry.activeTime);
		}
	}
	auto order = std::vector<std::size_t>(times.size());
	if (!Bridge::td_authorization_try_sort(
			times.data(), list.size(), times.size(), order.data())) {
		// Equal timestamps retain the original library's tie ordering.
		ranges::sort(list, std::greater<>(), &Entry::activeTime);
		ranges::sort(incomplete, std::greater<>(), &Entry::activeTime);
		return;
	}
	auto offset = std::size_t();
	for (auto *entries : { &list, &incomplete }) {
		auto sorted = List();
		sorted.reserve(entries->size());
		for (auto i = std::size_t(); i != entries->size(); ++i) {
			sorted.push_back(std::move((*entries)[order[offset + i] - offset]));
		}
		offset += entries->size();
		*entries = std::move(sorted);
	}
}

void Authorizations::updateTTL(int days) {
	Bridge::td_authorization_update_ttl(
		this,
		days,
		[](void *context) {
			const auto self = static_cast<Authorizations*>(context);
			self->_api.request(self->_ttlRequestId).cancel();
		},
		[](void *context, std::int32_t days) {
			const auto self = static_cast<Authorizations*>(context);
			self->_ttlRequestId = self->_api.request(
				MTPaccount_SetAuthorizationTTL(MTP_int(days))
			).done([=] {
				self->_ttlRequestId = 0;
			}).fail([=] {
				self->_ttlRequestId = 0;
			}).send();
		},
		[](void *context, std::int32_t days) {
			static_cast<Authorizations*>(context)->_ttlDays = days;
		});
}

rpl::producer<int> Authorizations::ttlDays() const {
	return _ttlDays.value() | rpl::filter(rpl::mappers::_1 != 0);
}

void Authorizations::toggleCallsDisabled(uint64 hash, bool disabled) {
	if (const auto sent = _toggleCallsDisabledRequests.take(hash)) {
		_api.request(*sent).cancel();
	}
	using Flag = MTPaccount_ChangeAuthorizationSettings::Flag;
	const auto id = _api.request(MTPaccount_ChangeAuthorizationSettings(
		MTP_flags(Flag::f_call_requests_disabled),
		MTP_long(hash),
		MTPBool(), // encrypted_requests_disabled
		MTP_bool(disabled)
	)).done([=] {
		_toggleCallsDisabledRequests.remove(hash);
	}).fail([=] {
		_toggleCallsDisabledRequests.remove(hash);
	}).send();
	_toggleCallsDisabledRequests.emplace(hash, id);
	if (!hash) {
		_callsDisabledHere = disabled;
	}
}

bool Authorizations::callsDisabledHere() const {
	return _callsDisabledHere.current();
}

rpl::producer<bool> Authorizations::callsDisabledHereValue() const {
	return _callsDisabledHere.value();
}

QString Authorizations::ActiveDateString(TimeId active) {
	const auto now = QDateTime::currentDateTime();
	const auto lastTime = base::unixtime::parse(active);
	const auto nowDate = now.date();
	const auto lastDate = lastTime.date();
	return (lastDate == nowDate)
		? QLocale().toString(lastTime.time(), QLocale::ShortFormat)
		: (lastDate.year() == nowDate.year()
			&& lastDate.weekNumber() == nowDate.weekNumber())
		? langDayOfWeek(lastDate)
		: QLocale().toString(lastDate, QLocale::ShortFormat);
}

int Authorizations::total() const {
	return ranges::count_if(
		_list,
		ranges::not_fn(&Entry::incomplete));
}

crl::time Authorizations::lastReceivedTime() {
	return _lastReceived;
}

const std::vector<Data::UnreviewedAuth> &Authorizations::unreviewed() {
	removeExpiredUnreviewed();
	return _unreviewed;
}

void Authorizations::removeExpiredUnreviewed() {
	const auto now = base::unixtime::now();
	const auto period = _autoconfirmPeriod();

	for (auto i = begin(_reviewed); i != end(_reviewed);) {
		if (now - i->second >= period) {
			i = _reviewed.erase(i);
		} else {
			++i;
		}
	}
	const auto oldSize = _unreviewed.size();
	_unreviewed.erase(
		std::remove_if(_unreviewed.begin(), _unreviewed.end(),
			[=](const auto &auth) {
				return (now - auth.date) >= period;
			}),
		_unreviewed.end());

	if (_unreviewed.size() != oldSize) {
		_saveUnreviewed();
	}
	_unreviewedTimer.cancel();
	if (!_unreviewed.empty()) {
		const auto earliest = ranges::min(
			_unreviewed,
			{},
			&Data::UnreviewedAuth::date);
		_unreviewedTimer.callOnce(std::min(
			(earliest.date + period - now) * crl::time(1000),
			crl::time(std::numeric_limits<int>::max())));
	}
}

void Authorizations::review(
		const std::vector<Data::UnreviewedAuth> &list,
		bool confirm,
		Fn<void(std::vector<Data::UnreviewedAuth>)> done) {
	struct State {
		int remaining = 0;
		std::vector<Data::UnreviewedAuth> success;
		Fn<void(std::vector<Data::UnreviewedAuth>)> done;
	};
	const auto state = std::make_shared<State>();
	state->remaining = int(list.size());
	state->done = std::move(done);
	if (list.empty()) {
		state->done({});
		return;
	}
	for (const auto &auth : list) {
		const auto key = std::pair(auth.hash, auth.botId);
		const auto callback = [=](bool success) {
			if (success) {
				state->success.push_back(auth);
			}
			if (!--state->remaining) {
				state->done(std::move(state->success));
			}
		};
		const auto i = _reviewRequests.find(key);
		if (i != end(_reviewRequests)) {
			const auto same = (i->second.confirm == confirm)
				&& (!auth.botId || auth.date <= i->second.auth.date);
			i->second.callbacks.push_back([=](bool success) {
				callback(success && same);
			});
			continue;
		}
		_reviewRequests.emplace(key, ReviewRequest{
			.confirm = confirm,
			.auth = auth,
			.callbacks = { callback },
		});
		_reviewing = true;
		if (!_reviewTimer.isActive()) {
			_reviewTimer.callOnce(30000);
		}
		reviewOne(auth, confirm);
	}
}

void Authorizations::reviewTimedOut() {
	const auto pending = _reviewRequests;
	for (const auto &[key, request] : pending) {
		const auto i = _reviewRequests.find(key);
		if (i != end(_reviewRequests) && i->second.id == request.id) {
			_api.request(request.id).cancel();
			finishReview(request.auth, false);
		}
	}
	reload();
	_session->data().chatbots().reload();
}

rpl::producer<bool> Authorizations::reviewingValue() const {
	return _reviewing.value();
}

void Authorizations::finishReview(
		Data::UnreviewedAuth auth,
		bool success,
		bool resolved) {
	const auto request = _reviewRequests.take({ auth.hash, auth.botId });
	if (!request) {
		return;
	}
	if (success || resolved) {
		_reviewed[{ auth.hash, auth.botId }] = auth.date;
		const auto matches = [&](const Data::UnreviewedAuth &now) {
			return now.hash == auth.hash
				&& now.botId == auth.botId
				&& (!auth.botId || now.date <= auth.date);
		};
		_unreviewed.erase(
			ranges::remove_if(_unreviewed, matches),
			end(_unreviewed));
		_saveUnreviewed();
		_unreviewedChanges.fire({});
	}
	_reviewing = !_reviewRequests.empty();
	if (_reviewRequests.empty()) {
		_reviewTimer.cancel();
	}
	if (!success && !resolved) {
		reload();
		if (auth.botId) {
			_session->data().chatbots().reload();
		}
	}
	for (const auto &callback : request->callbacks) {
		callback(success);
	}
}

void Authorizations::reviewOne(Data::UnreviewedAuth auth, bool confirm) {
	const auto key = std::pair(auth.hash, auth.botId);
	const auto finish = [=](bool success) { finishReview(auth, success); };
	const auto fail = [=](const MTP::Error &error) {
		const auto gone = !auth.botId && error.type() == u"HASH_INVALID"_q;
		finishReview(auth, false, gone);
	};
	auto id = mtpRequestId();
	if (auth.botId) {
		const auto user = _session->data().userLoaded(auth.botId);
		if (!user || !user->accessHash()) {
			id = _api.request(MTPaccount_GetConnectedBots(
			)).done([=](const MTPaccount_ConnectedBots &result) {
				reviewBotLoaded(auth, confirm, result);
			}).fail(fail).send();
		} else if (confirm) {
			id = _api.request(MTPaccount_ConfirmBotConnection(
				user->inputUser()
			)).done([=](const MTPBool &result) {
				finish(mtpIsTrue(result));
			}).fail(fail).send();
		} else {
			using Flag = MTPaccount_UpdateConnectedBot::Flag;
			id = _api.request(MTPaccount_UpdateConnectedBot(
				MTP_flags(Flag::f_deleted),
				MTPBusinessBotRights(),
				user->inputUser(),
				Data::ForBotsToMTP({})
			)).done([=](const MTPUpdates &result) {
				_session->api().applyUpdates(result);
				_session->data().chatbots().reload();
				finish(true);
			}).fail(fail).send();
		}
	} else if (confirm) {
		using Flag = MTPaccount_ChangeAuthorizationSettings::Flag;
		id = _api.request(MTPaccount_ChangeAuthorizationSettings(
			MTP_flags(Flag::f_confirmed),
			MTP_long(auth.hash),
			MTPBool(), // encrypted_requests_disabled
			MTPBool() // call_requests_disabled
		)).done([=](const MTPBool &result) {
			finish(mtpIsTrue(result));
		}).fail(fail).send();
	} else {
		id = _api.request(MTPaccount_ResetAuthorization(
			MTP_long(auth.hash)
		)).done([=](const MTPBool &result) {
			if (mtpIsTrue(result)) {
				_list.erase(
					ranges::remove(_list, auth.hash, &Entry::hash),
					end(_list));
				_listChanges.fire({});
			}
			finish(mtpIsTrue(result));
		}).fail(fail).send();
	}
	_reviewRequests[key].id = id;
}

void Authorizations::reviewBotLoaded(
		Data::UnreviewedAuth auth,
		bool confirm,
		const MTPaccount_ConnectedBots &result) {
	_session->data().processUsers(result.data().vusers());
	refreshBotNames();
	const auto found = ranges::any_of(
		result.data().vconnected_bots().v,
		[=](const auto &bot) {
			return bot.data().vbot_id().v == auth.botId;
		});
	const auto loaded = _session->data().userLoaded(auth.botId);
	if (!found) {
		finishReview(auth, false, true);
	} else if (!loaded || !loaded->accessHash()) {
		finishReview(auth, false);
	} else {
		reviewOne(auth, confirm);
	}
}

void Authorizations::reconcileAuthorizations(
		const MTPaccount_Authorizations &result,
		const std::vector<Data::UnreviewedAuth> &snapshot) {
	auto pending = std::vector<std::uint64_t>();
	for (const auto &entry : result.data().vauthorizations().v) {
		if (entry.data().is_unconfirmed()) {
			pending.push_back(entry.data().vhash().v);
		}
	}
	Reconcile(_unreviewed, snapshot, pending, false);
	_saveUnreviewed();
	removeExpiredUnreviewed();
	_unreviewedChanges.fire({});
}

void Authorizations::reconcileBots(
		const MTPaccount_ConnectedBots &result,
		const std::vector<Data::UnreviewedAuth> &snapshot) {
	auto connected = std::vector<std::uint64_t>();
	for (const auto &bot : result.data().vconnected_bots().v) {
		connected.push_back(bot.data().vbot_id().v);
	}
	Reconcile(_unreviewed, snapshot, connected, true);
	_saveUnreviewed();
	refreshBotNames();
	_unreviewedChanges.fire({});
}

void Authorizations::refreshBotNames() {
	auto changed = false;
	for (auto &auth : _unreviewed) {
		if (!auth.botId) {
			continue;
		}
		if (const auto user = _session->data().userLoaded(auth.botId)) {
			const auto name = user->username().isEmpty()
				? user->name()
				: '@' + user->username();
			if (!name.isEmpty() && auth.botName != name) {
				auth.botName = name;
				changed = true;
			}
		}
	}
	if (changed) {
		_saveUnreviewed();
		_unreviewedChanges.fire({});
	}
}

rpl::producer<> Authorizations::unreviewedChanges() const {
	return _unreviewedChanges.events();
}

void Authorizations::apply(const MTPUpdate &update) {
	removeExpiredUnreviewed();
	auto unreviewed = update.match([&](
			const MTPDupdateNewAuthorization &data) {
		return Data::UnreviewedAuth{
			.hash = data.vhash().v,
			.unconfirmed = data.is_unconfirmed(),
			.date = data.vdate().value_or_empty(),
			.device = qs(data.vdevice().value_or_empty()),
			.location = qs(data.vlocation().value_or_empty()),
		};
	}, [&](const MTPDupdateNewBotConnection &data) {
		const auto user = _session->data().user(data.vbot_id().v);
		const auto username = user->username();
		_session->data().chatbots().reload();
		return Data::UnreviewedAuth{
			.unconfirmed = !data.is_confirmed(),
			.date = data.vdate().value_or_empty(),
			.device = qs(data.vdevice().value_or_empty()),
			.location = qs(data.vlocation().value_or_empty()),
			.botId = data.vbot_id().v,
			.botAccessHash = user->accessHash(),
			.botName = username.isEmpty() ? user->name() : '@' + username,
		};
	}, [](auto&&) -> Data::UnreviewedAuth {
		Unexpected("Update in Authorizations::apply.");
	});
	const auto current = _unreviewed
		| ranges::views::transform(UpdateKey)
		| ranges::to<std::vector<Bridge::UpdateKey>>;
	const auto key = std::pair(unreviewed.hash, unreviewed.botId);
	const auto reviewed = _reviewed.find(key);
	const auto reviewedDate = (unreviewed.unconfirmed
		&& reviewed != end(_reviewed))
		? std::optional<std::int32_t>(reviewed->second)
		: std::nullopt;
	const auto change = Bridge::td_authorization_apply(
		current.data(),
		current.size(),
		UpdateKey(unreviewed),
		reviewedDate ? &*reviewedDate : nullptr);
	switch (change.action) {
	case Bridge::Action::Ignore: return;
	case Bridge::Action::Keep: break;
	case Bridge::Action::Append:
		_unreviewed.push_back(std::move(unreviewed));
		break;
	case Bridge::Action::Erase:
		_reviewed[key] = _unreviewed[change.index].date;
		_unreviewed.erase(begin(_unreviewed) + change.index);
		break;
	case Bridge::Action::Replace:
		_unreviewed[change.index] = std::move(unreviewed);
		break;
	}
	_saveUnreviewed();
	removeExpiredUnreviewed();
	_unreviewedChanges.fire({});
}

} // namespace Api
