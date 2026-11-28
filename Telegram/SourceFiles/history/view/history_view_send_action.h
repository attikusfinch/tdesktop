/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "history/view/send_action_bridge.h"
#include "ui/effects/send_action_animations.h"

class UserData;

namespace Main {
class Session;
} // namespace Main

namespace Data {
class ForumTopic;
} // namespace Data

namespace HistoryView {

class SendActionPainter final {
public:
	explicit SendActionPainter(not_null<History*> history, MsgId rootId = 0);

	void setTopic(Data::ForumTopic *topic);

	bool paint(
		Painter &p,
		int x,
		int y,
		int availableWidth,
		int outerWidth,
		style::color color,
		crl::time now);
	void paintSpeaking(
		QPainter &p,
		int x,
		int y,
		int outerWidth,
		style::color color,
		crl::time now);

	bool updateNeedsAnimating(
		crl::time now,
		bool force = false);
	bool updateNeedsAnimating(
		not_null<UserData*> user,
		const MTPSendMessageAction &action);
	void clear(not_null<UserData*> from);

	[[nodiscard]] QString actionText() const {
		return _sendActionString;
	}

private:
	const not_null<History*> _history;
	const MsgId _rootId = 0;
	const base::weak_ptr<Main::Session> _weak;
	const style::TextStyle &_st;
	Data::ForumTopic *_topic = nullptr;
	SendActionBridge::Activity _activity;
	QString _sendActionString;
	Ui::Text::String _sendActionText;
	Ui::SendActionAnimation _sendActionAnimation;
	Ui::SendActionAnimation _speakingAnimation;

	int _animationLeft = 0;
	int _spacesCount = 0;

};

} // namespace HistoryView
