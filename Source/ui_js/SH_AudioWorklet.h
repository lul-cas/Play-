#pragma once

#include "sound/SoundHandler.h"
#include "Types.h"

class CSH_AudioWorklet : public CSoundHandler
{
public:
	struct STATS
	{
		uint32 underrunCount = 0;
		uint32 droppedFrameCount = 0;
		uint32 bufferedFrames = 0;
	};

	static void Start();
	static FactoryFunction GetFactoryFunction();
	static STATS GetStats();

	void Reset() override;
	void Write(int16*, unsigned int, unsigned int) override;
	bool HasFreeBuffers() override;
	void RecycleBuffers() override;
};
