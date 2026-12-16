#pragma once

#include <array>
#include <atomic>
#include "input/PH_GenericInput.h"

class CPH_GenericInputJs : public CPH_GenericInput
{
public:
	CPH_GenericInputJs();

	void Update(uint8*) override;

	void SetGamepadInput(uint32 button, uint32 value);

	static FactoryFunction GetFactoryFunction();

private:
	std::array<std::atomic<uint32>, PS2::CControllerInfo::MAX_BUTTONS> m_gamepadInputs;
};
