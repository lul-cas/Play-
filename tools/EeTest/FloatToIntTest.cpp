#include "FloatToIntTest.h"

namespace
{
	constexpr uint32 g_cvtWFromS = 0x46000064;
	constexpr uint32 g_truncWFromS = 0x4600004D;

	struct CONVERSION
	{
		uint32 input;
		uint32 output;
	};

	// clang-format off
	constexpr CONVERSION g_conversions[] =
	{
		{ 0x00000000, 0x00000000 },
		{ 0x80000000, 0x00000000 },
		{ 0x3F800000, 0x00000001 },
		{ 0x7FFFFFFF, 0x7FFFFFFF },
		{ 0xFFFFFFFF, 0x80000000 },
		{ 0x7F800000, 0x7FFFFFFF },
		{ 0xFF800000, 0x80000000 },
		{ 0x00000005, 0x00000000 },
		{ 0x4F000000, 0x7FFFFFFF },
		{ 0xCF000000, 0x80000000 },
		{ 0x4EFFFFFF, 0x7FFFFF80 },
		{ 0xCEFFFFFF, 0x80000080 },
		{ 0x3FC147AE, 0x00000001 },
		{ 0xBFC147AE, 0xFFFFFFFF },
	};
	// clang-format on
}

void CFloatToIntTest::Execute(CTestVm& virtualMachine)
{
	auto& state = virtualMachine.m_cpu.m_State;
	for(uint32 opcode : {g_cvtWFromS, g_truncWFromS})
	{
		virtualMachine.Reset();
		for(const auto& conversion : g_conversions)
		{
			state.nCOP1[0] = conversion.input;
			virtualMachine.ExecuteCode({opcode});
			TEST_VERIFY(state.nCOP1[1] == conversion.output);
		}
	}
}
