/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/effects/send_action_animations.h"

#include "ui/effects/send_action_animations_rust.h"

#include "api/api_send_progress.h"
#include "base/never_freed_pointer.h"
#include "ui/effects/animation_value.h"
#include "ui/painter.h"

#include "styles/style_dialogs.h"
#include "styles/style_widgets.h"

namespace Ui {
namespace {

constexpr int kTypingDotsCount = 3;
constexpr int kRecordArcsCount = 4;
constexpr int kUploadArrowsCount = 3;
using namespace SendActionAnimationsRust;

QPointF ToPoint(Point point) {
	return QPointF(point.x, point.y);
}

QRectF ToRect(Rect rect) {
	return QRectF(rect.x, rect.y, rect.width, rect.height);
}

double EaseInCirc(double progress) {
	return anim::easeInCirc(1., progress);
}

double EaseOutCirc(double progress) {
	return anim::easeOutCirc(1., progress);
}

double EaseOutQuint(double progress) {
	return anim::easeOutQuint(1., progress);
}

} // namespace

class SendActionAnimation::Impl {
public:
	using Type = Api::SendProgressType;

	Impl(int period) : _period(period), _started(crl::now()) {
	}

	struct MetaData {
		int index = 0;
		std::unique_ptr<Impl>(*creator)();
	};
	virtual const MetaData *metaData() const = 0;
	bool supports(Type type) const;

	virtual int width() const = 0;
	virtual int widthNoMargins() const {
		return width();
	}
	virtual void paint(
		QPainter &p,
		style::color color,
		int x,
		int y,
		int outerWidth,
		crl::time now) = 0;

	virtual void restartedAt(crl::time now) {
	}
	virtual bool finishNow() {
		return true;
	}

	virtual ~Impl() = default;

protected:
	[[nodiscard]] Timing timing(crl::time now) const {
		return { now, _started, _period, anim::Disabled() };
	}

private:
	int _period = 1;
	crl::time _started = 0;

};

namespace {

using ImplementationsMap = QMap<
	Api::SendProgressType,
	const SendActionAnimation::Impl::MetaData*>;
base::NeverFreedPointer<ImplementationsMap> Implementations;

class TypingAnimation : public SendActionAnimation::Impl {
public:
	TypingAnimation() : Impl(st::historySendActionTypingDuration) {
	}

	static const MetaData kMeta;
	static std::unique_ptr<Impl> create() {
		return std::make_unique<TypingAnimation>();
	}
	const MetaData *metaData() const override {
		return &kMeta;
	}

	int width() const override {
		return st::historySendActionTypingPosition.x()
			+ kTypingDotsCount * st::historySendActionTypingDelta;
	}

	void paint(
		QPainter &p,
		style::color color,
		int x,
		int y,
		int outerWidth,
		crl::time now) override;

};

const TypingAnimation::MetaData TypingAnimation::kMeta = {
	0,
	&TypingAnimation::create,
};

void TypingAnimation::paint(
		QPainter &p,
		style::color color,
		int x,
		int y,
		int outerWidth,
		crl::time now) {
	PainterHighQualityEnabler hq(p);
	p.setPen(Qt::NoPen);
	p.setBrush(color);
	const auto time = timing(now);
	const auto position = st::historySendActionTypingPosition;
	const auto frame = tdesktop_send_action_animations_typing(
		time,
		x,
		y,
		{ float64(position.x()), float64(position.y()) },
		st::historySendActionTypingDelta,
		st::historySendActionTypingDeltaTime,
		st::historySendActionTypingHalfPeriod,
		st::historySendActionTypingSmallNumerator,
		st::historySendActionTypingLargeNumerator,
		st::historySendActionTypingDenominator,
		&EaseOutCirc);
	for (const auto &dot : frame.dots) {
		p.drawEllipse(ToPoint(dot.center), dot.radius, dot.radius);
	}
}

class RecordAnimation : public SendActionAnimation::Impl {
public:
	RecordAnimation() : Impl(st::historySendActionRecordDuration) {
	}

	static const MetaData kMeta;
	static std::unique_ptr<Impl> create() {
		return std::make_unique<RecordAnimation>();
	}
	const MetaData *metaData() const override {
		return &kMeta;
	}

	int width() const override {
		return st::historySendActionRecordPosition.x()
			+ (kRecordArcsCount + 1) * st::historySendActionRecordDelta;
	}

	void paint(
		QPainter &p,
		style::color color,
		int x,
		int y,
		int outerWidth,
		crl::time now) override;

};

const RecordAnimation::MetaData RecordAnimation::kMeta = {
	0,
	&RecordAnimation::create,
};

void RecordAnimation::paint(
		QPainter &p,
		style::color color,
		int x,
		int y,
		int outerWidth,
		crl::time now) {
	PainterHighQualityEnabler hq(p);
	const auto time = timing(now);
	auto pen = color->p;
	pen.setWidth(st::historySendActionRecordStrokeNumerator
		/ st::historySendActionRecordDenominator);
	pen.setJoinStyle(Qt::RoundJoin);
	pen.setCapStyle(Qt::RoundCap);
	p.setPen(pen);
	p.setBrush(Qt::NoBrush);
	const auto position = st::historySendActionRecordPosition;
	const auto frame = tdesktop_send_action_animations_record(
		time,
		x,
		y,
		position.x(),
		position.y(),
		st::historySendActionRecordDelta);
	constexpr auto kAngleStart = -arc::kFullLength / 24;
	constexpr auto kAngleSpan = arc::kFullLength / 12;
	for (const auto &arc : frame.arcs) {
		p.setOpacity(arc.opacity);
		p.drawArc(ToRect(arc.rect), kAngleStart, kAngleSpan);
	}
	p.setOpacity(1.);
}

class RoundAnimation : public SendActionAnimation::Impl {
public:
	RoundAnimation() : Impl(tdesktop_send_action_animations_round_period()) {
	}

	static const MetaData kMeta;
	static std::unique_ptr<Impl> create() {
		return std::make_unique<RoundAnimation>();
	}
	const MetaData *metaData() const override {
		return &kMeta;
	}

	int width() const override {
		return 2 * st::historySendActionRoundPosition.x()
			+ 2 * st::historySendActionRoundRadius
			+ 2 * st::lineWidth;
	}

	void paint(
		QPainter &p,
		style::color color,
		int x,
		int y,
		int outerWidth,
		crl::time now) override;

};

const RoundAnimation::MetaData RoundAnimation::kMeta = {
	0,
	&RoundAnimation::create,
};

void RoundAnimation::paint(
		QPainter &p,
		style::color color,
		int x,
		int y,
		int outerWidth,
		crl::time now) {
	auto hq = PainterHighQualityEnabler(p);
	p.setPen(Qt::NoPen);
	p.setBrush(color);

	const auto time = timing(now);
	// Round recording samples the setting again for its full-opacity fallback.
	const auto disabled = anim::Disabled();
	const auto position = st::historySendActionRoundPosition;
	const auto frame = tdesktop_send_action_animations_round(
		time,
		disabled,
		x,
		y,
		position.x(),
		position.y(),
		st::historySendActionRoundRadius);
	p.setOpacity(frame.opacity);
	p.drawEllipse(
		ToPoint(frame.dot.center),
		frame.dot.radius,
		frame.dot.radius);

	p.setOpacity(1.);
}

class UploadAnimation : public SendActionAnimation::Impl {
public:
	UploadAnimation() : Impl(st::historySendActionUploadDuration) {
	}

	static const MetaData kMeta;
	static std::unique_ptr<Impl> create() {
		return std::make_unique<UploadAnimation>();
	}
	const MetaData *metaData() const override {
		return &kMeta;
	}

	int width() const override {
		return st::historySendActionUploadPosition.x()
			+ (kUploadArrowsCount + 1) * st::historySendActionUploadDelta;
	}

	void paint(
		QPainter &p,
		style::color color,
		int x,
		int y,
		int outerWidth,
		crl::time now) override;

};

const UploadAnimation::MetaData UploadAnimation::kMeta = {
	0,
	&UploadAnimation::create,
};

void UploadAnimation::paint(
		QPainter &p,
		style::color color,
		int x,
		int y,
		int outerWidth,
		crl::time now) {
	PainterHighQualityEnabler hq(p);
	const auto time = timing(now);
	auto pen = color->p;
	pen.setWidth(st::historySendActionUploadStrokeNumerator
		/ st::historySendActionUploadDenominator);
	pen.setJoinStyle(Qt::RoundJoin);
	pen.setCapStyle(Qt::RoundCap);
	p.setPen(pen);
	p.setBrush(Qt::NoBrush);
	const auto position = st::historySendActionUploadPosition;
	const auto step = st::historySendActionUploadDelta;
	const auto frame = tdesktop_send_action_animations_upload(
		time,
		x,
		y,
		{ float64(position.x()), float64(position.y()) },
		step,
		st::historySendActionUploadSizeNumerator,
		st::historySendActionUploadDenominator);
	auto path = QPainterPath();
	path.moveTo(0., -frame.size);
	path.lineTo(frame.size, 0.);
	path.lineTo(0., frame.size);
	p.translate(ToPoint(frame.position));
	for (const auto opacity : frame.opacity) {
		p.setOpacity(opacity);
		p.drawPath(path);
		p.translate(step, 0);
	}
	p.setOpacity(1.);
	p.translate(ToPoint(frame.restore));
}

class SpeakingAnimation : public SendActionAnimation::Impl {
public:
	SpeakingAnimation();

	static const MetaData kMeta;
	static std::unique_ptr<Impl> create() {
		return std::make_unique<SpeakingAnimation>();
	}
	const MetaData *metaData() const override {
		return &kMeta;
	}

	int width() const override {
		const auto &numerator = st::dialogsSpeakingStrokeNumerator;
		const auto &denominator = st::dialogsSpeakingDenominator;
		return 4 * (numerator / denominator);
	}

	void restartedAt(crl::time now) override;
	bool finishNow() override;

	static void PaintIdle(
		QPainter &p,
		style::color color,
		int x,
		int y,
		int outerWidth);

	void paint(
		QPainter &p,
		style::color color,
		int x,
		int y,
		int outerWidth,
		crl::time now) override;

private:
	static void PaintFrame(
		QPainter &p,
		style::color color,
		int x,
		int y,
		Timing time,
		SpeakingFade fade,
		bool idle);

	SpeakingFade _fade;

};

const SpeakingAnimation::MetaData SpeakingAnimation::kMeta = {
	0,
	&SpeakingAnimation::create };

SpeakingAnimation::SpeakingAnimation()
: Impl(tdesktop_send_action_animations_speaking_period())
, _fade{ crl::now(), 0 } {
}

void SpeakingAnimation::restartedAt(crl::time now) {
	_fade = tdesktop_send_action_animations_speaking_restart(_fade, now);
}

bool SpeakingAnimation::finishNow() {
	const auto now = crl::now();
	const auto result = tdesktop_send_action_animations_speaking_finish(
		_fade,
		now);
	_fade.finishStarted = result.finishStarted;
	return result.finished;
}

void SpeakingAnimation::PaintIdle(
		QPainter &p,
		style::color color,
		int x,
		int y,
		int outerWidth) {
	PaintFrame(p, color, x, y, {}, {}, true);
}

void SpeakingAnimation::paint(
		QPainter &p,
		style::color color,
		int x,
		int y,
		int outerWidth,
		crl::time now) {
	PaintFrame(p, color, x, y, timing(now), _fade, false);
}

void SpeakingAnimation::PaintFrame(
		QPainter &p,
		style::color color,
		int x,
		int y,
		Timing time,
		SpeakingFade fade,
		bool idle) {
	PainterHighQualityEnabler hq(p);
	const auto frame = tdesktop_send_action_animations_speaking(
		time,
		fade,
		idle,
		x,
		y,
		st::dialogsCallBadgeSize,
		st::dialogsSpeakingStrokeNumerator,
		st::dialogsSpeakingDenominator);
	p.setPen(Qt::NoPen);
	p.setBrush(color);
	for (const auto &bar : frame.bars) {
		p.drawRoundedRect(ToRect(bar), frame.radius, frame.radius);
	}
}

class ChooseStickerAnimation : public SendActionAnimation::Impl {
public:
	ChooseStickerAnimation()
	: Impl(st::historySendActionChooseStickerDuration)
	, _eye{
		.outWidth = float64(st::historySendActionChooseStickerEyeWidth),
		.outHeight = float64(st::historySendActionChooseStickerEyeHeight),
		.step = float64(st::historySendActionChooseStickerEyeStep),
		.inLeftOffset = style::ConvertScale(1.5),
		.inRightOffset = -style::ConvertScale(2.5)
			+ st::historySendActionChooseStickerEyeWidth,
		.outXOffset = style::ConvertScale(1.5),
		.inSize = 0.,
	}
	, _outStrokeWidth(style::ConvertScale(0.8 * 1.3))
	, _inStrokeWidth(style::ConvertScale(1.2 * 1.3)) {
		_eye.inSize = style::ConvertScale(2.);
	}

	static const MetaData kMeta;
	static std::unique_ptr<Impl> create() {
		return std::make_unique<ChooseStickerAnimation>();
	}
	const MetaData *metaData() const override {
		return &kMeta;
	}

	int width() const override {
		return widthNoMargins() + _eye.step * 2;
	}

	int widthNoMargins() const override {
		return st::historySendActionChooseStickerPosition.x()
			+ 2 * (_eye.outWidth + _eye.step)
			+ _eye.step;
	}

	void paint(
		QPainter &p,
		style::color color,
		int x,
		int y,
		int outerWidth,
		crl::time now) override;

private:
	Eye _eye;
	const float64 _outStrokeWidth;
	const float64 _inStrokeWidth;

};

const ChooseStickerAnimation::MetaData ChooseStickerAnimation::kMeta = {
	0,
	&ChooseStickerAnimation::create,
};

void ChooseStickerAnimation::paint(
		QPainter &p,
		style::color color,
		int x,
		int y,
		int outerWidth,
		crl::time now) {
	PainterHighQualityEnabler hq(p);
	const auto time = timing(now);
	auto pen = color->p;
	pen.setJoinStyle(Qt::RoundJoin);
	pen.setCapStyle(Qt::RoundCap);

	const auto position = st::historySendActionChooseStickerPosition;
	const auto frame = tdesktop_send_action_animations_sticker(
		time,
		position.x() + x,
		position.y() + y,
		_eye,
		&EaseInCirc,
		&EaseOutCirc,
		&EaseOutQuint);
	for (const auto &eye : frame.eyes) {
		pen.setWidthF(_outStrokeWidth);
		p.setPen(pen);
		p.setBrush(Qt::NoBrush);
		p.drawEllipse(ToRect(eye.outline));

		pen.setWidthF(_inStrokeWidth);
		p.setPen(pen);
		p.setBrush(color->b);
		p.drawEllipse(ToRect(eye.pupil));
	}
}

void CreateImplementationsMap() {
	if (Implementations) {
		return;
	}
	using Type = Api::SendProgressType;
	Implementations.createIfNull();
	static constexpr auto kRecordTypes = {
		Type::RecordVideo,
		Type::RecordVoice,
	};
	for (const auto type : kRecordTypes) {
		Implementations->insert(type, &RecordAnimation::kMeta);
	}
	static constexpr auto kUploadTypes = {
		Type::UploadFile,
		Type::UploadPhoto,
		Type::UploadVideo,
		Type::UploadVoice,
	};
	for (const auto type : kUploadTypes) {
		Implementations->insert(type, &UploadAnimation::kMeta);
	}
	static constexpr auto kRoundTypes = {
		Type::RecordRound,
		Type::UploadRound,
	};
	for (const auto type : kRoundTypes) {
		Implementations->insert(type, &RoundAnimation::kMeta);
	}
	Implementations->insert(Type::Speaking, &SpeakingAnimation::kMeta);
	Implementations->insert(
		Type::ChooseSticker,
		&ChooseStickerAnimation::kMeta);
}

} // namespace

SendActionAnimation::SendActionAnimation() = default;

SendActionAnimation::~SendActionAnimation() = default;

bool SendActionAnimation::Impl::supports(Type type) const {
	CreateImplementationsMap();
	return Implementations->value(type, &TypingAnimation::kMeta)
		== metaData();
}

void SendActionAnimation::start(Type type) {
	if (!_impl || !_impl->supports(type)) {
		_impl = CreateByType(type);
	} else {
		_impl->restartedAt(crl::now());
	}
}

void SendActionAnimation::tryToFinish() {
	if (!_impl) {
		return;
	} else if (_impl->finishNow()) {
		_impl.reset();
	}
}

int SendActionAnimation::width() const {
	return _impl ? _impl->width() : 0;
}

int SendActionAnimation::widthNoMargins() const {
	return _impl ? _impl->widthNoMargins() : 0;
}

void SendActionAnimation::paint(
		QPainter &p,
		style::color color,
		int x,
		int y,
		int outerWidth,
		crl::time ms) const {
	if (_impl) {
		_impl->paint(p, color, x, y, outerWidth, ms);
	}
}

void SendActionAnimation::PaintSpeakingIdle(
		QPainter &p,
		style::color color,
		int x,
		int y,
		int outerWidth) {
	SpeakingAnimation::PaintIdle(p, color, x, y, outerWidth);
}

auto SendActionAnimation::CreateByType(Type type) -> std::unique_ptr<Impl> {
	CreateImplementationsMap();
	return Implementations->value(type, &TypingAnimation::kMeta)->creator();
}

} // namespace Ui
