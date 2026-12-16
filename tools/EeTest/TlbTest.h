#pragma once

#include "Test.h"

class CTlbTest : public CTest
{
public:
	void Execute(CTestVm&) override;

private:
	void TestReadWrite(CTestVm&);
	void TestException(CTestVm&);
};
