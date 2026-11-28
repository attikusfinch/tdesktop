/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "lang/lang_file_parser.h"

#include "lang/lang_file_parser_rust.h"

#include "base/parse_helper.h"
#include "base/debug_log.h"

#include <QtCore/QTextStream>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>

namespace Lang {
namespace {

// A full pack in a script of three-byte letters is over 1 MB.
constexpr auto kLangFileLimit = 4 * 1024 * 1024;

} // namespace

FileParser::FileParser(const QString &file, const std::set<ushort> &request)
: _content(base::parse::stripComments(ReadFile(file, file)))
, _request(request) {
	parse();
}

FileParser::FileParser(const QByteArray &content, Fn<void(QLatin1String key, const QByteArray &value)> callback)
: _content(base::parse::stripComments(content))
, _callback(std::move(callback)) {
	parse();
}

void FileParser::parse() {
	auto error = TdLangFileParserError();
	const auto status = td_lang_file_parser_parse(
		_content.constData(),
		_content.size(),
		this,
		[](void *context, const char *data, std::size_t size) -> std::int32_t {
			const auto &self = *static_cast<FileParser*>(context);
			if (self._callback) {
				return 0;
			}
			const auto index = GetKeyIndex(QLatin1String(data, size));
			return self._request.find(index) != self._request.end()
				? index
				: -1;
		},
		[](void *context,
			const char *data,
			std::size_t size,
			std::int32_t index,
			const char *decoded,
			std::size_t decodedSize) {
			auto &self = *static_cast<FileParser*>(context);
			const auto value = decodedSize
				? QByteArray(decoded, decodedSize)
				: QByteArray();
			if (self._callback) {
				self._callback(QLatin1String(data, size), value);
			} else {
				self._result.insert(ushort(index), QString::fromUtf8(value));
			}
		},
		&error);
	const auto key = QLatin1String(
		_content.constData() + error.keyOffset,
		error.keySize);
	switch (status) {
	case TdLangFileParserOk: break;
	case TdLangFileParserEmpty:
		_errors = u"Got empty lang file content"_q;
		break;
	case TdLangFileParserBeforeKey:
		_errors = u"Expected quote before key name!"_q;
		break;
	case TdLangFileParserAfterKey:
		_errors = u"Expected quote after key name '%1'!"_q.arg(key);
		break;
	case TdLangFileParserEndOfFile:
		_errors = u"Unexpected end of file in key '%1'!"_q.arg(key);
		break;
	case TdLangFileParserEquals:
		_errors = u"'=' expected in key '%1'!"_q.arg(key);
		break;
	case TdLangFileParserBeforeValue:
		_errors = u"Expected string after '=' in key '%1'!"_q.arg(key);
		break;
	case TdLangFileParserEndOfString:
		_errors = u"Unexpected end of string in key '%1'!"_q.arg(key);
		break;
	case TdLangFileParserSemicolon:
		_errors = u"';' expected after \"value\" in key '%1'!"_q.arg(key);
		break;
	}
}

const QString &FileParser::errors() const {
	return _errors;
}

const QString &FileParser::warnings() const {
	return _warnings;
}

QByteArray FileParser::ReadFile(const QString &absolutePath, const QString &relativePath) {
	QFile file(QFileInfo::exists(relativePath) ? relativePath : absolutePath);
	if (!file.open(QIODevice::ReadOnly)) {
		LOG(("Lang Error: Could not open file at '%1' ('%2')")
			.arg(relativePath, absolutePath));
		return QByteArray();
	}
	if (file.size() > kLangFileLimit) {
		LOG(("Lang Error: File is too big: %1").arg(file.size()));
		return QByteArray();
	}

	constexpr auto kCodecMagicSize = 3;
	auto codecMagic = file.read(kCodecMagicSize);
	if (codecMagic.size() < kCodecMagicSize) {
		LOG(("Lang Error: Found bad file at '%1' ('%2')").arg(relativePath, absolutePath));
		return QByteArray();
	}
	file.seek(0);

	QByteArray data;
	auto readUtf16Stream = [relativePath, absolutePath](auto &&stream) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
		stream.setEncoding(QStringConverter::Utf16);
#else // Qt >= 6.0.0
		stream.setCodec("UTF-16");
#endif // Qt < 6.0.0
		auto string = stream.readAll();
		if (stream.status() != QTextStream::Ok) {
			LOG(("Lang Error: Could not read UTF-16 data from '%1' ('%2')").arg(relativePath, absolutePath));
			return QByteArray();
		}
		if (string.isEmpty()) {
			LOG(("Lang Error: Empty UTF-16 content in '%1' ('%2')").arg(relativePath, absolutePath));
			return QByteArray();
		}
		return string.toUtf8();
	};
	if ((codecMagic.at(0) == '\xFF' && codecMagic.at(1) == '\xFE') || (codecMagic.at(0) == '\xFE' && codecMagic.at(1) == '\xFF') || (codecMagic.at(1) == 0)) {
		return readUtf16Stream(QTextStream(&file));
	} else if (codecMagic.at(0) == 0) {
		auto utf16WithBOM = "\xFE\xFF" + file.readAll();
		return readUtf16Stream(QTextStream(utf16WithBOM));
	}
	data = file.readAll();
	if (codecMagic.at(0) == '\xEF' && codecMagic.at(1) == '\xBB' && codecMagic.at(2) == '\xBF') {
		data = data.mid(3); // skip UTF-8 BOM
	}
	if (data.isEmpty()) {
		LOG(("Lang Error: Empty UTF-8 content in '%1' ('%2')").arg(relativePath, absolutePath));
		return QByteArray();
	}
	return data;
}

} // namespace Lang
