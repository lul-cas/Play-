#pragma once

#include "Types.h"

#if defined(__EMSCRIPTEN__)
#include <memory>
#include <vector>
#endif

class CMemoryFunction
{
public:
	enum
	{
		MAX_DYNAMIC_JUMPS = 2,
	};

	struct MODULE
	{
		const uint8* data = nullptr;
		size_t size = 0;
	};

	CMemoryFunction();
	CMemoryFunction(const void*, size_t);
	CMemoryFunction(const CMemoryFunction&) = delete;
	CMemoryFunction(CMemoryFunction&&);

	virtual ~CMemoryFunction();

	bool IsEmpty() const;

	CMemoryFunction& operator=(const CMemoryFunction&) = delete;

	CMemoryFunction& operator=(CMemoryFunction&&);
	void operator()(void*);

	void* GetCode() const;
	void* GetPatchBase() const;
	size_t GetSize() const;
	static size_t GetCodeOffset();

	void BeginModify();
	void EndModify();

	CMemoryFunction CreateInstance();

#if defined(__EMSCRIPTEN__)
	MODULE GetModule() const;
	static std::vector<CMemoryFunction> CreateInstances(const std::vector<MODULE>&);
	static void Optimize(const std::vector<MODULE>&);
#endif

private:
	void ClearCache();
	void Reset();

	void* m_code;
	size_t m_size;
#if defined(__EMSCRIPTEN__)
	struct WASM_FUNCTION;

	std::unique_ptr<WASM_FUNCTION> m_wasmFunction;
#endif
};
