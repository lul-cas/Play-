#include "TraceWriter.h"
#include <cstring>
#include <stdexcept>
#include "xxhash.h"

struct STATE_FIELD
{
	const char* name;
	size_t offset;
	size_t size;
};

#define STATE_FIELD_ENTRY(name) \
	{                           \
		#name, offsetof(MIPSSTATE, name), sizeof(MIPSSTATE::name)}

static const STATE_FIELD g_stateFields[] =
    {
        STATE_FIELD_ENTRY(nPC),
        STATE_FIELD_ENTRY(nDelayedJumpAddr),
        STATE_FIELD_ENTRY(nHasException),
        STATE_FIELD_ENTRY(cycleQuota),
        STATE_FIELD_ENTRY(nGPR),
        STATE_FIELD_ENTRY(nHI),
        STATE_FIELD_ENTRY(nLO),
        STATE_FIELD_ENTRY(nHI1),
        STATE_FIELD_ENTRY(nLO1),
        STATE_FIELD_ENTRY(nSA),
        STATE_FIELD_ENTRY(nCOP0),
        STATE_FIELD_ENTRY(cop0_pccr),
        STATE_FIELD_ENTRY(cop0_pcr),
        STATE_FIELD_ENTRY(nCOP1),
        STATE_FIELD_ENTRY(nCOP1A),
        STATE_FIELD_ENTRY(nFCSR),
        STATE_FIELD_ENTRY(nCOP2),
        STATE_FIELD_ENTRY(nCOP2A),
        STATE_FIELD_ENTRY(nCOP2VF_PreUp),
        STATE_FIELD_ENTRY(nCOP2VF_UpRes),
        STATE_FIELD_ENTRY(nCOP2Q),
        STATE_FIELD_ENTRY(nCOP2I),
        STATE_FIELD_ENTRY(nCOP2P),
        STATE_FIELD_ENTRY(nCOP2R),
        STATE_FIELD_ENTRY(nCOP2CF),
        STATE_FIELD_ENTRY(nCOP2MF),
        STATE_FIELD_ENTRY(nCOP2SF),
        STATE_FIELD_ENTRY(nCOP2DF),
        STATE_FIELD_ENTRY(nCOP2T),
        STATE_FIELD_ENTRY(nCOP2VI),
        STATE_FIELD_ENTRY(pipeQ),
        STATE_FIELD_ENTRY(pipeP),
        STATE_FIELD_ENTRY(pipeMac),
        STATE_FIELD_ENTRY(pipeSticky),
        STATE_FIELD_ENTRY(pipeClip),
        STATE_FIELD_ENTRY(pipeFmacWrite),
        STATE_FIELD_ENTRY(pipeTime),
        STATE_FIELD_ENTRY(cmsar0),
        STATE_FIELD_ENTRY(callMsEnabled),
        STATE_FIELD_ENTRY(callMsAddr),
        STATE_FIELD_ENTRY(savedIntReg),
        STATE_FIELD_ENTRY(savedIntRegTemp),
        STATE_FIELD_ENTRY(savedNextBlockIntRegIdx),
        STATE_FIELD_ENTRY(savedNextBlockIntRegVal),
        STATE_FIELD_ENTRY(savedNextBlockIntRegValTemp),
        STATE_FIELD_ENTRY(xgkickAddress),
};

static FILE* OpenFile(const std::string& path)
{
	auto file = fopen(path.c_str(), "wb");
	if(!file)
	{
		throw std::runtime_error("Failed to open " + path);
	}
	setvbuf(file, nullptr, _IOFBF, 0x100000);
	return file;
}

CTraceWriter::CTraceWriter(const std::string& path, uint64 limit, DumpIndexSet dumpIndices)
    : m_limit(limit)
    , m_dumpIndices(std::move(dumpIndices))
    , m_records(OpenFile(path))
{
	if(!m_dumpIndices.empty())
	{
		m_dump = OpenFile(path + ".jsonl");
	}
}

CTraceWriter::~CTraceWriter()
{
	fclose(m_records);
	if(m_dump) fclose(m_dump);
}

void CTraceWriter::NameCpu(const CMIPS& context, const char* name)
{
	m_cpuNames[&context] = name;
}

bool CTraceWriter::IsFull() const
{
	return m_full;
}

void CTraceWriter::BeforeBlock(CMIPS& context, uint32)
{
	if(m_full) return;
	auto& pending = m_pendingBlocks[&context];
	pending.stateHash = XXH3_64bits(&context.m_State, sizeof(MIPSSTATE));
	if(m_dump) pending.state = context.m_State;
}

void CTraceWriter::AfterBlock(CMIPS& context, uint32 begin, uint32 end, uint64 memoryHash)
{
	if(m_full) return;
	const auto& pending = m_pendingBlocks[&context];
	RECORD record = {};
	strncpy(record.cpu, m_cpuNames[&context].c_str(), sizeof(record.cpu));
	record.address = begin;
	record.before = pending.stateHash;
	record.after = XXH3_64bits(&context.m_State, sizeof(MIPSSTATE)) ^ memoryHash;
	fwrite(&record, sizeof(record), 1, m_records);
	if(m_dumpIndices.count(m_index))
	{
		Dump(context, begin, end, pending.state);
	}
	m_index++;
	if(m_index == m_limit)
	{
		fflush(m_records);
		if(m_dump) fflush(m_dump);
		m_full = true;
	}
}

static void WriteState(FILE* file, const MIPSSTATE& state)
{
	fprintf(file, "{");
	for(const auto& field : g_stateFields)
	{
		fprintf(file, "%s\"%s\":[", (&field == g_stateFields) ? "" : ",", field.name);
		auto words = reinterpret_cast<const uint32*>(reinterpret_cast<const uint8*>(&state) + field.offset);
		for(size_t i = 0; i < field.size / sizeof(uint32); i++)
		{
			fprintf(file, "%s\"%08X\"", (i == 0) ? "" : ",", words[i]);
		}
		fprintf(file, "]");
	}
	fprintf(file, "}");
}

void CTraceWriter::Dump(CMIPS& context, uint32 begin, uint32 end, const MIPSSTATE& before)
{
	fprintf(m_dump, "{\"index\":%llu,\"cpu\":\"%s\",\"address\":\"%08X\",\"code\":[", static_cast<unsigned long long>(m_index), m_cpuNames[&context].c_str(), begin);
	for(uint32 address = begin; address <= end; address += 4)
	{
		char mnemonic[256] = {};
		char operands[256] = {};
		uint32 opcode = context.m_pMemoryMap->GetInstruction(address);
		context.m_pArch->GetInstructionMnemonic(&context, address, opcode, mnemonic, sizeof(mnemonic));
		context.m_pArch->GetInstructionOperands(&context, address, opcode, operands, sizeof(operands));
		fprintf(m_dump, "%s\"%08X %08X %s %s\"", (address == begin) ? "" : ",", address, opcode, mnemonic, operands);
	}
	fprintf(m_dump, "],\"before\":");
	WriteState(m_dump, before);
	fprintf(m_dump, ",\"after\":");
	WriteState(m_dump, context.m_State);
	fprintf(m_dump, "}\n");
}
