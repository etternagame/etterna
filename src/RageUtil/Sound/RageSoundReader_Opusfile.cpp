#include "Etterna/Globals/global.h"
#include "RageUtil/File/RageFile.h"
#include "Core/Services/Locator.hpp"
#include "RageSoundReader_Opusfile.h"
#include "RageUtil/Utils/RageUtil.h"

#include <cstdarg>
#include <algorithm>
#include <opusfile.h>

static int
OggRageFile_read_func(void* datasource, unsigned char* ptr, int nbytes)
{
	auto* f = reinterpret_cast<RageFileBasic*>(datasource);
    return f->Read(reinterpret_cast<void*>(ptr), static_cast<size_t>(nbytes));
}

static int
OggRageFile_seek_func(void* datasource, opus_int64 offset, int whence)
{
	auto* f = reinterpret_cast<RageFileBasic*>(datasource);
	return (f->Seek(static_cast<int>(offset), whence) < 0) ? -1 : 0;
}

static opus_int64
OggRageFile_tell_func(void* datasource)
{
	auto* f = reinterpret_cast<RageFileBasic*>(datasource);
    return f->Tell();
}

static int
OggRageFile_close_func(void* datasource)
{
	return 0;
}

static std::string
op_ssprintf(int err, const char* fmt, ...)
{
	va_list va;
	va_start(va, fmt);
	auto s = vssprintf(fmt, va);
	va_end(va);

	std::string errstr;
	switch (err) {
		case OP_FALSE:
			errstr = "OP_FALSE";
			break;
		case OP_HOLE:
			errstr = "OP_HOLE";
			break;
		case OP_EREAD:
			errstr = "Read error";
			break;
		case OP_EFAULT:
			errstr = "Internal error";
			break;
		case OP_EIMPL:
			errstr = "Feature not implemented";
			break;
		case OP_EINVAL:
			errstr = "Invalid argument";
			break;
		case OP_ENOTFORMAT:
			errstr = "Not Opus or Vorbis data";
			break;
		case OP_EBADHEADER:
			errstr = "Invalid Opus bitstream header";
			break;
		case OP_EVERSION:
			errstr = "Opus version mismatch";
			break;
		case OP_EBADPACKET:
			errstr = "OP_EBADPACKET";
			break;
		case OP_EBADLINK:
			errstr = "Link corrupted";
			break;
		case OP_ENOSEEK:
			errstr = "Stream is not seekable";
			break;
		default:
			errstr = ssprintf("unknown error %i", err);
			break;
	}

	return s + ssprintf(" (%s)", errstr.c_str());
}

RageSoundReader_FileReader::OpenResult
RageSoundReader_Opusfile::Open(RageFileBasic* pFile)
{
	m_pFile = std::unique_ptr<RageFileBasic>(pFile);

	OpusFileCallbacks callbacks;
	callbacks.read = OggRageFile_read_func;
	callbacks.seek = OggRageFile_seek_func;
	callbacks.tell = OggRageFile_tell_func;
	callbacks.close = OggRageFile_close_func;
	int ret;
    opusfile = op_open_callbacks(pFile, &callbacks, nullptr, 0, &ret);
    
	if (ret != 0) {
		SetError(op_ssprintf(ret, "op_open_callbacks failed"));
		op_free(opusfile);
		opusfile = nullptr;
		switch (ret) {
			case OP_ENOTFORMAT:
				return OPEN_UNKNOWN_FILE_FORMAT;
			default:
				return OPEN_FATAL_ERROR;
		}
	}
	eof = false;
    if (op_seekable(opusfile) == 0) Locator::getLogger()->info("Opus stream is unseekable!!!!  :((((");
    Locator::getLogger()->info("Loaded Opus caqer, pcm_total says {}", op_pcm_total(opusfile, -1));
	read_offset = static_cast<int>(op_pcm_tell(opusfile));

	// channels = op_channel_count(opusfile);
    // we're gonna use op_read_float_stereo so i think this could always be 2
	// channels = 2;

	return OPEN_OK;
}

// this seems to be in millis?
int
RageSoundReader_Opusfile::GetLength() const
{
	auto len = static_cast<int>(op_pcm_total(opusfile, -1));
    Locator::getLogger()->info("somebody called opus getlength, to which op_pcm_total responded with {} samples", len);
	if (len == OP_EINVAL)
		RageException::Throw("RageSoundReader_Opusfile::GetLength: "
							 "op_pcm_total returned OP_EINVAL.");
	return len/48;
}

int
RageSoundReader_Opusfile::SetPosition(int iFrame)
{
	eof = false;

	const auto sample = ogg_int64_t(iFrame);

	auto ret = op_pcm_seek(opusfile, sample);
    Locator::getLogger()->info("Called Opusfile op_pcm_seek with iFrame = {} and got returned ret = {}, and op_pcm_tell says {}", iFrame, ret, op_pcm_tell(opusfile));
	if (ret < 0) {
		/* no EOF equivalent on opus i think? check this later*/
		if (ret == OP_EINVAL) {
			eof = true;
			return 0;
		}
		SetError(op_ssprintf(ret, "ogg: SetPosition failed"));
		return -1;
	}
	read_offset = static_cast<int>(op_pcm_tell(opusfile));

	return 1;
}

int
RageSoundReader_Opusfile::Read(float* buf, int iFrames)
{
	auto frames_read = 0;

	while ((iFrames != 0) && !eof) {
		const int bytes_per_frame = sizeof(float) * channels;

		auto iFramesRead = 0;

		{
			auto curofs = static_cast<int>(op_pcm_tell(opusfile));
			if (curofs < read_offset) {
				/* The timestamps moved backwards.  Ignore it.  This file
				 * probably won't sync correctly. */
				Locator::getLogger()->trace("p ahead {} {} < {}, we're ahead by {}",
                                            (void*)this,
						   curofs,
						   read_offset,
						   read_offset - curofs);
				read_offset = curofs;
			} else if (curofs > read_offset) {
				/* Our offset doesn't match.  We have a hole in the data, or
				 * corruption. If we're reading with accurate syncing, insert
				 * silence to line it up. That way, corruptions in the file
				 * won't casue desyncs. */

				/* In bytes: */
				auto iSilentFrames = curofs - read_offset;
				iSilentFrames =
				  std::min(iSilentFrames, static_cast<int>(iFrames));
				auto silence = iSilentFrames * bytes_per_frame;
				Locator::getLogger()->trace("p {},{}: {} frames of silence needed",
									  curofs, read_offset, silence);

				memset(buf, 0, silence);
				iFramesRead = iSilentFrames;
			}
		}

		if (iFramesRead == 0) {
			int ret = op_read_float_stereo(opusfile, buf, iFrames*2);

            // i think this shouldn't be necessary, but make sure
			// {
				// auto vi = ov_info(vf, -1);
				// ASSERT(vi != NULL);

				// if (static_cast<unsigned>(vi->channels) != channels)
					// RageException::Throw("File \"%s\" changes channel count "
										 // "from %i to %i; not supported.",
										 // filename.c_str(),
										 // channels,
										 // static_cast<int>(vi->channels));
			// }
            
            // there was a large block here relating to channel data reordering which i think we don't need
            
			if (ret == OP_HOLE)
				continue;
			if (ret == OP_EBADLINK) {
				SetError(ssprintf("Read: OP_EBADLINK"));
				return RageSoundReader::RSRERROR;
			}
			if (ret == 0) {
				eof = true;
				continue;
			}
            iFramesRead = ret;
            
		}

		read_offset += iFramesRead;

		buf += iFramesRead * channels;
		frames_read += iFramesRead;
		iFrames -= iFramesRead;
	}

	if (!frames_read)
		return END_OF_FILE;

	return frames_read;
}

int
RageSoundReader_Opusfile::GetSampleRate() const
{
	return 48000;
}

int
RageSoundReader_Opusfile::GetNextSourceFrame() const
{
	ASSERT(opusfile != NULL);

	auto iFrame = static_cast<int>(op_pcm_tell(opusfile));
	return iFrame;
}

RageSoundReader_Opusfile::RageSoundReader_Opusfile()
{
	opusfile = nullptr;
}

RageSoundReader_Opusfile::~RageSoundReader_Opusfile()
{
	op_free(opusfile);
}

RageSoundReader_Opusfile*
RageSoundReader_Opusfile::Copy() const
{
	auto pFile = m_pFile->Copy();
	pFile->Seek(0);
	auto* ret = new RageSoundReader_Opusfile;

	/* If we were able to open the sound in the first place, we expect to
	 * be able to reopen it. */
	if (ret->Open(pFile) != OPEN_OK)
		FAIL_M(ssprintf("Copying sound failed: %s", ret->GetError().c_str()));

	return ret;
}
