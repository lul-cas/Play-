#include "Ps2VmJs.h"
#include "WasmFunctions.h"
#include "PS2VM_Preferences.h"
#include "AppConfig.h"
#include "ee/EeExecutor.h"

void CPs2VmJs::CreateVM()
{
	printf("Initializing PS2VM...\r\n");

	RegisterWasmFunctions();

	CPS2VM::CreateVM();
}

void CPs2VmJs::SelectEeFrequencyScale(uint32 numerator, uint32 denominator)
{
	m_selectedEeScaleNumerator = numerator;
	m_selectedEeScaleDenominator = denominator;
	SetEeFrequencyScale(numerator, denominator);
}

void CPs2VmJs::SelectVu1Threaded(bool threaded)
{
	m_selectedVu1Threaded = threaded;
}

void CPs2VmJs::SelectMinDrawInterval(uint32 vblankCount)
{
	m_mailBox.SendCall([this, vblankCount]() { m_ee->SetMinDrawInterval(vblankCount); });
}

void CPs2VmJs::CacheBlocks(uint32 codeStart, uint32 codeEnd)
{
	m_mailBox.SendCall([this, codeStart, codeEnd]() {
		auto [dataStart, dataEnd] = m_ee->m_os->GetExecutableRange();
		static_cast<CEeExecutor*>(m_ee->m_EE.m_executor.get())->CacheBlocksInRange(codeStart, codeEnd, dataStart, dataEnd);
		printf("Cached blocks from 0x%08X to 0x%08X.\r\n", codeStart, codeEnd);
	});
}

void CPs2VmJs::ResetForBoot()
{
	m_ee->SetVu1Threaded(m_selectedVu1Threaded);
	Reset();
	SetEeFrequencyScale(m_selectedEeScaleNumerator, m_selectedEeScaleDenominator);
}

void CPs2VmJs::BootElf(std::string path)
{
	m_mailBox.SendCall([this, path]() {
		printf("Loading '%s'...\r\n", path.c_str());
		try
		{
			ResetForBoot();
			m_ee->m_os->BootFromFile(path);
		}
		catch(const std::exception& ex)
		{
			printf("Failed to start: %s.\r\n", ex.what());
			return;
		}
		printf("Starting...\r\n");
		ResumeImpl();
	});
}

void CPs2VmJs::BootDiscImage(std::string path)
{
	m_mailBox.SendCall([this, path]() {
		printf("Loading '%s'...\r\n", path.c_str());
		try
		{
			CAppConfig::GetInstance().SetPreferencePath(PREF_PS2_CDROM0_PATH, path);
			ResetForBoot();
			m_ee->m_os->BootFromCDROM();
		}
		catch(const std::exception& ex)
		{
			printf("Failed to start: %s.\r\n", ex.what());
			return;
		}
		printf("Starting...\r\n");
		ResumeImpl();
	});
}