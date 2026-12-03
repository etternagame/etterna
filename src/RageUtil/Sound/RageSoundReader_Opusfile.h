/* RageSoundReader_Opusfile - Read from an Opusfile interface. */

#ifndef RAGE_SOUND_READER_OPUSFILE_H
#define RAGE_SOUND_READER_OPUSFILE_H

#include "RageSoundReader_FileReader.h"

using OggOpusFile = struct OggOpusFile;
class RageFileBasic;

class RageSoundReader_Opusfile : public RageSoundReader_FileReader
{
  public:
	OpenResult Open(RageFileBasic* pFile) override;

	int GetLength() const override;
	int SetPosition(int iFrame) override;
	int Read(float* pBuf, int iFrames) override;
	int GetSampleRate() const override;
	unsigned GetNumChannels() const override { return channels; }
	int GetNextSourceFrame() const override;
	RageSoundReader_Opusfile();
	~RageSoundReader_Opusfile() override;
	RageSoundReader_Opusfile* Copy() const override;

  private:
	OggOpusFile* opusfile;
	bool eof = false;
	bool FillBuf();
	std::string filename;
	int read_offset = 0;
	unsigned channels = 2; // since we're using op_read_float_stereo which down- or up-mixes for us, we can always assume channels is 2
};

#endif
