#pragma once

#include <array>
#include <vector>
#include "Stream.h"

class CJsDiscImageDeviceStream : public Framework::CStream
{
public:
	virtual ~CJsDiscImageDeviceStream() = default;

	void Seek(int64, Framework::STREAM_SEEK_DIRECTION) override;
	uint64 Tell() override;
	uint64 Read(void*, uint64) override;
	uint64 Write(const void*, uint64) override;
	bool IsEOF() override;
	void Flush() override;

private:
	enum
	{
		BLOCK_SIZE = 0x20000,
		BLOCK_COUNT = 64,
	};

	struct BLOCK
	{
		uint64 index = ~0ULL;
		std::vector<uint8> data;
	};

	const BLOCK& GetBlock(uint64);
	void ReadDevice(void*, uint64, uint32);

	uint64 m_position = 0;
	std::array<BLOCK, BLOCK_COUNT> m_blocks;
};
