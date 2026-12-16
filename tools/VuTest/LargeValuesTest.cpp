#include "LargeValuesTest.h"
#include "VuAssembler.h"

void CLargeValuesTest::Execute(CTestVm& virtualMachine)
{
	virtualMachine.Reset();

	CVuAssembler assembler(reinterpret_cast<uint32*>(virtualMachine.m_microMem));

	const auto writeUpper = [&](uint32 upper) {
		assembler.Write(upper, CVuAssembler::Lower::NOP());
	};

	const auto waitForClip = [&]() {
		for(uint32 i = 0; i < 4; i++)
		{
			writeUpper(CVuAssembler::Upper::NOP());
		}
	};

	constexpr auto maxReg = CVuAssembler::VF1;
	constexpr auto minReg = CVuAssembler::VF2;
	constexpr auto zeroReg = CVuAssembler::VF3;
	constexpr auto mixedReg = CVuAssembler::VF4;
	constexpr auto integerReg = CVuAssembler::VF5;

	writeUpper(CVuAssembler::Upper::CLIP(maxReg, zeroReg));
	writeUpper(CVuAssembler::Upper::CLIP(minReg, zeroReg));
	waitForClip();
	assembler.Write(CVuAssembler::Upper::NOP(), CVuAssembler::Lower::FCGET(CVuAssembler::VI1));

	writeUpper(CVuAssembler::Upper::CLIP(zeroReg, maxReg));
	writeUpper(CVuAssembler::Upper::CLIP(zeroReg, minReg));
	waitForClip();
	assembler.Write(CVuAssembler::Upper::NOP(), CVuAssembler::Lower::FCGET(CVuAssembler::VI2));

	writeUpper(CVuAssembler::Upper::FTOI4(CVuAssembler::DEST_XYZW, integerReg, mixedReg));
	writeUpper(CVuAssembler::Upper::NOP() | CVuAssembler::Upper::E_BIT);
	writeUpper(CVuAssembler::Upper::NOP());

	auto& state = virtualMachine.m_cpu.m_State;
	for(uint32 i = 0; i < 4; i++)
	{
		state.nCOP2[maxReg].nV[i] = Float::_Max;
		state.nCOP2[minReg].nV[i] = Float::_Min;
	}
	state.nCOP2[mixedReg].nV0 = Float::_Max;
	state.nCOP2[mixedReg].nV1 = Float::_Min;
	state.nCOP2[mixedReg].nV2 = 0x4F000000;
	state.nCOP2[mixedReg].nV3 = Float::_Minus8;

	virtualMachine.ExecuteTest(0);

	TEST_VERIFY(state.nCOP2VI[CVuAssembler::VI1] == 0x56A);
	TEST_VERIFY(state.nCOP2VI[CVuAssembler::VI2] == 0);

	TEST_VERIFY(state.nCOP2[integerReg].nV0 == 0x7FFFFFFF);
	TEST_VERIFY(state.nCOP2[integerReg].nV1 == 0x80000000);
	TEST_VERIFY(state.nCOP2[integerReg].nV2 == 0x7FFFFFFF);
	TEST_VERIFY(state.nCOP2[integerReg].nV3 == static_cast<uint32>(-128));
}
