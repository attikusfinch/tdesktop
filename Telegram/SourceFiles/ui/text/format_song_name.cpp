/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/text/format_song_name.h"

#include "ui/text/format_values_rust.h"

namespace Ui::Text {

namespace {

FormatSongName::ComposedName ComputeComposedName(
		const QString &filename,
		const QString &songTitle,
		const QString &songPerformer) {
	using namespace FormatValuesRust;
	const auto title = tdesktop_format_song_title(
		!filename.isEmpty(),
		!songTitle.isEmpty(),
		!songPerformer.isEmpty());
	switch (title) {
	case SongTitle::Filename: return { filename, QString() };
	case SongTitle::Metadata:
		return { songTitle, songPerformer.isEmpty() ? QString() : songPerformer };
	case SongTitle::Unknown:
		return {
			u"Unknown Track"_q,
			songPerformer.isEmpty() ? QString() : songPerformer,
		};
	}
	return {};
}

} // namespace

FormatSongName::FormatSongName(
	const QString &filename,
	const QString &songTitle,
	const QString &songPerformer)
: _composedName(ComputeComposedName(filename, songTitle, songPerformer)) {
}

FormatSongName::ComposedName FormatSongName::composedName() const {
	return _composedName;
}

QString FormatSongName::string() const {
	const auto &[title, performer] = _composedName;
	const auto dash = (title.isEmpty() || performer.isEmpty())
		? QString()
		: _noDash
		? QString(' ')
		: QString::fromUtf8(" \xe2\x80\x93 ");
	return performer + dash + title;
}

void FormatSongName::setNoDash(bool noDash) {
	_noDash = noDash;
}

TextWithEntities FormatSongName::textWithEntities(
		bool boldOnlyPerformer) const {
	TextWithEntities result;
	result.text = string();
	if (!boldOnlyPerformer || !_composedName.performer.isEmpty()) {
		result.entities.push_back({
			EntityType::Semibold,
			0,
			_composedName.performer.isEmpty()
				? int(result.text.size())
				: int(_composedName.performer.size()),
		});
	}
	return result;
}

} // namespace Ui::Text
