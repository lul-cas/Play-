#include "WasmModuleBuilder.h"
#include <cassert>
#include <cstring>
#include "WasmDefs.h"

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

void CWasmModuleBuilder::WriteImports(Framework::CStream& stream, bool hasLinks)
{
	Framework::CMemStream section;

	section.Write8(hasLinks ? 3 : 2); //Import vector size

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

	//Import 2
	if(hasLinks)
	{
		WriteName(section, "env");
		WriteName(section, "links");
		section.Write8(Wasm::IMPORT_EXPORT_TYPE_GLOBAL);
		section.Write8(Wasm::TYPE_I32);
		section.Write8(0x00); //Immutable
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
	WriteImports(stream, true);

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
		for(auto linkReference : function.linkReferences)
		{
			mergeInfo.linkReferences[mergeInfo.linkReferenceCount++] = linkReference + localDeclSize;
		}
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

	//Kept at the end of the module so that it can be found without parsing
	{
		Framework::CMemStream section;
		WriteName(section, "merge");
		section.Write(&mergeInfo, sizeof(mergeInfo));
		WriteSection(stream, Wasm::SECTION_ID_CUSTOM, section);
	}
}

void CWasmModuleBuilder::WriteMergedModule(Framework::CStream& stream, const std::vector<MERGED_FUNCTION>& functions)
{
	WriteHeader(stream);
	WriteTypes(stream);
	WriteImports(stream, false);

	Framework::CMemStream functionSection;
	Framework::CMemStream elementSection;
	Framework::CMemStream codeSection;
	WriteULeb128(functionSection, functions.size());
	WriteULeb128(elementSection, functions.size());
	WriteULeb128(codeSection, functions.size());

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

		MERGE_INFO mergeInfo;
		assert(function.moduleSize > sizeof(mergeInfo));
		memcpy(&mergeInfo, function.module + function.moduleSize - sizeof(mergeInfo), sizeof(mergeInfo));

		FunctionCode body(function.module + mergeInfo.bodyOffset, function.module + mergeInfo.bodyOffset + mergeInfo.bodySize);
		for(uint32 j = 0; j < mergeInfo.linkReferenceCount; j++)
		{
			auto reference = body.data() + mergeInfo.linkReferences[j];
			assert(reference[0] == Wasm::INST_GLOBAL_GET);
			int32 value = static_cast<int32>(function.linksAddress);
			reference[0] = Wasm::INST_I32_CONST;
			for(uint32 k = 0; k < 4; k++)
			{
				reference[k + 1] = ((value >> (k * 7)) & 0x7F) | 0x80;
			}
			reference[5] = (value >> 28) & 0x7F;
		}

		WriteULeb128(codeSection, body.size());
		codeSection.Write(body.data(), body.size());
	}

	WriteSection(stream, Wasm::SECTION_ID_FUNCTION, functionSection);
	WriteSection(stream, Wasm::SECTION_ID_ELEMENT, elementSection);
	WriteSection(stream, Wasm::SECTION_ID_CODE, codeSection);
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
