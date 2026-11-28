#pragma once

namespace HistoryView::BottomInfoBridge {

struct TextPlan {
	int prefix;
	int period;
	int date;
	int suffix;
	int views;
	int replies;
	int showViews;
	int showReplies;
};

struct Metrics {
	int dateWidth;
	int viewsWidth;
	int repliesWidth;
	int height;
	int send;
	int pin;
	int silent;
	int ephemeral;
	int counterSpace;
	int counterIcon;
	int effectSize;
	int effectBetween;
	int effectSkip;
	int image;
	int shortcut;
};

struct Geometry {
	int optimalWidth;
	int optimalHeight;
	int effectWidth;
	int status;
	int date;
	int silent;
	int ephemeral;
	int pin;
	int viewsText;
	int viewsIcon;
	int repliesText;
	int repliesIcon;
	int incoming;
	int effectX;
	int effectY;
	int imageX;
	int imageY;
	int timeX;
	int timeWidth;
	int viewsHitX;
	int viewsHitWidth;
};

struct Size {
	int width;
	int height;
};

extern "C" {
Size tdesktop_bottom_info_resize(
	unsigned short flags, int requested, int optimalWidth, int optimalHeight,
	int effectMaxWidth, bool hasEffect, int effectStep, int fontHeight);
TextPlan tdesktop_bottom_info_text(
	unsigned short flags, long long period, int views, int replies,
	bool hasViews, bool hasReplies);
bool tdesktop_bottom_info_elide(
	bool hasAuthor, int authorWidth, int suffixWidth, int limit);
Geometry tdesktop_bottom_info_geometry(
	unsigned short flags, const Metrics *metrics, bool hasViews,
	bool hasReplies, bool hasEffect, int width, int effectMaxWidth,
	bool wrapped, bool unread);
}

} // namespace HistoryView::BottomInfoBridge
