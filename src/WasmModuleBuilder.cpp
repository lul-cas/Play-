#include "WasmModuleBuilder.h"
#include <cassert>
#include <cstring>
#include "WasmDefs.h"

static constexpr uint32 WARM_UP_CODE_SIZE = 20000000;

static void WriteName(Framework::CStream& stream, const char* str)
{
	auto length = strlen(str);
	assert(length < 0x80);
	stream.Write8(length);
	stream.Write(str, length);
}

void CWasmModuleBuilder::WriteSLeb128(Framework::CStream& stream, int64 value)
{
	bool more = true;
	while(more)
	{
		uint8 byte = (value & 0x7F);
		value >>= 7;
		if(
		    (value == 0 && ((byte & 0x40) == 0)) ||
		    (value == -1 && ((byte & 0x40) != 0)))
		{
			more = false;
		}
		else
		{
			byte |= 0x80;
		}
		stream.Write8(byte);
	}
}

void CWasmModuleBuilder::WriteULeb128(Framework::CStream& stream, uint64 value)
{
	while(1)
	{
		uint8 byte = (value & 0x7F);
		value >>= 7;
		if(value != 0)
		{
			byte |= 0x80;
		}
		stream.Write8(byte);
		if(value == 0)
		{
			break;
		}
	}
}

void CWasmModuleBuilder::WriteLinkReference(Framework::CStream& stream, uint32 linkOffset)
{
	assert(linkOffset < 0x80);
	stream.Write8(Wasm::INST_GLOBAL_GET);
	stream.Write8(0x00);
	stream.Write8(Wasm::INST_I32_LOAD);
	stream.Write8(0x02);
	stream.Write8(linkOffset | 0x80);
	stream.Write8(0x00);
	stream.Write8(Wasm::INST_NOP);
	stream.Write8(Wasm::INST_NOP);
	stream.Write8(Wasm::INST_NOP);
}

uint32 CWasmModuleBuilder::GetULeb128Size(uint32 value)
{
	uint32 size = 0;
	while(1)
	{
		value >>= 7;
		size++;
		if(value == 0)
		{
			break;
		}
	}
	return size;
}

void CWasmModuleBuilder::AddFunctionType(FUNCTION_TYPE functionType)
{
	m_functionTypes.push_back(std::move(functionType));
}

void CWasmModuleBuilder::AddFunction(FUNCTION function)
{
	m_functions.push_back(std::move(function));
}

void CWasmModuleBuilder::WriteHeader(Framework::CStream& stream)
{
	stream.Write32(Wasm::BINARY_MAGIC);
	stream.Write32(Wasm::BINARY_VERSION);
}

void CWasmModuleBuilder::WriteTypes(Framework::CStream& stream)
{
	uint32 sectionSize = 0;
	sectionSize += GetULeb128Size(m_functionTypes.size());
	for(const auto& functionType : m_functionTypes)
	{
		sectionSize +=
		    1 + //Type
		    GetULeb128Size(functionType.params.size()) +
		    static_cast<uint32>(functionType.params.size()) +
		    GetULeb128Size(functionType.results.size()) +
		    static_cast<uint32>(functionType.results.size());
	}

	WriteSectionHeader(stream, Wasm::SECTION_ID_TYPE, sectionSize);

	//Vector size
	WriteULeb128(stream, m_functionTypes.size());

	for(const auto& functionType : m_functionTypes)
	{
		stream.Write8(0x60); //Func

		WriteULeb128(stream, functionType.params.size()); //Num params
		for(uint32 i = 0; i < functionType.params.size(); i++)
		{
			stream.Write8(functionType.params[i]);
		}

		WriteULeb128(stream, functionType.results.size()); //Num results
		for(uint32 i = 0; i < functionType.results.size(); i++)
		{
			stream.Write8(functionType.results[i]);
		}
	}
}

void CWasmModuleBuilder::WriteGlobalImport(Framework::CStream& stream, const char* name)
{
	WriteName(stream, "env");
	WriteName(stream, name);
	stream.Write8(Wasm::IMPORT_EXPORT_TYPE_GLOBAL);
	stream.Write8(Wasm::TYPE_I32);
	stream.Write8(0x00);
}

void CWasmModuleBuilder::WriteImports(Framework::CStream& stream, const std::vector<const char*>& globals)
{
	Framework::CMemStream section;

	section.Write8(static_cast<uint8>(2 + globals.size())); //Import vector size

	//Import 0
	WriteName(section, "env");    //Import module name
	WriteName(section, "memory"); //Import field name
	section.Write8(Wasm::IMPORT_EXPORT_TYPE_MEMORY);
	section.Write8(0x03);         //Limit type 3 (0x01 = has max, 0x02 = is shared?)
	section.Write8(0x01);         //Min
	WriteULeb128(section, 32768); //Max (default Emscripten value)

	//Import 1
	WriteName(section, "env");
	WriteName(section, "fctTable");
	section.Write8(Wasm::IMPORT_EXPORT_TYPE_TABLE);
	section.Write8(0x70); //Funcref
	section.Write8(0x00); //Flags
	section.Write8(0x01); //Initial

	for(const auto& global : globals)
	{
		WriteGlobalImport(section, global);
	}

	WriteSection(stream, Wasm::SECTION_ID_IMPORT, section);
}

void CWasmModuleBuilder::WriteModule(Framework::CStream& stream)
{
	//We only support a single function at the moment
	assert(m_functions.size() == 1);

	MERGE_INFO mergeInfo;

	WriteHeader(stream);
	WriteTypes(stream);
	WriteImports(stream, {"links"});

	//Section "Function"
	{
		WriteSectionHeader(stream, Wasm::SECTION_ID_FUNCTION, 0x02);

		stream.Write8(1); //Function vector size

		//Function 0
		stream.Write8(0); //Signature index
	}

	//Section "Export"
	{
		WriteSectionHeader(stream, Wasm::SECTION_ID_EXPORT, 15);

		stream.Write8(1); //Export vector size

		//Export 0
		WriteName(stream, "codeGenFunc");
		stream.Write8(Wasm::IMPORT_EXPORT_TYPE_FUNCTION);
		stream.Write8(0); //Function index
	}

	//Section "Code"
	{
		const auto& function = m_functions[0];

		assert(function.localI32Count < 0x80);
		assert(function.localI64Count < 0x80);
		assert(function.localF32Count < 0x80);
		assert(function.localV128Count < 0x80);

		uint32 localDeclCount = 0;
		if(function.localI32Count != 0) localDeclCount++;
		if(function.localI64Count != 0) localDeclCount++;
		if(function.localF32Count != 0) localDeclCount++;
		if(function.localV128Count != 0) localDeclCount++;
		uint32 localDeclSize = (localDeclCount * 2) + 1;
		uint32 functionBodySize = function.code.size() + localDeclSize;

		uint32 sectionSize =
		    1 + //Vector size
		    GetULeb128Size(functionBodySize) +
		    functionBodySize;

		WriteSectionHeader(stream, Wasm::SECTION_ID_CODE, sectionSize);

		stream.Write8(1); //Function vector size

		//Function 0
		WriteULeb128(stream, functionBodySize); //Function body size
		mergeInfo.bodyOffset = static_cast<uint32>(stream.Tell());
		mergeInfo.bodySize = functionBodySize;
		mergeInfo.codeOffset = localDeclSize;
		for(auto linkReference : function.linkReferences)
		{
			mergeInfo.linkReferences[mergeInfo.linkReferenceCount++] = linkReference + localDeclSize;
		}
		mergeInfo.branchHintCount = static_cast<uint32>(function.branchHints.size());
		WriteULeb128(stream, localDeclCount);   //Local declaration count
		if(function.localI32Count != 0)
		{
			WriteULeb128(stream, function.localI32Count); //Local type count
			stream.Write8(Wasm::TYPE_I32);
		}
		if(function.localI64Count != 0)
		{
			WriteULeb128(stream, function.localI64Count);
			stream.Write8(Wasm::TYPE_I64);
		}
		if(function.localF32Count != 0)
		{
			WriteULeb128(stream, function.localF32Count);
			stream.Write8(Wasm::TYPE_F32);
		}
		if(function.localV128Count != 0)
		{
			WriteULeb128(stream, function.localV128Count);
			stream.Write8(Wasm::TYPE_V128);
		}

		stream.Write(function.code.data(), function.code.size());
	}

	const auto& linkTargets = m_functions[0].linkTargets;
	if(!linkTargets.empty())
	{
		uint32 dataSize = static_cast<uint32>(linkTargets.size() * sizeof(uint32));

		WriteSectionHeader(stream, Wasm::SECTION_ID_DATA, 5 + GetULeb128Size(dataSize) + dataSize);

		stream.Write8(1);
		stream.Write8(0);
		stream.Write8(Wasm::INST_GLOBAL_GET);
		stream.Write8(0);
		stream.Write8(Wasm::INST_END);
		WriteULeb128(stream, dataSize);
		stream.Write(linkTargets.data(), dataSize);
	}

	{
		Framework::CMemStream section;
		WriteName(section, "merge");
		const auto& branchHints = m_functions[0].branchHints;
		section.Write(branchHints.data(), branchHints.size() * sizeof(uint32));
		section.Write(&mergeInfo, sizeof(mergeInfo));
		WriteSection(stream, Wasm::SECTION_ID_CUSTOM, section);
	}
}

void CWasmModuleBuilder::WriteMergedModule(Framework::CStream& stream, const std::vector<MERGED_FUNCTION>& functions)
{
	WriteHeader(stream);
	WriteTypes(stream);
	WriteImports(stream, {});

	Framework::CMemStream functionSection;
	Framework::CMemStream elementSection;
	Framework::CMemStream codeSection;
	WriteULeb128(functionSection, functions.size());
	WriteULeb128(elementSection, functions.size());
	WriteULeb128(codeSection, functions.size());
	Framework::CMemStream branchHintSection;

	for(uint32 i = 0; i < functions.size(); i++)
	{
		const auto& function = functions[i];

		functionSection.Write8(0);

		elementSection.Write8(0);
		elementSection.Write8(Wasm::INST_I32_CONST);
		WriteSLeb128(elementSection, static_cast<int32>(function.tableIndex));
		elementSection.Write8(Wasm::INST_END);
		elementSection.Write8(1);
		WriteULeb128(elementSection, i);

		auto mergeInfo = GetMergeInfo(function.module, function.moduleSize);
		FunctionCode body(function.module + mergeInfo.bodyOffset, function.module + mergeInfo.bodyOffset + mergeInfo.bodySize);
		for(uint32 j = 0; j < mergeInfo.linkReferenceCount; j++)
		{
			auto reference = body.data() + mergeInfo.linkReferences[j];
			assert(reference[0] == Wasm::INST_GLOBAL_GET);
			int32 value = static_cast<int32>(function.linksAddress);
			uint8 linkOffset = reference[4] & 0x7F;
			reference[0] = Wasm::INST_I32_CONST;
			for(uint32 k = 0; k < 4; k++)
			{
				reference[k + 1] = ((value >> (k * 7)) & 0x7F) | 0x80;
			}
			reference[5] = (value >> 28) & 0x7F;
			reference[6] = Wasm::INST_I32_LOAD;
			reference[7] = 0x02;
			reference[8] = linkOffset;
		}
		AddBranchHints(branchHintSection, i, function.module, function.moduleSize, 0);

		WriteULeb128(codeSection, body.size());
		codeSection.Write(body.data(), body.size());
	}

	WriteSection(stream, Wasm::SECTION_ID_FUNCTION, functionSection);
	WriteSection(stream, Wasm::SECTION_ID_ELEMENT, elementSection);
	WriteBranchHints(stream, static_cast<uint32>(functions.size()), branchHintSection);
	WriteSection(stream, Wasm::SECTION_ID_CODE, codeSection);
}

void CWasmModuleBuilder::WriteShareableModule(Framework::CStream& stream, const std::vector<CMemoryFunction::MODULE>& modules)
{
	WriteHeader(stream);
	WriteTypes(stream);
	WriteImports(stream, {"links", "tableBase"});

	Framework::CMemStream functionSection;
	Framework::CMemStream elementSection;
	Framework::CMemStream codeSection;
	WriteULeb128(functionSection, modules.size());
	WriteULeb128(codeSection, modules.size());
	Framework::CMemStream branchHintSection;

	elementSection.Write8(1);
	elementSection.Write8(0);
	elementSection.Write8(Wasm::INST_GLOBAL_GET);
	elementSection.Write8(1);
	elementSection.Write8(Wasm::INST_END);
	WriteULeb128(elementSection, modules.size());

	for(uint32 i = 0; i < modules.size(); i++)
	{
		const auto& module = modules[i];

		functionSection.Write8(0);
		WriteULeb128(elementSection, i);

		auto mergeInfo = GetMergeInfo(module.data, module.size);
		FunctionCode body(module.data + mergeInfo.bodyOffset, module.data + mergeInfo.bodyOffset + mergeInfo.bodySize);
		uint32 linksOffset = i * CMemoryFunction::MAX_DYNAMIC_JUMPS * sizeof(uint32);
		for(uint32 j = 0; j < mergeInfo.linkReferenceCount; j++)
		{
			auto reference = body.data() + mergeInfo.linkReferences[j];
			assert(reference[0] == Wasm::INST_GLOBAL_GET);
			uint32 linkOffset = linksOffset + (reference[4] & 0x7F);
			assert(linkOffset < 0x4000);
			reference[4] = (linkOffset & 0x7F) | 0x80;
			reference[5] = linkOffset >> 7;
		}
		uint32 prologueSize = AddWarmUpLoop(body, mergeInfo.codeOffset);
		AddBranchHints(branchHintSection, i, module.data, module.size, prologueSize);

		WriteULeb128(codeSection, body.size());
		codeSection.Write(body.data(), body.size());
	}

	WriteSection(stream, Wasm::SECTION_ID_FUNCTION, functionSection);
	WriteSection(stream, Wasm::SECTION_ID_ELEMENT, elementSection);
	WriteBranchHints(stream, static_cast<uint32>(modules.size()), branchHintSection);
	WriteSection(stream, Wasm::SECTION_ID_CODE, codeSection);
}

CWasmModuleBuilder::MERGE_INFO CWasmModuleBuilder::GetMergeInfo(const uint8* module, size_t moduleSize)
{
	MERGE_INFO mergeInfo;
	assert(moduleSize > sizeof(mergeInfo));
	memcpy(&mergeInfo, module + moduleSize - sizeof(mergeInfo), sizeof(mergeInfo));
	return mergeInfo;
}

void CWasmModuleBuilder::AddBranchHints(Framework::CStream& stream, uint32 functionIndex, const uint8* module, size_t moduleSize, uint32 prologueSize)
{
	auto mergeInfo = GetMergeInfo(module, moduleSize);
	std::vector<uint32> branchHints(mergeInfo.branchHintCount);
	size_t branchHintsSize = branchHints.size() * sizeof(uint32);
	memcpy(branchHints.data(), module + moduleSize - sizeof(mergeInfo) - branchHintsSize, branchHintsSize);

	WriteULeb128(stream, functionIndex);
	WriteULeb128(stream, branchHints.size());
	for(auto branchHint : branchHints)
	{
		WriteULeb128(stream, mergeInfo.codeOffset + prologueSize + (branchHint >> 1));
		stream.Write8(1);
		stream.Write8(branchHint & 1);
	}
}

void CWasmModuleBuilder::WriteBranchHints(Framework::CStream& stream, uint32 functionCount, Framework::CMemStream& branchHints)
{
	Framework::CMemStream section;
	WriteName(section, "metadata.code.branch_hint");
	WriteULeb128(section, functionCount);
	section.Write(branchHints.GetBuffer(), branchHints.GetSize());
	WriteSection(stream, Wasm::SECTION_ID_CUSTOM, section);
}

uint32 CWasmModuleBuilder::AddWarmUpLoop(FunctionCode& body, uint32 codeOffset)
{
	static const FunctionCode prologue =
	    {
	        Wasm::INST_LOOP, Wasm::BLOCK_TYPE_VOID,
	        Wasm::INST_BLOCK, Wasm::BLOCK_TYPE_VOID,
	        Wasm::INST_LOCAL_GET, 0,
	        Wasm::INST_I32_CONST, 1,
	        Wasm::INST_I32_LT_S,
	        Wasm::INST_BR_IF, 0};
	static const FunctionCode countDown =
	    {
	        Wasm::INST_RETURN,
	        Wasm::INST_END,
	        Wasm::INST_LOCAL_GET, 0,
	        Wasm::INST_I32_CONST, 1,
	        Wasm::INST_I32_SUB,
	        Wasm::INST_LOCAL_SET, 0,
	        Wasm::INST_LOCAL_GET, 0};
	static const FunctionCode repeat =
	    {
	        Wasm::INST_I32_NE,
	        Wasm::INST_BR_IF, 0,
	        Wasm::INST_END,
	        Wasm::INST_END};

	int32 iterations = WARM_UP_CODE_SIZE / static_cast<uint32>(body.size());

	Framework::CMemStream epilogue;
	epilogue.Write(countDown.data(), countDown.size());
	epilogue.Write8(Wasm::INST_I32_CONST);
	WriteSLeb128(epilogue, -iterations);
	epilogue.Write(repeat.data(), repeat.size());

	assert(body.back() == Wasm::INST_END);
	body.pop_back();
	body.insert(body.end(), epilogue.GetBuffer(), epilogue.GetBuffer() + epilogue.GetSize());
	body.insert(body.begin() + codeOffset, prologue.begin(), prologue.end());
	return static_cast<uint32>(prologue.size());
}

void CWasmModuleBuilder::WriteSection(Framework::CStream& stream, uint8 sectionId, Framework::CMemStream& section)
{
	WriteSectionHeader(stream, sectionId, section.GetSize());
	stream.Write(section.GetBuffer(), section.GetSize());
}

void CWasmModuleBuilder::WriteSectionHeader(Framework::CStream& stream, uint8 sectionId, uint32 size)
{
	stream.Write8(sectionId);
	WriteULeb128(stream, size);
}
