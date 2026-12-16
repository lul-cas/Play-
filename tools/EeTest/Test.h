#pragma once

#include <stdexcept>
#include <string>
#include "TestVm.h"

#define TEST_VERIFY(a)                                                                          \
	if(!(a))                                                                                    \
	{                                                                                           \
		throw std::runtime_error(std::string(__FILE__ ":") + std::to_string(__LINE__) + ": " #a); \
	}

class CTest
{
public:
	virtual ~CTest() = default;
	virtual void Execute(CTestVm&) = 0;
};
