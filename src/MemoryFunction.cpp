#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <algorithm>
#include <cstdint>
#include "AlignedAlloc.h"
#include "MemoryFunction.h"

// clang-format off

#define BLOCK_ALIGN 0x10

#ifdef _WIN32
	#define MEMFUNC_USE_WIN32
#elif defined(__APPLE__)
	#include "TargetConditionals.h"
	#include <libkern/OSCacheControl.h>

	#if TARGET_OS_OSX
		#define MEMFUNC_USE_MMAP
		#define MEMFUNC_MMAP_ADDITIONAL_FLAGS (MAP_JIT)
		#if TARGET_CPU_ARM64
			#define MEMFUNC_MMAP_REQUIRES_JIT_WRITE_PROTECT
		#endif
	#else
		#define MEMFUNC_USE_MACHVM
		#if TARGET_OS_IPHONE
			#define MEMFUNC_MACHVM_STRICT_PROTECTION
		#endif
	#endif
#elif defined(__EMSCRIPTEN__)
	#include <emscripten.h>
	#define MEMFUNC_USE_WASM
#else
	#define MEMFUNC_USE_MMAP
#endif

#if defined(MEMFUNC_USE_WIN32)
#include <windows.h>
#elif defined(MEMFUNC_USE_MACHVM)
#include <mach/mach_init.h>
#include <mach/vm_map.h>
#elif defined(MEMFUNC_USE_MMAP)
#include <sys/mman.h>
#include <pthread.h>
#elif defined(MEMFUNC_USE_WASM)
#include <vector>
#include "Jitter_CodeGen_Wasm.h"
#include "MemStream.h"
#include "WasmModuleBuilder.h"

EM_JS_DEPS(WasmMemoryFunction, "$addFunction,$removeFunction,$wasmTable");
EM_JS(int, WasmCreateFunction, (const void* code, size_t size, uint32* links),
{
	let module = new WebAssembly.Module(HEAPU8.subarray(code, code + size));
	let moduleInstance = new WebAssembly.Instance(module, {
		env: {
			memory: wasmMemory,
			fctTable : wasmTable,
			links : links
		}
	});
	return addFunction(moduleInstance.exports.codeGenFunc, 'vi');
});
EM_JS(int, WasmReserveFunctions, (int count),
{
	return wasmTable.grow(count);
});
EM_JS(void, WasmReplaceFunctions, (const void* code, size_t size),
{
	let module = new WebAssembly.Module(HEAPU8.subarray(code, code + size));
	new WebAssembly.Instance(module, {
		env: {
			memory: wasmMemory,
			fctTable : wasmTable
		}
	});
});
EM_JS(void, WasmCreateFunctions, (const void* code, size_t size, uint32* links, int tableBase),
{
	let module = new WebAssembly.Module(HEAPU8.subarray(code, code + size));
	new WebAssembly.Instance(module, {
		env: {
			memory: wasmMemory,
			fctTable : wasmTable,
			links : links,
			tableBase : tableBase
		}
	});
});
EM_JS(void, WasmOptimizeFunctions, (const void* code, size_t size, int count),
{
	let module = new WebAssembly.Module(HEAPU8.subarray(code, code + size));
	let table = new WebAssembly.Table({element : "anyfunc", initial : count});
	new WebAssembly.Instance(module, {
		env: {
			memory: wasmMemory,
			fctTable : table,
			links : 0,
			tableBase : 0
		}
	});
	for(let i = 0; i < count; i++)
	{
		table.get(i)(0);
	}
	(Module["optimizedModules"] ??= []).push(module);
});
EM_JS(void, WasmDeleteFunction, (int fctId),
{
	removeFunction(fctId);
});

struct CMemoryFunction::WASM_FUNCTION
{
	WASM_FUNCTION(const void* code, size_t size)
	    : module(reinterpret_cast<const uint8*>(code), reinterpret_cast<const uint8*>(code) + size)
	    , links(new uint32[MAX_DYNAMIC_JUMPS]())
	{
		id = WasmCreateFunction(module.data(), module.size(), links.get());
		pendingFunctions.push_back(this);
		if(pendingFunctions.size() == MERGE_THRESHOLD)
		{
			MergeFunctions(std::exchange(pendingFunctions, {}));
		}
	}

	WASM_FUNCTION(const MODULE& module, std::shared_ptr<uint32[]> links, int32 id)
	    : module(module.data, module.data + module.size)
	    , links(std::move(links))
	    , id(id)
	{
	}

	~WASM_FUNCTION()
	{
		WasmDeleteFunction(id);
		auto pendingIterator = std::find(pendingFunctions.begin(), pendingFunctions.end(), this);
		if(pendingIterator != pendingFunctions.end())
		{
			pendingFunctions.erase(pendingIterator);
		}
	}

	static void MergeFunctions(const std::vector<WASM_FUNCTION*>& functions)
	{
		std::vector<CWasmModuleBuilder::MERGED_FUNCTION> mergedFunctions;
		for(const auto& function : functions)
		{
			CWasmModuleBuilder::MERGED_FUNCTION mergedFunction;
			mergedFunction.module = function->module.data();
			mergedFunction.moduleSize = function->module.size();
			mergedFunction.tableIndex = function->id;
			mergedFunction.linksAddress = reinterpret_cast<uint32>(function->links.get());
			mergedFunctions.push_back(mergedFunction);
		}

		Framework::CMemStream stream;
		CWasmModuleBuilder moduleBuilder;
		Jitter::CWasmFunctionRegistry::AddSignatures(moduleBuilder);
		moduleBuilder.WriteMergedModule(stream, mergedFunctions);
		WasmReplaceFunctions(stream.GetBuffer(), stream.GetSize());
	}

	static Framework::CMemStream CreateShareableModule(const std::vector<MODULE>& modules)
	{
		Framework::CMemStream stream;
		CWasmModuleBuilder moduleBuilder;
		Jitter::CWasmFunctionRegistry::AddSignatures(moduleBuilder);
		moduleBuilder.WriteShareableModule(stream, modules);
		return stream;
	}

	static constexpr size_t MERGE_THRESHOLD = 64;
	static thread_local std::vector<WASM_FUNCTION*> pendingFunctions;

	std::vector<uint8> module;
	std::shared_ptr<uint32[]> links;
	int32 id = 0;
};

thread_local std::vector<CMemoryFunction::WASM_FUNCTION*> CMemoryFunction::WASM_FUNCTION::pendingFunctions;
#else
#error "No API to use for CMemoryFunction"
#endif

CMemoryFunction::CMemoryFunction()
: m_code(nullptr)
, m_size(0)
{

}

CMemoryFunction::CMemoryFunction(const void* code, size_t size)
: m_code(nullptr)
{
#if defined(MEMFUNC_USE_WIN32)
	m_size = size;
	m_code = framework_aligned_alloc(size, BLOCK_ALIGN);
	memcpy(m_code, code, size);
	
	DWORD oldProtect = 0;
	BOOL result = VirtualProtect(m_code, size, PAGE_EXECUTE_READWRITE, &oldProtect);
	assert(result == TRUE);
#elif defined(MEMFUNC_USE_MACHVM)
	vm_size_t page_size = 0;
	host_page_size(mach_task_self(), &page_size);
	unsigned int allocSize = ((size + page_size - 1) / page_size) * page_size;
	vm_allocate(mach_task_self(), reinterpret_cast<vm_address_t*>(&m_code), allocSize, TRUE); 
	memcpy(m_code, code, size);
	vm_prot_t protection =
	#ifdef MEMFUNC_MACHVM_STRICT_PROTECTION
		VM_PROT_READ | VM_PROT_EXECUTE;
	#else
		VM_PROT_READ | VM_PROT_WRITE | VM_PROT_EXECUTE;
	#endif
	kern_return_t result = vm_protect(mach_task_self(), reinterpret_cast<vm_address_t>(m_code), size, 0, protection);
	assert(result == 0);
	m_size = allocSize;
#elif defined(MEMFUNC_USE_MMAP)
	uint32 additionalMapFlags = 0;
	#ifdef MEMFUNC_MMAP_ADDITIONAL_FLAGS
		additionalMapFlags = MEMFUNC_MMAP_ADDITIONAL_FLAGS;
	#endif
	m_size = size;
	m_code = mmap(nullptr, size, PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | additionalMapFlags, -1, 0);
	assert(m_code != MAP_FAILED);
#ifdef MEMFUNC_MMAP_REQUIRES_JIT_WRITE_PROTECT
	pthread_jit_write_protect_np(false);
#endif
	memcpy(m_code, code, size);
#ifdef MEMFUNC_MMAP_REQUIRES_JIT_WRITE_PROTECT
	pthread_jit_write_protect_np(true);
#endif
#elif defined(MEMFUNC_USE_WASM)
	m_wasmFunction = std::make_unique<WASM_FUNCTION>(code, size);
	m_size = size;
	m_code = reinterpret_cast<void*>(m_wasmFunction->id);
#endif
	ClearCache();
#if !defined(MEMFUNC_USE_WASM)
	assert((reinterpret_cast<uintptr_t>(m_code) & (BLOCK_ALIGN - 1)) == 0);
#endif
}

CMemoryFunction::CMemoryFunction(CMemoryFunction&& rhs)
    : CMemoryFunction()
{
	(*this) = std::move(rhs);
}

CMemoryFunction::~CMemoryFunction()
{
	Reset();
}

void CMemoryFunction::ClearCache()
{
#ifdef __APPLE__
	sys_icache_invalidate(m_code, m_size);
#elif defined(MEMFUNC_USE_MMAP)
	#if defined(__arm__) || defined(__aarch64__)
		__clear_cache(m_code, reinterpret_cast<uint8*>(m_code) + m_size);
	#endif
#endif
}

void CMemoryFunction::Reset()
{
	if(m_code != nullptr)
	{
#if defined(MEMFUNC_USE_WIN32)
		framework_aligned_free(m_code);
#elif defined(MEMFUNC_USE_MACHVM)
		vm_deallocate(mach_task_self(), reinterpret_cast<vm_address_t>(m_code), m_size);
#elif defined(MEMFUNC_USE_MMAP)
		munmap(m_code, m_size);
#elif defined(MEMFUNC_USE_WASM)
		m_wasmFunction.reset();
#endif
	}
	m_code = nullptr;
	m_size = 0;
}

bool CMemoryFunction::IsEmpty() const
{
	return m_code == nullptr;
}

CMemoryFunction& CMemoryFunction::operator =(CMemoryFunction&& rhs)
{
	Reset();
	std::swap(m_code, rhs.m_code);
	std::swap(m_size, rhs.m_size);
#if defined(MEMFUNC_USE_WASM)
	std::swap(m_wasmFunction, rhs.m_wasmFunction);
#endif
	return (*this);
}

void CMemoryFunction::operator()(void* context)
{
	typedef void (*FctType)(void*);
	auto fct = reinterpret_cast<FctType>(m_code);
	fct(context);
}

void* CMemoryFunction::GetCode() const
{
	return m_code;
}

void* CMemoryFunction::GetPatchBase() const
{
#if defined(MEMFUNC_USE_WASM)
	return m_wasmFunction->links.get();
#else
	return m_code;
#endif
}

size_t CMemoryFunction::GetCodeOffset()
{
	return offsetof(CMemoryFunction, m_code);
}

size_t CMemoryFunction::GetSize() const
{
	return m_size;
}

void CMemoryFunction::BeginModify()
{
#if defined(MEMFUNC_USE_MACHVM) && defined(MEMFUNC_MACHVM_STRICT_PROTECTION)
	kern_return_t result = vm_protect(mach_task_self(), reinterpret_cast<vm_address_t>(m_code), m_size, 0, VM_PROT_READ | VM_PROT_WRITE);
	assert(result == 0);
#elif defined(MEMFUNC_USE_MMAP) && defined(MEMFUNC_MMAP_REQUIRES_JIT_WRITE_PROTECT)
	pthread_jit_write_protect_np(false);
#endif
}

void CMemoryFunction::EndModify()
{
#if defined(MEMFUNC_USE_MACHVM) && defined(MEMFUNC_MACHVM_STRICT_PROTECTION)
	kern_return_t result = vm_protect(mach_task_self(), reinterpret_cast<vm_address_t>(m_code), m_size, 0, VM_PROT_READ | VM_PROT_EXECUTE);
	assert(result == 0);
#elif defined(MEMFUNC_USE_MMAP) && defined(MEMFUNC_MMAP_REQUIRES_JIT_WRITE_PROTECT)
	pthread_jit_write_protect_np(true);
#endif
	ClearCache();
}

CMemoryFunction CMemoryFunction::CreateInstance()
{
#if defined(MEMFUNC_USE_WASM)
	return CMemoryFunction(m_wasmFunction->module.data(), m_wasmFunction->module.size());
#else
	return CMemoryFunction(GetCode(), GetSize());
#endif
}

#if defined(MEMFUNC_USE_WASM)

CMemoryFunction::MODULE CMemoryFunction::GetModule() const
{
	return {m_wasmFunction->module.data(), m_wasmFunction->module.size()};
}

std::vector<CMemoryFunction> CMemoryFunction::CreateInstances(const std::vector<MODULE>& modules)
{
	int32 id = WasmReserveFunctions(static_cast<int>(modules.size()));
	std::shared_ptr<uint32[]> links(new uint32[modules.size() * MAX_DYNAMIC_JUMPS]());
	std::vector<CMemoryFunction> instances(modules.size());
	for(size_t i = 0; i < modules.size(); i++)
	{
		auto& instance = instances[i];
		instance.m_wasmFunction = std::make_unique<WASM_FUNCTION>(modules[i], std::shared_ptr<uint32[]>(links, links.get() + i * MAX_DYNAMIC_JUMPS), id + static_cast<int32>(i));
		instance.m_code = reinterpret_cast<void*>(instance.m_wasmFunction->id);
		instance.m_size = modules[i].size;
	}
	auto stream = WASM_FUNCTION::CreateShareableModule(modules);
	WasmCreateFunctions(stream.GetBuffer(), stream.GetSize(), links.get(), id);
	return instances;
}

void CMemoryFunction::Optimize(const std::vector<MODULE>& modules)
{
	auto stream = WASM_FUNCTION::CreateShareableModule(modules);
	WasmOptimizeFunctions(stream.GetBuffer(), stream.GetSize(), static_cast<int>(modules.size()));
}

#endif
