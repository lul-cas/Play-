#include "TlbTest.h"
#include "ee/PS2OS.h"

namespace
{
	constexpr uint32 g_tlbr = 0x42000001;
	constexpr uint32 g_tlbwi = 0x42000002;
	constexpr uint32 g_storeA1AtA0 = 0xAC850000;
	constexpr uint32 g_loadOneInV0 = 0x24020001;

	constexpr uint32 g_tlbIndex = 3;
	constexpr uint32 g_pageAddress = 0x40000000;
	constexpr uint32 g_accessAddress = g_pageAddress + 0x10;
}

void CTlbTest::Execute(CTestVm& virtualMachine)
{
	TestReadWrite(virtualMachine);
	TestException(virtualMachine);
}

void CTlbTest::TestReadWrite(CTestVm& virtualMachine)
{
	virtualMachine.Reset();
	auto& state = virtualMachine.m_cpu.m_State;

	state.nCOP0[CCOP_SCU::INDEX] = g_tlbIndex;
	state.nCOP0[CCOP_SCU::ENTRYHI] = g_pageAddress;
	state.nCOP0[CCOP_SCU::ENTRYLO0] = CCOP_SCU::ENTRYLO_GLOBAL;
	virtualMachine.ExecuteCode({g_tlbwi});
	TEST_VERIFY(state.tlbEntries[g_tlbIndex].entryHi == g_pageAddress);
	TEST_VERIFY(state.tlbEntries[g_tlbIndex].entryLo0 == CCOP_SCU::ENTRYLO_GLOBAL);

	state.nCOP0[CCOP_SCU::ENTRYHI] = 0;
	virtualMachine.ExecuteCode({g_tlbr});
	TEST_VERIFY(state.nCOP0[CCOP_SCU::ENTRYHI] == g_pageAddress);
}

void CTlbTest::TestException(CTestVm& virtualMachine)
{
	virtualMachine.Reset();
	virtualMachine.m_cpu.m_pAddrTranslator = &CPS2OS::TranslateAddressTLB;
	virtualMachine.m_cpu.m_TLBExceptionChecker = &CPS2OS::CheckTLBExceptions;
	auto& state = virtualMachine.m_cpu.m_State;

	state.tlbEntries[g_tlbIndex].entryHi = g_pageAddress;
	state.tlbEntries[g_tlbIndex].entryLo0 = CCOP_SCU::ENTRYLO_GLOBAL;
	state.nGPR[CMIPS::A0].nV0 = g_accessAddress;
	virtualMachine.ExecuteCode({g_storeA1AtA0, g_loadOneInV0});
	TEST_VERIFY(state.nCOP0[CCOP_SCU::BADVADDR] == g_accessAddress);
	TEST_VERIFY(state.nCOP0[CCOP_SCU::EPC] == CTestVm::CODE_ADDRESS);
	TEST_VERIFY(state.nGPR[CMIPS::V0].nV0 == 0);
}
