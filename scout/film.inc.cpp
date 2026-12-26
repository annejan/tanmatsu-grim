// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Put into engines/grim/movie/smush.cpp by scout/apply-cuts13.py (so part of patches/classic-path.patch).
// ---- scout: films -------------------------------------------------------------------------
// The Remastered edition has its full-screen cutscenes only as 1080p Theora (MoviesHD/*.ogv),
// which the badge cannot decode. tools/films.sh makes from them, on the player's own PC,
// films/<name>.avi: Motion JPEG pictures at 15 a second with IMA ADPCM (or 16-bit PCM) sound.
// This reads such a file from start to end, one chunk after the other. The pictures go to
// grim_port_jpeg(), which on the badge is the P4's hardware JPEG decoder (port/grim_port.c)
// and on the PC a software one in the test harness (scout/hook.cpp).

#include "audio/audiostream.h"
#include "audio/decoders/raw.h"
#include "common/archive.h"
#include "common/list.h"
#include "common/endian.h"
#include "common/util.h"
#include "common/system.h"
#include "graphics/surface.h"

// A picture of w x h pixels in the screen's 16-bit format, valid until the next call; null when
// the JPEG cannot be decoded. Weak: a build without it plays no film.
extern "C" const unsigned short *grim_port_jpeg(const unsigned char *jpg, unsigned size, int *w, int *h) __attribute__((weak));
extern "C" void grim_port_jpeg_close(void) __attribute__((weak));

namespace Grim {

// For GfxTinyGL::prepareMovieFrame(): the frame is at the render's size already (GRIM_DIV=2
// and a 320x240 film), do not halve it.
bool g_scoutFilmSmall = false;

class FilmDecoder : public Video::VideoDecoder {
public:
	FilmDecoder() : _file(nullptr), _video(nullptr), _audio(nullptr), _moviEnd(0), _eof(true) {}
	~FilmDecoder() override { close(); }

	bool loadStream(Common::SeekableReadStream *stream) override;
	void close() override;

protected:
	void readNextPacket() override;

private:
	// How many pictures are read ahead of the one shown, so that their sound is in the queue
	// before the picture: the file holds sound and pictures in order of time.
	enum { kAhead = 4 };

	struct Packet {
		byte *data;
		uint32 size;
	};

	class FilmVideoTrack : public FixedRateVideoTrack {
	public:
		FilmVideoTrack(int w, int h, int frames, const Common::Rational &rate)
			: _w(w), _h(h), _frames(frames), _rate(rate), _cur(-1), _have(false) {}
		~FilmVideoTrack() override {
			if (grim_port_jpeg_close)
				grim_port_jpeg_close();
		}
		uint16 getWidth() const override { return _w; }
		uint16 getHeight() const override { return _h; }
		Graphics::PixelFormat getPixelFormat() const override { return g_system->getScreenFormat(); }
		int getCurFrame() const override { return _cur; }
		int getFrameCount() const override { return _frames; }
		const Graphics::Surface *decodeNextFrame() override { return _have ? &_surface : nullptr; }
		// An empty chunk repeats the picture before it.
		void show(const Packet &p) {
			_cur++;
			if (p.size == 0 || !grim_port_jpeg)
				return;
			int w = 0, h = 0;
			const unsigned short *pix = grim_port_jpeg(p.data, p.size, &w, &h);
			if (!pix || w != _w || h != _h)
				return;
			_surface.init(w, h, w * 2, const_cast<unsigned short *>(pix), g_system->getScreenFormat());
			_have = true;
		}

	protected:
		Common::Rational getFrameRate() const override { return _rate; }

	private:
		int _w, _h, _frames;
		Common::Rational _rate;
		int _cur;
		bool _have;
		Graphics::Surface _surface;
	};

	class FilmAudioTrack : public AudioTrack {
	public:
		FilmAudioTrack(Audio::Mixer::SoundType type, int tag, int rate, int channels, int blockAlign)
			: AudioTrack(type), _tag(tag), _rate(rate), _channels(channels), _blockAlign(blockAlign) {
			_queue = Audio::makeQueuingAudioStream(rate, channels == 2);
		}
		~FilmAudioTrack() override { delete _queue; }
		Audio::AudioStream *getAudioStream() const override { return _queue; }
		// Takes the data over.
		void add(byte *data, uint32 size) {
			if (_tag == 0x11) { // IMA ADPCM, mono, in blocks: a first sample and step index, then 4 bits a sample
				static const int16 steps[89] = {
					7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97,
					107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724,
					796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026,
					4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500,
					20350, 22385, 24623, 27086, 29794, 32767 };
				static const int8 moves[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
				uint32 block = _blockAlign > 4 ? _blockAlign : size;
				int16 *out = (int16 *)malloc((size / block + 1) * ((block - 4) * 2 + 1) * 2);
				uint32 n = 0;
				for (uint32 at = 0; out && at + 4 < size; at += block) {
					uint32 end = MIN(at + block, size);
					int value = (int16)READ_LE_UINT16(data + at);
					int index = MIN<int>(data[at + 2], 88);
					out[n++] = value;
					for (uint32 i = at + 4; i < end; i++) {
						for (int half = 0; half < 2; half++) {
							int code = (data[i] >> (half * 4)) & 15;
							int step = steps[index];
							int diff = step >> 3;
							if (code & 4) diff += step;
							if (code & 2) diff += step >> 1;
							if (code & 1) diff += step >> 2;
							value = CLIP(value + ((code & 8) ? -diff : diff), -32768, 32767);
							index = CLIP(index + moves[code & 7], 0, 88);
							out[n++] = value;
						}
					}
				}
				free(data);
				if (out && n)
					_queue->queueBuffer((byte *)out, n * 2, DisposeAfterUse::YES, Audio::FLAG_16BITS | Audio::FLAG_LITTLE_ENDIAN);
				else
					free(out);
			} else { // 16-bit PCM
				byte flags = Audio::FLAG_16BITS | Audio::FLAG_LITTLE_ENDIAN;
				if (_channels == 2)
					flags |= Audio::FLAG_STEREO;
				_queue->queueBuffer(data, size, DisposeAfterUse::YES, flags);
			}
		}
		void finish() { _queue->finish(); }

	private:
		int _tag, _rate, _channels, _blockAlign;
		Audio::QueuingAudioStream *_queue;
	};

	bool readHeaders(uint32 end, int depth);
	void readAhead();

	Common::SeekableReadStream *_file;
	FilmVideoTrack *_video;
	FilmAudioTrack *_audio;
	uint32 _moviEnd;
	bool _eof;
	Common::List<Packet> _ahead;

	// from the headers
	int _w, _h, _frames, _rateNum, _rateDen;
	int _aTag, _aRate, _aChannels, _aBlock;
	uint32 _moviStart;
};

// Walks the chunks up to end. In a list of streams the 'strh' says which kind the 'strf' after it is.
bool FilmDecoder::readHeaders(uint32 end, int depth) {
	uint32 kind = 0;
	while (_file->pos() + 8 <= (int64)end && !_file->eos()) {
		uint32 tag = _file->readUint32BE();
		uint32 size = _file->readUint32LE();
		uint32 next = _file->pos() + size + (size & 1);
		if (tag == MKTAG('L', 'I', 'S', 'T')) {
			uint32 type = _file->readUint32BE();
			if (type == MKTAG('m', 'o', 'v', 'i')) {
				_moviStart = _file->pos();
				_moviEnd = _moviStart + size - 4;
				return true;
			}
			if (depth < 3 && readHeaders(next, depth + 1))
				return true;
		} else if (tag == MKTAG('a', 'v', 'i', 'h') && size >= 40) {
			_file->skip(16);
			_frames = _file->readUint32LE();
			_file->skip(12);
			_w = _file->readUint32LE();
			_h = _file->readUint32LE();
		} else if (tag == MKTAG('s', 't', 'r', 'h') && size >= 28) {
			kind = _file->readUint32BE();
			_file->skip(16);
			uint32 scale = _file->readUint32LE();
			uint32 rate = _file->readUint32LE();
			if (kind == MKTAG('v', 'i', 'd', 's') && scale && rate) {
				_rateNum = rate;
				_rateDen = scale;
			}
		} else if (tag == MKTAG('s', 't', 'r', 'f') && kind == MKTAG('a', 'u', 'd', 's') && size >= 16) {
			_aTag = _file->readUint16LE();
			_aChannels = _file->readUint16LE();
			_aRate = _file->readUint32LE();
			_file->skip(4);
			_aBlock = _file->readUint16LE();
		}
		_file->seek(next);
	}
	return false;
}

bool FilmDecoder::loadStream(Common::SeekableReadStream *stream) {
	close();
	if (!stream)
		return false;
	_file = stream;
	_w = _h = _frames = _rateNum = _aTag = _aRate = _aChannels = _aBlock = 0;
	_rateDen = 1;
	bool ok = _file->readUint32BE() == MKTAG('R', 'I', 'F', 'F');
	uint32 riffSize = _file->readUint32LE();
	ok = ok && _file->readUint32BE() == MKTAG('A', 'V', 'I', ' ');
	ok = ok && readHeaders(8 + riffSize, 0);
	ok = ok && _w > 0 && _h > 0 && _w <= 640 && _h <= 480 && _frames > 0 && _rateNum > 0;
	ok = ok && (_aTag == 0 || (_aRate > 0 && ((_aTag == 1 && (_aChannels == 1 || _aChannels == 2)) || (_aTag == 0x11 && _aChannels == 1))));
	if (!ok) {
		warning("FilmDecoder: not a film this port can play (Motion JPEG up to 640x480, IMA ADPCM mono or 16-bit PCM sound)");
		close();
		return false;
	}
	_video = new FilmVideoTrack(_w, _h, _frames, Common::Rational(_rateNum, _rateDen));
	addTrack(_video);
	if (_aTag) {
		_audio = new FilmAudioTrack(getSoundType(), _aTag, _aRate, _aChannels, _aBlock);
		addTrack(_audio);
	}
	_eof = false;
	g_scoutFilmSmall = (_w <= 320);
	readAhead();
	return true;
}

void FilmDecoder::close() {
	Video::VideoDecoder::close(); // deletes the tracks
	_video = nullptr;
	_audio = nullptr;
	for (Common::List<Packet>::iterator i = _ahead.begin(); i != _ahead.end(); ++i)
		free(i->data);
	_ahead.clear();
	delete _file;
	_file = nullptr;
	_eof = true;
	g_scoutFilmSmall = false;
}

void FilmDecoder::readAhead() {
	while (!_eof && _ahead.size() < kAhead) {
		if (_file->pos() + 8 > (int64)_moviEnd || _file->eos() || _file->err()) {
			_eof = true;
			break;
		}
		uint32 tag = _file->readUint32BE();
		uint32 size = _file->readUint32LE();
		uint32 next = _file->pos() + size + (size & 1);
		uint32 what = tag & 0xffff;
		bool picture = (what == MKTAG16('d', 'c') || what == MKTAG16('d', 'b'));
		bool sound = (what == MKTAG16('w', 'b')) && _audio;
		if ((picture || sound) && size <= 4 * 1024 * 1024 && next <= _moviEnd + 1) {
			byte *data = size ? (byte *)malloc(size) : nullptr;
			if (size && (!data || _file->read(data, size) != size)) {
				free(data);
				_eof = true;
				break;
			}
			if (picture) {
				Packet p = { data, size };
				_ahead.push_back(p);
			} else if (size) {
				_audio->add(data, size);
			}
		}
		_file->seek(next);
	}
	if (_eof && _audio)
		_audio->finish();
}

void FilmDecoder::readNextPacket() {
	if (!_video)
		return;
	readAhead();
	if (_ahead.empty()) { // a file with fewer pictures than its header says: count on, so that it ends
		Packet none = { nullptr, 0 };
		_video->show(none);
		return;
	}
	Packet p = _ahead.front();
	_ahead.pop_front();
	_video->show(p);
	free(p.data);
}

} // end of namespace Grim
// ---- scout: end of films ------------------------------------------------------------------
