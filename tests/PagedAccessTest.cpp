#include "PagedAccessTest.h"
#include <cstring>
#include "MemStream.h"
#include "offsetof_def.h"
#include "Jitter_CodeGen_Wasm.h"

#define BASE_ADDRESS (0x220)
#define UNALIGNED_OFFSET (3)

typedef CPagedAccessTest::PAGED_CONTEXT PAGED_CONTEXT;

template <typename Type>
static uint32 LoadSmall(PAGED_CONTEXT* context, uint32 address)
{
	Type result = 0;
	memcpy(&result, context->unmappedMemory + address, sizeof(Type));
	context->callCount++;
	return result;
}

template <typename Type>
static void StoreSmall(PAGED_CONTEXT* context, uint32 value, uint32 address)
{
	memcpy(context->unmappedMemory + address, &value, sizeof(Type));
	context->callCount++;
}

static uint64 Load64(PAGED_CONTEXT* context, uint32 address)
{
	uint64 result = 0;
	memcpy(&result, context->unmappedMemory + address, sizeof(result));
	context->callCount++;
	return result;
}

static void Store64(PAGED_CONTEXT* context, uint64 value, uint32 address)
{
	memcpy(context->unmappedMemory + address, &value, sizeof(value));
	context->callCount++;
}

static uint128 Load128(PAGED_CONTEXT* context, uint32 address)
{
	uint128 result = {};
	memcpy(&result, context->unmappedMemory + address, sizeof(result));
	context->callCount++;
	return result;
}

static void Store128(PAGED_CONTEXT* context, const uint128& value, uint32 address)
{
	memcpy(context->unmappedMemory + address, &value, sizeof(value));
	context->callCount++;
}

template <typename FunctionType>
static Jitter::PAGED_ACCESS MakeAccess(uint32 size, FunctionType function)
{
	Jitter::PAGED_ACCESS access;
	access.lookupOffset = offsetof(PAGED_CONTEXT, lookup);
	access.pageSize = CPagedAccessTest::TEST_PAGE_SIZE;
	access.accessSize = size;
	access.function = reinterpret_cast<uintptr_t>(function);
	access.scratchOffset = offsetof(PAGED_CONTEXT, scratch);
	return access;
}

static const auto g_load8 = MakeAccess(1, &LoadSmall<uint8>);
static const auto g_load16 = MakeAccess(2, &LoadSmall<uint16>);
static const auto g_load32 = MakeAccess(4, &LoadSmall<uint32>);
static const auto g_load64 = MakeAccess(8, &Load64);
static const auto g_load128 = MakeAccess(16, &Load128);
static const auto g_store8 = MakeAccess(1, &StoreSmall<uint8>);
static const auto g_store16 = MakeAccess(2, &StoreSmall<uint16>);
static const auto g_store32 = MakeAccess(4, &StoreSmall<uint32>);
static const auto g_store64 = MakeAccess(8, &Store64);
static const auto g_store128 = MakeAccess(16, &Store128);

CPagedAccessTest::CPagedAccessTest(bool mapped, bool constantAddress)
    : m_mapped(mapped)
    , m_constantAddress(constantAddress)
{
}

void CPagedAccessTest::PrepareExternalFunctions()
{
	for(const auto& access : {g_load8, g_load16, g_load32})
	{
		Jitter::CWasmFunctionRegistry::RegisterFunction(access.function, "iii");
	}
	for(const auto& access : {g_load128, g_store8, g_store16, g_store32, g_store128})
	{
		Jitter::CWasmFunctionRegistry::RegisterFunction(access.function, "viii");
	}
	Jitter::CWasmFunctionRegistry::RegisterFunction(g_load64.function, "jii");
	Jitter::CWasmFunctionRegistry::RegisterFunction(g_store64.function, "viji");
}

void CPagedAccessTest::Compile(Jitter::CJitter& jitter)
{
	if(!jitter.GetCodeGen()->SupportsPagedAccess())
	{
		printf("Warning: Skipping PagedAccessTest because paged accesses are not supported.\n");
		return;
	}

	Framework::CMemStream codeStream;
	jitter.SetStream(&codeStream);

	const auto pushAddress =
	    [&](uint32 offset) {
		    if(m_constantAddress)
		    {
			    jitter.PushCst(BASE_ADDRESS + offset);
		    }
		    else
		    {
			    jitter.PushRel(offsetof(PAGED_CONTEXT, address));
			    jitter.PushCst(offset);
			    jitter.Add();
		    }
	    };

	uint32 unalignedOffset = m_mapped ? UNALIGNED_OFFSET : 0;

	jitter.Begin();
	{
		pushAddress(0x00);
		jitter.PushRel(offsetof(PAGED_CONTEXT, value32));
		jitter.StorePaged(&g_store8);

		pushAddress(0x10);
		jitter.PushRel(offsetof(PAGED_CONTEXT, value32));
		jitter.StorePaged(&g_store16);

		pushAddress(0x20 + unalignedOffset);
		jitter.PushRel(offsetof(PAGED_CONTEXT, value32));
		jitter.StorePaged(&g_store32);

		pushAddress(0x30 + unalignedOffset);
		jitter.PushRel64(offsetof(PAGED_CONTEXT, value64));
		jitter.StorePaged(&g_store64);

		pushAddress(0x40 + unalignedOffset);
		jitter.MD_PushRel(offsetof(PAGED_CONTEXT, value128));
		jitter.StorePaged(&g_store128);

		pushAddress(0x00);
		jitter.LoadPaged(&g_load8);
		jitter.PullRel(offsetof(PAGED_CONTEXT, result8));

		pushAddress(0x10);
		jitter.LoadPaged(&g_load16);
		jitter.PullRel(offsetof(PAGED_CONTEXT, result16));

		pushAddress(0x20 + unalignedOffset);
		jitter.LoadPaged(&g_load32);
		jitter.PullTop();

		pushAddress(0x20 + unalignedOffset);
		jitter.LoadPaged(&g_load32);
		jitter.PullRel(offsetof(PAGED_CONTEXT, result32));

		pushAddress(0x30 + unalignedOffset);
		jitter.LoadPaged(&g_load64);
		jitter.PullRel64(offsetof(PAGED_CONTEXT, result64));

		pushAddress(0x40 + unalignedOffset);
		jitter.LoadPaged(&g_load128);
		jitter.MD_PullRel(offsetof(PAGED_CONTEXT, result128));
	}
	jitter.End();

	m_function = CMemoryFunction(codeStream.GetBuffer(), codeStream.GetSize());
}

void CPagedAccessTest::Run()
{
	if(m_function.IsEmpty()) return;

	ALIGN16 uint8 memory[TEST_PAGE_SIZE * TEST_PAGE_COUNT];
	memset(memory, 0xCC, sizeof(memory));

	void* lookup[TEST_PAGE_COUNT] = {};
	if(m_mapped)
	{
		lookup[BASE_ADDRESS / TEST_PAGE_SIZE] = memory + (BASE_ADDRESS & ~(TEST_PAGE_SIZE - 1));
	}

	PAGED_CONTEXT context = {};
	context.lookup = lookup;
	context.unmappedMemory = memory;
	context.address = BASE_ADDRESS;
	context.value32 = 0x89ABCDEF;
	context.value64 = 0x0123456789ABCDEFull;
	for(uint32 i = 0; i < 4; i++)
	{
		context.value128.nV[i] = 0x11111111 * (i + 1);
	}

	m_function(&context);

	TEST_VERIFY(context.callCount == (m_mapped ? 0 : 11));
	TEST_VERIFY(context.result8 == 0xEF);
	TEST_VERIFY(context.result16 == 0xCDEF);
	TEST_VERIFY(context.result32 == context.value32);
	TEST_VERIFY(context.result64 == context.value64);
	TEST_VERIFY(!memcmp(&context.result128, &context.value128, sizeof(uint128)));

	const auto target = memory + BASE_ADDRESS;
	TEST_VERIFY(target[0x00] == 0xEF);
	TEST_VERIFY(target[0x01] == 0xCC);
	TEST_VERIFY(target[0x10] == 0xEF);
	TEST_VERIFY(target[0x11] == 0xCD);
	TEST_VERIFY(target[0x12] == 0xCC);
	TEST_VERIFY(!memcmp(target + 0x20, &context.value32, sizeof(uint32)));
	TEST_VERIFY(target[0x24] == 0xCC);
	TEST_VERIFY(!memcmp(target + 0x30, &context.value64, sizeof(uint64)));
	TEST_VERIFY(target[0x38] == 0xCC);
	TEST_VERIFY(!memcmp(target + 0x40, &context.value128, sizeof(uint128)));
	TEST_VERIFY(target[0x50] == 0xCC);
}
