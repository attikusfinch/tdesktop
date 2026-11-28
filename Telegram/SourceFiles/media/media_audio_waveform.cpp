/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "media/media_audio_waveform.h"
#include "media/media_audio_waveform_ffi.h"

#include "ffmpeg/ffmpeg_bytes_io_wrap.h"
#include "ffmpeg/ffmpeg_utility.h"

namespace Media::Audio {
namespace {

using namespace FFmpeg;

using SamplesCallback = Fn<void(const int16 *samples, int count, int rate)>;

class Decoder final {
public:
	[[nodiscard]] bool open(const QString &path, const QByteArray &bytes);
	[[nodiscard]] bool read(
		const SamplesCallback &callback,
		const std::atomic<bool> *cancel);

private:
	[[nodiscard]] bool convert(
		AVFrame *frame,
		const SamplesCallback &callback);

	ReadBytesWrap _bytesWrap;
	ReadFileWrap _fileWrap;
	FormatPointer _input;
	CodecPointer _decoder;
	SwresamplePointer _swr;
	FramePointer _decoded;
	Packet _packet;
	std::vector<int16> _buffer;
	int _streamIndex = -1;

};

bool Decoder::open(const QString &path, const QByteArray &bytes) {
	if (!bytes.isEmpty()) {
		_bytesWrap = ReadBytesWrap{
			.size = int64(bytes.size()),
			.data = reinterpret_cast<const uchar*>(bytes.constData()),
		};
		_input = MakeFormatPointer(
			&_bytesWrap,
			&ReadBytesWrap::Read,
			nullptr,
			&ReadBytesWrap::Seek);
	} else {
		_fileWrap.file.setFileName(path);
		if (!_fileWrap.file.open(QIODevice::ReadOnly)) {
			return false;
		}
		_input = MakeFormatPointer(
			&_fileWrap,
			&ReadFileWrap::Read,
			nullptr,
			&ReadFileWrap::Seek);
	}
	if (!_input) {
		return false;
	}
	if (AvErrorWrap(avformat_find_stream_info(_input.get(), nullptr))) {
		return false;
	}
	_streamIndex = av_find_best_stream(
		_input.get(),
		AVMEDIA_TYPE_AUDIO,
		-1,
		-1,
		nullptr,
		0);
	if (_streamIndex < 0) {
		return false;
	}
	const auto stream = _input->streams[_streamIndex];
	_decoder = MakeCodecPointer({
		.parameters = stream->codecpar,
		.timeBase = stream->time_base,
	});
	if (!_decoder) {
		return false;
	}
	_decoded = MakeFramePointer();
	return _decoded != nullptr;
}

bool Decoder::convert(AVFrame *frame, const SamplesCallback &callback) {
	auto mono = AVChannelLayout AV_CHANNEL_LAYOUT_MONO;
	_swr = MakeSwresamplePointer(
		&frame->ch_layout,
		AVSampleFormat(frame->format),
		frame->sample_rate,
		&mono,
		AV_SAMPLE_FMT_S16,
		frame->sample_rate,
		&_swr);
	if (!_swr) {
		return false;
	}
	const auto upper = int(swr_get_out_samples(
		_swr.get(),
		frame->nb_samples));
	if (upper <= 0) {
		return true;
	}
	_buffer.resize(upper);
	auto out = reinterpret_cast<uint8_t*>(_buffer.data());
	const auto samples = swr_convert(
		_swr.get(),
		&out,
		upper,
		(const uint8_t**)frame->extended_data,
		frame->nb_samples);
	if (samples < 0) {
		return false;
	} else if (samples > 0) {
		callback(_buffer.data(), samples, frame->sample_rate);
	}
	return true;
}

bool Decoder::read(
		const SamplesCallback &callback,
		const std::atomic<bool> *cancel) {
	auto eof = false;
	while (true) {
		if (cancel && cancel->load()) {
			return false;
		}
		const auto got = AvErrorWrap(avcodec_receive_frame(
			_decoder.get(),
			_decoded.get()));
		if (!got) {
			if (!convert(_decoded.get(), callback)) {
				return false;
			}
			continue;
		} else if (got.code() == AVERROR_EOF) {
			return true;
		} else if (got.code() != AVERROR(EAGAIN)) {
			return false;
		}
		if (eof) {
			const auto sent = AvErrorWrap(avcodec_send_packet(
				_decoder.get(),
				nullptr));
			if (sent && sent.code() != AVERROR_EOF) {
				return false;
			}
			continue;
		}
		av_packet_unref(&_packet.fields());
		const auto read = AvErrorWrap(av_read_frame(
			_input.get(),
			&_packet.fields()));
		if (read.code() == AVERROR_EOF) {
			eof = true;
			continue;
		} else if (read) {
			return false;
		} else if (_packet.fields().stream_index != _streamIndex) {
			continue;
		}
		const auto sent = AvErrorWrap(avcodec_send_packet(
			_decoder.get(),
			&_packet.fields()));
		if (sent && sent.code() != AVERROR_INVALIDDATA) {
			return false;
		}
	}
}

} // namespace

Waveform LoadWaveform(
		const QString &path,
		const QByteArray &bytes,
		int count,
		std::shared_ptr<std::atomic<bool>> cancel) {
	auto result = Waveform();
	if (count <= 0) {
		return result;
	}
	auto decoder = Decoder();
	if (!decoder.open(path, bytes)) {
		return result;
	}
	using namespace WaveformFfi;
	const auto state = std::unique_ptr<LoadedWaveform, decltype(&tg_waveform_load_free)>(
		tg_waveform_load_new(),
		&tg_waveform_load_free);
	const auto read = decoder.read([&](
			const int16 *samples,
			int available,
			int rate) {
		tg_waveform_load_push(state.get(), samples, available, rate);
	}, cancel.get());
	if (cancel && cancel->load()) {
		return result;
	}
	if (tg_waveform_load_prepare(state.get(), read)) {
		result.bars.resize(count);
		result.peak = tg_waveform_load_finish(
			state.get(),
			result.bars.data(),
			result.bars.size());
	}
	return result;
}

} // namespace Media::Audio
