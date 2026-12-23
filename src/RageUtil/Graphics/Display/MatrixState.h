#ifndef DISPLAY_MATRIX_STATE_H
#define DISPLAY_MATRIX_STATE_H

#include "RageUtil/Misc/RageTypes.h"

namespace DisplayAdapter {

struct MatrixState
{
	RageMatrix wvp;
	RageMatrix texture;
	uint32_t TextureIndex;
	uint32_t SamplerIndex;
};

}

#endif
