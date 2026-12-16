#pragma once

#include "TraceWriter.h"

enum class FloatRange
{
	Normal,
	Finite,
	Any,
};

void TraceRandomEeBlocks(CTraceWriter&, uint64 count, uint64 seed, FloatRange);
void TraceRandomVuBlocks(CTraceWriter&, uint64 count, uint64 seed, FloatRange);
