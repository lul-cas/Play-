#include <array>
#include <cstring>
#include "UnalignedAccessTest.h"

namespace
{
	enum OPCODE : uint32
	{
		OPCODE_LDL = 0x1A,
		OPCODE_LDR = 0x1B,
		OPCODE_SDL = 0x2C,
		OPCODE_SDR = 0x2D,
	};

	constexpr uint32 g_windowSize = 32;
	constexpr uint32 g_accessOffset = 8;
	constexpr uint64 g_registerValue = 0xF1E2D3C4B5A69788ULL;
	constexpr uint64 g_upperValue = 0x0123456789ABCDEFULL;

	typedef std::array<uint8, g_windowSize> Window;

	uint32 MakeOpcode(OPCODE opcode, uint32 rt, int16 offset, uint32 rs)
	{
		return (opcode << 26) | (rs << 21) | (rt << 16) | static_cast<uint16>(offset);
	}

	Window MakeWindow()
	{
		Window window;
		for(uint32 i = 0; i < g_windowSize; i++)
		{
			window[i] = static_cast<uint8>(0x80 + i * 3);
		}
		return window;
	}

	void ApplyModel(OPCODE opcode, Window& window, uint32 position, uint64& value)
	{
		std::array<uint8, 8> bytes;
		memcpy(bytes.data(), &value, 8);
		uint32 alignment = position & 7;
		bool isLeft = (opcode == OPCODE_LDL) || (opcode == OPCODE_SDL);
		bool isLoad = (opcode == OPCODE_LDL) || (opcode == OPCODE_LDR);
		uint32 count = isLeft ? (alignment + 1) : (8 - alignment);
		for(uint32 i = 0; i < count; i++)
		{
			auto& memoryByte = isLeft ? window[position - i] : window[position + i];
			auto& registerByte = isLeft ? bytes[7 - i] : bytes[i];
			if(isLoad)
			{
				registerByte = memoryByte;
			}
			else
			{
				memoryByte = registerByte;
			}
		}
		memcpy(&value, bytes.data(), 8);
	}

	void CheckAccess(CTestVm& virtualMachine, OPCODE opcode, uint32 baseAddress, uint32 alignment, int16 offset, uint32 rt, uint32 rs)
	{
		virtualMachine.Reset();

		uint32 position = g_accessOffset + alignment;
		uint32 address = baseAddress + position;
		auto memory = virtualMachine.GetMemory(baseAddress);
		auto window = MakeWindow();
		memcpy(memory, window.data(), g_windowSize);

		auto& registers = virtualMachine.m_cpu.m_State.nGPR;
		registers[rt].nD0 = (rt == 0) ? 0 : g_registerValue;
		registers[rt].nD1 = (rt == 0) ? 0 : g_upperValue;
		registers[rs].nD0 = static_cast<int32>(address - offset);

		uint64 expectedValue = registers[rt].nD0;
		uint64 expectedUpper = registers[rt].nD1;
		ApplyModel(opcode, window, position, expectedValue);
		if(rt == 0) expectedValue = 0;

		virtualMachine.ExecuteCode({MakeOpcode(opcode, rt, offset, rs)});

		TEST_VERIFY(memcmp(memory, window.data(), g_windowSize) == 0);
		TEST_VERIFY(registers[rt].nD0 == expectedValue);
		TEST_VERIFY(registers[rt].nD1 == expectedUpper);
	}
}

void CUnalignedAccessTest::Execute(CTestVm& virtualMachine)
{
	static const uint32 baseAddresses[] = {CTestVm::MAPPED_ADDRESS, CTestVm::UNMAPPED_ADDRESS};
	static const OPCODE opcodes[] = {OPCODE_LDL, OPCODE_LDR, OPCODE_SDL, OPCODE_SDR};
	static const int16 offsets[] = {0, 5, -3, 0x7FFF, -0x8000};
	for(auto baseAddress : baseAddresses)
	{
		for(auto opcode : opcodes)
		{
			for(uint32 alignment = 0; alignment < 8; alignment++)
			{
				for(auto offset : offsets)
				{
					CheckAccess(virtualMachine, opcode, baseAddress, alignment, offset, CMIPS::A0, CMIPS::A1);
					CheckAccess(virtualMachine, opcode, baseAddress, alignment, offset, CMIPS::A1, CMIPS::A1);
					CheckAccess(virtualMachine, opcode, baseAddress, alignment, offset, CMIPS::R0, CMIPS::A1);
				}
			}
		}
	}
}
