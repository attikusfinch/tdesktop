/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "editor/scene/scene_item_weather.h"

#include "base/algorithm.h"
#include "editor/editor_link_pill.h"
#include "editor/editor_weather.h"
#include "editor/editor_weather_rust.h"
#include "ui/emoji_config.h"
#include "ui/painter.h"

#include "styles/style_basic.h"
#include "styles/style_editor.h"

#include <QtWidgets/QGraphicsSceneMouseEvent>

namespace Editor {
namespace {

constexpr auto kDpFontSize = 24.;

[[nodiscard]] QColor WeatherColor(std::uint32_t index) {
	return QColor::fromRgba(
		WeatherRust::tdesktop_editor_weather_color(index));
}

[[nodiscard]] QColor NextWeatherColor(const QColor &color) {
	// Keep QColor equality, including its handling of color specs and precision.
	const auto index = (WeatherColor(0).toRgb() == color)
		? 0
		: (WeatherColor(1).toRgb() == color)
		? 1
		: 2;
	return QColor::fromRgba(
		WeatherRust::tdesktop_editor_weather_next_color(index));
}

} // namespace

QSizeF ItemWeather::PillSize(
		const WeatherData &weather,
		QSize imageSize) {
	const auto density = LinkPill::DensityFor(imageSize.width());
	auto font = st::semiboldFont->f;
	font.setPixelSize(int(base::SafeRound(kDpFontSize * density)));
	const auto emoji = Ui::Emoji::Find(weather.emoji);
	const auto textWidth = QFontMetrics(font).horizontalAdvance(
		Editor::WeatherTemperatureText(weather.celsius));
	const auto size = WeatherRust::tdesktop_editor_weather_size(
		density,
		textWidth,
		emoji != nullptr);
	return QSizeF(size.width, size.height);
}

ItemWeather::ItemWeather(WeatherData weather, ItemBase::Data data)
: ItemBase(data)
, _weather(std::move(weather))
, _imageSize(data.imageSize)
, _density(LinkPill::DensityFor(_imageSize.width()))
, _font(st::semiboldFont->f) {
	if (!_weather.color.isValid()) {
		_weather.color = WeatherColor(0);
	}
	_font.setPixelSize(int(base::SafeRound(kDpFontSize * _density)));
	setAspectRatio(pillSize().height() / pillSize().width());
}

int ItemWeather::type() const {
	return Type;
}

bool ItemWeather::bakes() const {
	return false;
}

const WeatherData &ItemWeather::weather() const {
	return _weather;
}

QColor ItemWeather::foreground() const {
	return WeatherTextColor(_weather.color);
}

QSizeF ItemWeather::pillSize() const {
	return PillSize(_weather, _imageSize);
}

QRectF ItemWeather::visibleRect() const {
	return contentRect();
}

bool ItemWeather::flippable() const {
	return false;
}

void ItemWeather::paint(
		QPainter *p,
		const QStyleOptionGraphicsItem *option,
		QWidget *w) {
	const auto rect = visibleRect();
	const auto size = pillSize();
	const auto emoji = Ui::Emoji::Find(_weather.emoji);
	const auto text = Editor::WeatherTemperatureText(_weather.celsius);
	const auto textWidth = QFontMetrics(_font).horizontalAdvance(text);
	const auto layout = WeatherRust::tdesktop_editor_weather_layout(
		size.width(),
		size.height(),
		rect.x(),
		rect.y(),
		rect.width(),
		rect.height(),
		textWidth,
		emoji != nullptr);

	p->save();
	p->setRenderHint(QPainter::Antialiasing);
	p->setRenderHint(QPainter::SmoothPixmapTransform);
	p->translate(layout.left, layout.top);
	p->scale(layout.scale, layout.scale);
	p->setPen(Qt::NoPen);
	p->setBrush(_weather.color);
	p->drawRoundedRect(
		QRectF(QPointF(), size),
		layout.radius,
		layout.radius);
	if (emoji) {
		const auto base = Ui::Emoji::GetSizeLarge();
		const auto baseLogical = base / float64(style::DevicePixelRatio());
		const auto escale = layout.emojiSize / baseLogical;
		p->save();
		p->translate(layout.emojiLeft, layout.emojiTop);
		p->scale(escale, escale);
		Ui::Emoji::Draw(*p, emoji, base, 0, 0);
		p->restore();
	}
	p->setFont(_font);
	p->setPen(foreground());
	p->drawText(
		QRectF(
			layout.textLeft,
			0,
			layout.textWidth,
			size.height()),
		text,
		QTextOption(Qt::AlignVCenter | Qt::AlignLeft));
	p->restore();
	ItemBase::paint(p, option, w);
}

void ItemWeather::mousePressEvent(QGraphicsSceneMouseEvent *event) {
	_pressedSelected = isSelected() && (event->button() == Qt::LeftButton);
	ItemBase::mousePressEvent(event);
}

void ItemWeather::mouseReleaseEvent(QGraphicsSceneMouseEvent *event) {
	struct Release {
		ItemWeather *item;
		QGraphicsSceneMouseEvent *event;
	};
	auto release = Release{ this, event };
	const auto clicked = WeatherRust::tdesktop_editor_weather_clicked(
		_pressedSelected,
		&release,
		[](void *context, std::uint32_t query) {
			const auto &data = *static_cast<Release*>(context);
			switch (query) {
			case WeatherRust::LeftButton:
				return data.event->button() == Qt::LeftButton;
			case WeatherRust::Handling:
				return data.item->isHandling();
			case WeatherRust::DragThresholdPassed:
				return data.item->dragThresholdPassed(data.event);
			}
			Unexpected("Weather click query.");
		});
	ItemBase::mouseReleaseEvent(event);
	if (clicked) {
		_weather.color = NextWeatherColor(_weather.color);
		update();
	}
}

std::shared_ptr<ItemBase> ItemWeather::duplicate(ItemBase::Data data) const {
	return std::make_shared<ItemWeather>(_weather, std::move(data));
}

} // namespace Editor
