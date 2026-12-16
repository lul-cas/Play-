#pragma once

#include "PS2VM.h"

class CPs2VmJs : public CPS2VM
{
public:
	void CreateVM() override;

	void BootElf(std::string);
	void BootDiscImage(std::string);
	void SelectEeFrequencyScale(uint32, uint32);
	void SelectVu1Threaded(bool);
	void SelectMinDrawInterval(uint32);
	void CacheBlocks(uint32, uint32);

private:
	void ResetForBoot();

	uint32 m_selectedEeScaleNumerator = 1;
	uint32 m_selectedEeScaleDenominator = 1;
	bool m_selectedVu1Threaded = true;
};
