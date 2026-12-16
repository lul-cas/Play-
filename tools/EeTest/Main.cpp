#include <cstdio>
#include <functional>
#include <memory>
#include "DefaultAppConfig.h"
#include "FloatToIntTest.h"
#include "TlbTest.h"
#include "UnalignedAccessTest.h"
#ifdef __EMSCRIPTEN__
#include "ui_js/WasmFunctions.h"
#endif

typedef std::function<std::unique_ptr<CTest>()> TestFactoryFunction;

struct TEST_INFO
{
	const char* name;
	TestFactoryFunction factory;
};

// clang-format off
static const TEST_INFO s_tests[] =
{
	{ "FloatToInt", []() { return std::make_unique<CFloatToIntTest>(); } },
	{ "Tlb", []() { return std::make_unique<CTlbTest>(); } },
	{ "UnalignedAccess", []() { return std::make_unique<CUnalignedAccessTest>(); } },
};
// clang-format on

int main(int argc, const char** argv)
{
#ifdef __EMSCRIPTEN__
	RegisterWasmFunctions();
#endif

	auto virtualMachine = std::unique_ptr<CTestVm>(new CTestVm());
	int failureCount = 0;
	for(const auto& test : s_tests)
	{
		try
		{
			virtualMachine->Reset();
			test.factory()->Execute(*virtualMachine);
			printf("PASS %s\n", test.name);
		}
		catch(const std::exception& exception)
		{
			printf("FAIL %s: %s\n", test.name, exception.what());
			failureCount++;
		}
	}
	return failureCount;
}
