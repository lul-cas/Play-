#pragma once

#include "Align16.h"
#include "Test.h"
#include "MemoryFunction.h"
#include "uint128.h"

class CPagedAccessTest : public CTest
{
public:
	CPagedAccessTest(bool, bool);

	static void PrepareExternalFunctions();

	void Compile(Jitter::CJitter&) override;
	void Run() override;

	enum
	{
		TEST_PAGE_SIZE = 0x100,
		TEST_PAGE_COUNT = 4,
	};

	struct PAGED_CONTEXT
	{
		ALIGN16

		uint128 value128;
		uint128 result128;
		uint128 scratch;
		uint64 value64;
		uint64 result64;
		void** lookup;
		uint8* unmappedMemory;
		uint32 address;
		uint32 value32;
		uint32 result8;
		uint32 result16;
		uint32 result32;
		uint32 callCount;
	};

private:
	bool m_mapped = false;
	bool m_constantAddress = false;
	CMemoryFunction m_function;
};
