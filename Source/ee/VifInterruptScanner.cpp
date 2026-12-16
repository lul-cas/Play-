#include <algorithm>
#include "VifInterruptScanner.h"

void CVif::CInterruptScanner::Reset(uint32 cycle)
{
	m_cycle <<= cycle;
	m_dataWordCount = 0;
}

CVif::CInterruptScanner::RESULT CVif::CInterruptScanner::Scan(const uint8* packet, uint32 qwc, bool tagIncluded)
{
	RESULT result;
	auto words = reinterpret_cast<const uint32*>(packet);
	uint32 wordCount = qwc * 4;
	uint32 index = tagIncluded ? 2 : 0;
	while(index < wordCount)
	{
		if(m_dataWordCount != 0)
		{
			uint32 skipped = std::min(m_dataWordCount, wordCount - index);
			m_dataWordCount -= skipped;
			index += skipped;
			continue;
		}
		auto code = make_convertible<CODE>(words[index++]);
		if(code.nCMD == CODE_CMD_STCYCL)
		{
			m_cycle <<= code.nIMM;
		}
		if(code.nCMD == CODE_CMD_MARK)
		{
			result.mark = static_cast<uint32>(code.nIMM);
		}
		result.hasInterrupt |= (code.nI != 0);
		m_dataWordCount = GetDataWordCount(code);
	}
	return result;
}

uint32 CVif::CInterruptScanner::GetDataWordCount(CODE code) const
{
	uint32 num = (code.nNUM == 0) ? 256 : code.nNUM;
	if(code.nCMD >= 0x60)
	{
		uint32 valueCount = num;
		if(m_cycle.nWL == 0)
		{
			valueCount = 0;
		}
		else if(m_cycle.nCL < m_cycle.nWL)
		{
			valueCount = (num / m_cycle.nWL) * m_cycle.nCL + std::min<uint32>(num % m_cycle.nWL, m_cycle.nCL);
		}
		uint32 format = code.nCMD & 0x0F;
		uint32 valueSize = (format == 0x0F) ? 2 : ((format >> 2) + 1) * (4 >> (format & 3));
		return (valueCount * valueSize + 3) / 4;
	}
	switch(code.nCMD)
	{
	case CODE_CMD_STMASK:
		return 1;
	case CODE_CMD_STROW:
	case CODE_CMD_STCOL:
		return 4;
	case CODE_CMD_MPG:
		return num * 2;
	case CODE_CMD_DIRECT:
	case CODE_CMD_DIRECTHL:
		return code.nIMM * 4;
	default:
		return 0;
	}
}
