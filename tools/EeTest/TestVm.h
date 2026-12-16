#pragma once

#include <vector>
#include "AlignedAlloc.h"
#include "COP_FPU.h"
#include "COP_SCU.h"
#include "GenericMipsExecutor.h"
#include "MIPS.h"
#include "ee/MA_EE.h"

class CTestVm
{
public:
	enum
	{
		CODE_ADDRESS = 0x00010000,
		MAPPED_ADDRESS = 0x00020000,
		UNMAPPED_ADDRESS = 0x00100000,
		RAM_SIZE = 0x00100000,
		UNMAPPED_SIZE = 0x00010000,
	};

	CTestVm();
	virtual ~CTestVm();

	void Reset();
	void ExecuteCode(const std::vector<uint32>&);
	uint8* GetMemory(uint32);

	void* operator new(size_t allocSize)
	{
		return framework_aligned_alloc(allocSize, 0x10);
	}

	void operator delete(void* ptr)
	{
		return framework_aligned_free(ptr);
	}

	CMIPS m_cpu;

private:
	CGenericMipsExecutor<BlockLookupTwoWay> m_executor;
	uint8* m_ram = nullptr;
	uint8* m_unmappedRam = nullptr;
	CMA_EE m_maEe;
	CCOP_SCU m_copScu;
	CCOP_FPU m_copFpu;
};
