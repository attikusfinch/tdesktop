#pragma once

namespace HistoryView::ReplyPreviewBridge {

struct Size {
	int width;
	int height;
};

struct Line {
	int left;
	int width;
	bool elided;
};

struct Widths {
	int inner;
	int skip;
	int name;
	bool hidden;
	bool measure;
};

struct Paint {
	int skip;
	int previewX;
	int previewY;
	int outerWidth;
	int textX;
	int textY;
	int nameX;
	int nameY;
	int stateY;
	int lines;
	bool drawContent;
};

extern "C" {
bool tdesktop_reply_can_expand(bool expandable, bool expanded);
int tdesktop_reply_preview_skip(
	bool visible, int outline, int left, int size, int right, int padding);
Widths tdesktop_reply_widths(
	int width, int maximum, int left, int right, int skip, int icons,
	int minimumText, bool multiline);
Line tdesktop_reply_line(
	int available, int skip, int line, bool multiline, bool expanded);
bool tdesktop_reply_name_wrap(int measured, int fontHeight);
int tdesktop_reply_first_skip(bool wrapped, int skip);
Size tdesktop_reply_text_size(
	int width, int height, int adjustment, int limit, int minimumHeight,
	bool multiline);
int tdesktop_reply_max_width(
	int name, int text, int skip, int icons);
int tdesktop_reply_state_width(int current, int phrase, bool unavailable);
int tdesktop_reply_height(
	int top, int bottom, int nameHeight, int textHeight, bool wrapped);
Paint tdesktop_reply_paint(
	int x, int y, int width, int left, int paddingTop,
	int previewLeft, int previewTop, int previewSize, int skip,
	int nameHeight, int stateHeight, bool wrapped, bool rtl);
}

} // namespace HistoryView::ReplyPreviewBridge
