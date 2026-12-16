#include <cassert>
#include <cstring>
#include "TestVm.h"

CTestVm::CTestVm()
    : m_cpu(MEMORYMAP_ENDIAN_LSBF, true)
    , m_executor(m_cpu, RAM_SIZE, BLOCK_CATEGORY_PS2_EE)
    , m_ram(reinterpret_cast<uint8*>(framework_aligned_alloc(RAM_SIZE, 0x1000)))
    , m_unmappedRam(reinterpret_cast<uint8*>(framework_aligned_alloc(UNMAPPED_SIZE, 0x1000)))
    , m_copScu(MIPS_REGSIZE_64)
    , m_copFpu(MIPS_REGSIZE_64)
{
	m_cpu.m_pMemoryMap->InsertReadMap(0, RAM_SIZE - 1, m_ram, 0x00);
	m_cpu.m_pMemoryMap->InsertReadMap(UNMAPPED_ADDRESS, UNMAPPED_ADDRESS + UNMAPPED_SIZE - 1, m_unmappedRam, 0x01);

	m_cpu.m_pMemoryMap->InsertWriteMap(0, RAM_SIZE - 1, m_ram, 0x00);
	m_cpu.m_pMemoryMap->InsertWriteMap(UNMAPPED_ADDRESS, UNMAPPED_ADDRESS + UNMAPPED_SIZE - 1, m_unmappedRam, 0x01);

	m_cpu.m_pMemoryMap->InsertInstructionMap(0, RAM_SIZE - 1, m_ram, 0x00);

	m_cpu.MapPages(0, RAM_SIZE, m_ram);

	m_cpu.m_pArch = &m_maEe;
	m_cpu.m_pCOP[0] = &m_copScu;
	m_cpu.m_pCOP[1] = &m_copFpu;
}

CTestVm::~CTestVm()
{
	framework_aligned_free(m_ram);
	framework_aligned_free(m_unmappedRam);
}

void CTestVm::Reset()
{
	m_cpu.Reset();
	m_cpu.m_pAddrTranslator = CMIPS::TranslateAddress64;
	m_cpu.m_TLBExceptionChecker = nullptr;
	m_executor.Reset();
	memset(m_ram, 0, RAM_SIZE);
	memset(m_unmappedRam, 0, UNMAPPED_SIZE);
}

void CTestVm::ExecuteCode(const std::vector<uint32>& code)
{
	static const uint32 syscallOpcode = 0x0000000C;
	auto codeMemory = reinterpret_cast<uint32*>(GetMemory(CODE_ADDRESS));
	memcpy(codeMemory, code.data(), code.size() * sizeof(uint32));
	codeMemory[code.size()] = syscallOpcode;
	m_executor.Reset();

	m_cpu.m_State.nPC = CODE_ADDRESS;
	assert(m_cpu.m_State.nHasException == 0);
	while(!m_cpu.m_State.nHasException)
	{
		m_executor.Execute(100);
	}
	m_cpu.m_State.nHasException = 0;
}

uint8* CTestVm::GetMemory(uint32 address)
{
	return (address >= UNMAPPED_ADDRESS) ? (m_unmappedRam + address - UNMAPPED_ADDRESS) : (m_ram + address);
}
