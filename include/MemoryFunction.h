#pragma once

#include "Types.h"

#if defined(__EMSCRIPTEN__)
#include <emscripten/bind.h>
#include <memory>
#endif

class CMemoryFunction
{
public:
	enum
	{
		MAX_DYNAMIC_JUMPS = 2,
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

	void BeginModify();
	void EndModify();

	CMemoryFunction CreateInstance();

private:
	void ClearCache();
	void Reset();

	void* m_code;
	size_t m_size;
#if defined(__EMSCRIPTEN__)
	void CreateFunction();

	emscripten::val m_wasmModule;
	std::unique_ptr<uint32[]> m_links;
#endif
};
