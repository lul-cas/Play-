#include "PH_GenericInputJs.h"

static uint32 GetNeutralValue(PS2::CControllerInfo::BUTTON button)
{
	return PS2::CControllerInfo::IsAxis(button) ? BINDINGTARGET::AXIS_NEUTRAL : 0;
}

CPH_GenericInputJs::CPH_GenericInputJs()
{
	for(uint32 i = 0; i < m_gamepadInputs.size(); i++)
	{
		m_gamepadInputs[i] = GetNeutralValue(static_cast<PS2::CControllerInfo::BUTTON>(i));
	}
}

void CPH_GenericInputJs::Update(uint8* ram)
{
	CPH_GenericInput::Update(ram);
	for(uint32 i = 0; i < m_gamepadInputs.size(); i++)
	{
		auto button = static_cast<PS2::CControllerInfo::BUTTON>(i);
		if(GetBindingManager().GetBindingValue(0, button) != GetNeutralValue(button)) continue;
		uint32 value = m_gamepadInputs[i];
		for(auto* interface : m_interfaces)
		{
			if(PS2::CControllerInfo::IsAxis(button))
			{
				interface->SetAxisState(0, button, value, ram);
			}
			else
			{
				interface->SetButtonState(0, button, value != 0, ram);
			}
		}
	}
}

void CPH_GenericInputJs::SetGamepadInput(uint32 button, uint32 value)
{
	m_gamepadInputs.at(button) = value;
}

CPadHandler::FactoryFunction CPH_GenericInputJs::GetFactoryFunction()
{
	return []() { return new CPH_GenericInputJs(); };
}
