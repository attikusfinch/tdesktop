/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "history/view/history_view_send_action.h"

#include "data/data_forum_topic.h"
#include "data/data_send_action.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "lang/lang_instance.h" // Instance::supportChoosingStickerReplacement
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "ui/effects/animations.h"
#include "ui/text/text_options.h"
#include "ui/painter.h"

#include "styles/style_dialogs.h"

namespace HistoryView {
namespace {

using namespace SendActionBridge;

User UserKey(UserData *user) {
	return reinterpret_cast<User>(user);
}

UserData *UserFromKey(User user) {
	return reinterpret_cast<UserData*>(user);
}

} // namespace

SendActionPainter::SendActionPainter(
	not_null<History*> history,
	MsgId rootId)
: _history(history)
, _rootId(rootId)
, _weak(&_history->session())
, _st(st::dialogsTextStyle)
, _activity(tdesktop_send_action_create())
, _sendActionText(st::dialogsTextWidthMin) {
}

void SendActionPainter::setTopic(Data::ForumTopic *topic) {
	_topic = topic;
}

bool SendActionPainter::updateNeedsAnimating(
		not_null<UserData*> user,
		const MTPSendMessageAction &action) {
	if (action.type() == mtpc_sendMessageCancelAction) {
		clear(user);
		return false;
	}

	const auto now = crl::now();
	const auto record = [&](Type type, int progress = 0) {
		tdesktop_send_action_record(
			_activity.get(),
			UserKey(user.get()),
			now,
			type,
			progress);
	};
	action.match([&](const MTPDsendMessageTypingAction &) {
		record(Type::Typing);
	}, [&](const MTPDsendMessageRecordVideoAction &) {
		record(Type::RecordVideo);
	}, [&](const MTPDsendMessageRecordAudioAction &) {
		record(Type::RecordVoice);
	}, [&](const MTPDsendMessageRecordRoundAction &) {
		record(Type::RecordRound);
	}, [&](const MTPDsendMessageGeoLocationAction &) {
		record(Type::ChooseLocation);
	}, [&](const MTPDsendMessageChooseContactAction &) {
		record(Type::ChooseContact);
	}, [&](const MTPDsendMessageUploadVideoAction &data) {
		record(Type::UploadVideo, data.vprogress().v);
	}, [&](const MTPDsendMessageUploadAudioAction &data) {
		record(Type::UploadVoice, data.vprogress().v);
	}, [&](const MTPDsendMessageUploadRoundAction &data) {
		record(Type::UploadRound, data.vprogress().v);
	}, [&](const MTPDsendMessageUploadPhotoAction &data) {
		record(Type::UploadPhoto, data.vprogress().v);
	}, [&](const MTPDsendMessageUploadDocumentAction &data) {
		record(Type::UploadFile, data.vprogress().v);
	}, [&](const MTPDsendMessageGamePlayAction &) {
		record(Type::PlayGame);
	}, [&](const MTPDspeakingInGroupCallAction &) {
		record(Type::Speaking);
	}, [&](const MTPDsendMessageHistoryImportAction &) {
	}, [&](const MTPDsendMessageChooseStickerAction &) {
		record(Type::ChooseSticker);
	}, [&](const MTPDsendMessageEmojiInteraction &) {
		Unexpected("EmojiInteraction here.");
	}, [&](const MTPDsendMessageEmojiInteractionSeen &) {
		// #TODO interaction
	}, [&](const MTPDsendMessageTextDraftAction &) {
	}, [&](const MTPDsendMessageRichMessageDraftAction &) {
	}, [&](const MTPDsendMessageCancelAction &) {
		Unexpected("CancelAction here.");
	}, [&](const auto &) {
	});
	return updateNeedsAnimating(now, true);
}

bool SendActionPainter::paint(
		Painter &p,
		int x,
		int y,
		int availableWidth,
		int outerWidth,
		style::color color,
		crl::time ms) {
	if (_sendActionAnimation) {
		const auto animationWidth = _sendActionAnimation.width();
		const auto layout = tdesktop_send_action_paint(
			availableWidth,
			_animationLeft,
			animationWidth);
		_sendActionAnimation.paint(
			p,
			color,
			layout.animationLeft + x,
			y + st::normalFont->ascent,
			outerWidth,
			ms);
		p.setPen(color);
		_sendActionText.drawElided(p, x + layout.textOffset, y, layout.textWidth);
		return true;
	}
	return false;
}

void SendActionPainter::paintSpeaking(
		QPainter &p,
		int x,
		int y,
		int outerWidth,
		style::color color,
		crl::time ms) {
	if (_speakingAnimation) {
		_speakingAnimation.paint(
			p,
			color,
			x,
			y,
			outerWidth,
			ms);
	} else {
		Ui::SendActionAnimation::PaintSpeakingIdle(
			p,
			color,
			x,
			y,
			outerWidth);
	}
}

bool SendActionPainter::updateNeedsAnimating(crl::time now, bool force) {
	if (!_weak) {
		return false;
	}
	struct Context {
		SendActionPainter *self;
		QString text;
		int animationLeft = 0;
	} context{ this, QString() };
	const auto update = tdesktop_send_action_update(
		_activity.get(),
		now,
		force,
		&context,
		[](void *opaque) {
			return !!static_cast<Context*>(opaque)->self->_speakingAnimation;
		},
		[](void *opaque, User user, Type type) {
			auto &context = *static_cast<Context*>(opaque);
			const auto self = context.self;
			auto &newTypingString = context.text;
			const auto sendActionString = [](
					Type type,
					const QString &name) -> QString {
				switch (type) {
				case Type::RecordVideo: return name.isEmpty()
					? tr::lng_send_action_record_video({})
					: tr::lng_user_action_record_video({}, lt_user, name);
				case Type::UploadVideo: return name.isEmpty()
					? tr::lng_send_action_upload_video({})
					: tr::lng_user_action_upload_video({}, lt_user, name);
				case Type::RecordVoice: return name.isEmpty()
					? tr::lng_send_action_record_audio({})
					: tr::lng_user_action_record_audio({}, lt_user, name);
				case Type::UploadVoice: return name.isEmpty()
					? tr::lng_send_action_upload_audio({})
					: tr::lng_user_action_upload_audio({}, lt_user, name);
				case Type::RecordRound: return name.isEmpty()
					? tr::lng_send_action_record_round({})
					: tr::lng_user_action_record_round({}, lt_user, name);
				case Type::UploadRound: return name.isEmpty()
					? tr::lng_send_action_upload_round({})
					: tr::lng_user_action_upload_round({}, lt_user, name);
				case Type::UploadPhoto: return name.isEmpty()
					? tr::lng_send_action_upload_photo({})
					: tr::lng_user_action_upload_photo({}, lt_user, name);
				case Type::UploadFile: return name.isEmpty()
					? tr::lng_send_action_upload_file({})
					: tr::lng_user_action_upload_file({}, lt_user, name);
				case Type::ChooseLocation:
				case Type::ChooseContact: return name.isEmpty()
					? tr::lng_typing({})
					: tr::lng_user_typing({}, lt_user, name);
				case Type::ChooseSticker: return name.isEmpty()
					? tr::lng_send_action_choose_sticker({})
					: tr::lng_user_action_choose_sticker({}, lt_user, name);
				default: break;
				};
				return QString();
			};
			const auto isNamed = !self->_history->peer->isUser();
			newTypingString = sendActionString(
				type,
				isNamed ? UserFromKey(user)->firstName : QString());
			if (newTypingString.isEmpty()) {
				return Candidate::Skip;
			}
			self->_sendActionAnimation.start(type);

			// Add an animation to the middle of text.
			const auto &lang = Lang::GetInstance();
			if (lang.supportChoosingStickerReplacement()
					&& (type == Type::ChooseSticker)) {
				const auto index = newTypingString.size()
					- lang.rightIndexChoosingStickerReplacement(
						isNamed);
				context.animationLeft = Ui::Text::String(
					self->_st,
					newTypingString.mid(0, index)).maxWidth();

				if (!self->_spacesCount) {
					// We have to use QFontMetricsF instead of
					// FontData::spacew for more precise calculation.
					const auto mf = QFontMetricsF(self->_st.font->f);
					self->_spacesCount = base::SafeRound(
						self->_sendActionAnimation.widthNoMargins()
							/ mf.horizontalAdvance(' '));
				}
				newTypingString = newTypingString.replace(
					index,
					Lang::kChoosingStickerReplacement.utf8().size(),
					QString().fill(' ', self->_spacesCount).constData(),
					self->_spacesCount);
			}
			return newTypingString.isEmpty()
				? Candidate::EmptyAfterReplacement
				: Candidate::Shown;
		});
	using Status = Update::Status;
	using Speaking = Update::Speaking;
	using Size = Group::Size;
	if (update.status != Status::Keep) {
		auto &text = context.text;
		const auto &group = update.group;
		if (update.status == Status::Typing) {
			if (group.size == Size::Many) {
				text = tr::lng_many_typing(tr::now, lt_count, group.count);
			} else if (group.size == Size::Two) {
				text = tr::lng_users_typing(
					tr::now,
					lt_user,
					UserFromKey(group.first)->firstName,
					lt_second_user,
					UserFromKey(group.last)->firstName);
			} else {
				text = _history->peer->isUser()
					? tr::lng_typing(tr::now)
					: tr::lng_user_typing(
						tr::now,
						lt_user,
						UserFromKey(group.first)->firstName);
			}
			_sendActionAnimation.start(Type::Typing);
		} else if (update.status == Status::Game) {
			if (group.size == Size::Many) {
				text = tr::lng_many_playing_game(tr::now, lt_count, group.count);
			} else if (group.size == Size::Two) {
				text = tr::lng_users_playing_game(
					tr::now,
					lt_user,
					UserFromKey(group.first)->firstName,
					lt_second_user,
					UserFromKey(group.last)->firstName);
			} else {
				text = _history->peer->isUser()
					? tr::lng_playing_game(tr::now)
					: tr::lng_user_playing_game(
						tr::now,
						lt_user,
						UserFromKey(group.first)->firstName);
			}
			_sendActionAnimation.start(Type::PlayGame);
			if (text.isEmpty()) {
				_sendActionAnimation.tryToFinish();
			}
		} else if (update.status == Status::Finish) {
			_sendActionAnimation.tryToFinish();
		}
		if (_sendActionString != text) {
			_sendActionString = text;
			_sendActionText.setText(
				st::dialogsTextStyle,
				_sendActionString,
				Ui::NameTextOptions());
		}
		if (_animationLeft != context.animationLeft) {
			_animationLeft = context.animationLeft;
		}
	}
	if (update.speaking == Speaking::Start) {
		_speakingAnimation.start(Type::Speaking);
	} else if (update.speaking == Speaking::Finish
		|| (update.speaking == Speaking::FinishIfAnimating
			&& _speakingAnimation)) {
		_speakingAnimation.tryToFinish();
	}
	const auto shouldNotify = [](Notify notify) {
		return notify == Notify::Always
			|| (notify == Notify::IfAnimationsEnabled && !anim::Disabled());
	};
	if (shouldNotify(update.actionNotify)) {
		const auto width = _sendActionAnimation.width() + _animationLeft;
		_history->peer->owner().sendActionManager().updateAnimation({
			_topic ? ((Data::Thread*)_topic) : _history,
			{ 0, 0, width, st::normalFont->height },
			update.actionNotify == Notify::Always
		});
	}
	if (shouldNotify(update.speakingNotify)) {
		_history->peer->owner().sendActionManager().updateSpeakingAnimation({
			_history
		});
	}
	return update.actionActive || update.speakingActive;
}

void SendActionPainter::clear(not_null<UserData*> from) {
	const auto updateAtMs = tdesktop_send_action_clear(
		_activity.get(),
		UserKey(from.get()),
		[]() -> Time { return crl::now(); });
	if (updateAtMs) {
		updateNeedsAnimating(updateAtMs, true);
	}
}

} // namespace HistoryView
