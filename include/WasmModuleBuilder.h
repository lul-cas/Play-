#pragma once

#include "Stream.h"
#include "MemStream.h"
#include "MemoryFunction.h"
#include "Types.h"
#include <vector>

class CWasmModuleBuilder
{
public:
	struct FUNCTION_TYPE
	{
		std::vector<uint32> params;
		std::vector<uint32> results;
	};

	typedef std::vector<uint8> FunctionCode;
	struct FUNCTION
	{
		FunctionCode code;
		uint32 localI32Count = 0;
		uint32 localI64Count = 0;
		uint32 localF32Count = 0;
		uint32 localV128Count = 0;
		std::vector<uint32> linkTargets;
		std::vector<uint32> linkReferences;
		std::vector<uint32> branchHints;
	};

	struct MERGE_INFO
	{
		uint32 bodyOffset = 0;
		uint32 bodySize = 0;
		uint32 codeOffset = 0;
		uint32 branchHintCount = 0;
		uint32 linkReferenceCount = 0;
		uint32 linkReferences[CMemoryFunction::MAX_DYNAMIC_JUMPS] = {};
	};

	struct MERGED_FUNCTION
	{
		const uint8* module = nullptr;
		size_t moduleSize = 0;
		uint32 tableIndex = 0;
		uint32 linksAddress = 0;
	};

	static void WriteSLeb128(Framework::CStream&, int64);
	static void WriteULeb128(Framework::CStream&, uint64);
	static void WriteLinkReference(Framework::CStream&, uint32);

	static uint32 GetULeb128Size(uint32);

	void AddFunctionType(FUNCTION_TYPE);
	void AddFunction(FUNCTION);

	void WriteModule(Framework::CStream&);
	void WriteMergedModule(Framework::CStream&, const std::vector<MERGED_FUNCTION>&);
	void WriteShareableModule(Framework::CStream&, const std::vector<CMemoryFunction::MODULE>&);

private:
	static MERGE_INFO GetMergeInfo(const uint8*, size_t);
	static void AddBranchHints(Framework::CStream&, uint32, const uint8*, size_t, uint32);
	void WriteBranchHints(Framework::CStream&, uint32, Framework::CMemStream&);
	static uint32 AddWarmUpLoop(FunctionCode&, uint32);
	static void WriteGlobalImport(Framework::CStream&, const char*);
	void WriteSectionHeader(Framework::CStream&, uint8, uint32);
	void WriteSection(Framework::CStream&, uint8, Framework::CMemStream&);
	void WriteHeader(Framework::CStream&);
	void WriteTypes(Framework::CStream&);
	void WriteImports(Framework::CStream&, const std::vector<const char*>&);

	std::vector<FUNCTION_TYPE> m_functionTypes;
	std::vector<FUNCTION> m_functions;
};
