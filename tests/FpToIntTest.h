#pragma once

#include "Align16.h"
#include "Test.h"

class CFpToIntTest : public CTest
{
public:
	void Compile(Jitter::CJitter&) override;
	void Run() override;

private:
	struct CONTEXT
	{
		ALIGN16

		uint32 vectorInput[4];
		uint32 vectorOutput[4];
		uint32 scalarInput[4];
		uint32 scalarOutput[4];
	};

	CONTEXT m_context;
	FunctionType m_function;
};
