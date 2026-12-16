#include "Js_DiscImageDeviceStream.h"
#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <cassert>
#include <emscripten.h>
#include <unistd.h>

void CJsDiscImageDeviceStream::Seek(int64 position, Framework::STREAM_SEEK_DIRECTION whence)
{
	switch(whence)
	{
	case Framework::STREAM_SEEK_SET:
		m_position = position;
		break;
	case Framework::STREAM_SEEK_CUR:
		m_position += position;
		break;
	case Framework::STREAM_SEEK_END:
	{
		uint32 positionLo = MAIN_THREAD_EM_ASM_INT({return Module.discImageDevice.getFileSize()});
		uint32 positionHi = MAIN_THREAD_EM_ASM_INT({return Module.discImageDevice.getFileSize() / 4294967296});
		m_position = static_cast<uint64>(positionLo) | (static_cast<uint64>(positionHi) << 32);
	}
	break;
	}
}

uint64 CJsDiscImageDeviceStream::Tell()
{
	return m_position;
}

uint64 CJsDiscImageDeviceStream::Read(void* buffer, uint64 size)
{
	auto output = reinterpret_cast<uint8*>(buffer);
	uint64 end = m_position + size;
	while(m_position != end)
	{
		uint64 blockOffset = m_position % BLOCK_SIZE;
		uint64 copySize = std::min<uint64>(end - m_position, BLOCK_SIZE - blockOffset);
		const auto& block = GetBlock(m_position / BLOCK_SIZE);
		memcpy(output, block.data.data() + blockOffset, copySize);
		output += copySize;
		m_position += copySize;
	}
	return size;
}

const CJsDiscImageDeviceStream::BLOCK& CJsDiscImageDeviceStream::GetBlock(uint64 index)
{
	auto& block = m_blocks[index % BLOCK_COUNT];
	if(block.index != index)
	{
		block.data.resize(BLOCK_SIZE);
		ReadDevice(block.data.data(), index * BLOCK_SIZE, BLOCK_SIZE);
		block.index = index;
	}
	return block;
}

void CJsDiscImageDeviceStream::ReadDevice(void* buffer, uint64 position, uint32 size)
{
	uint32 positionLow = static_cast<uint32>(position);
	uint32 positionHigh = static_cast<uint32>(position >> 32);

	MAIN_THREAD_EM_ASM({
		let posLow = $1 >>> 0;
		let posHigh = $2 >>> 0;
		let position = posLow + (posHigh * 4294967296);
		Module.discImageDevice.read($0, position, $3);
	},
	                   buffer, positionLow, positionHigh, size);
	while(!MAIN_THREAD_EM_ASM_INT({return Module.discImageDevice.isDone()}))
	{
		usleep(100);
	}
}

uint64 CJsDiscImageDeviceStream::Write(const void*, uint64)
{
	throw std::runtime_error("Not supported.");
}

bool CJsDiscImageDeviceStream::IsEOF()
{
	throw std::runtime_error("Not supported.");
}

void CJsDiscImageDeviceStream::Flush()
{
}
