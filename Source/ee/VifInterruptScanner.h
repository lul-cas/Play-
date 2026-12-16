#pragma once

#include <optional>
#include "Vif.h"

class CVif::CInterruptScanner
{
public:
	struct RESULT
	{
		std::optional<uint32> mark;
		bool hasInterrupt = false;
	};

	void Reset(uint32);
	RESULT Scan(const uint8*, uint32, bool);

private:
	uint32 GetDataWordCount(CODE) const;

	CYCLE m_cycle = make_convertible<CYCLE>(0);
	uint32 m_dataWordCount = 0;
};
