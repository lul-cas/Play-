#pragma once

#include <atomic>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include "BasicBlock.h"
#include "MIPS.h"

class CTraceWriter
{
public:
	typedef std::set<uint64> DumpIndexSet;

	CTraceWriter(const std::string&, uint64, DumpIndexSet);
	~CTraceWriter();

	void NameCpu(const CMIPS&, const char*);
	void BeforeBlock(CMIPS&, uint32);
	void AfterBlock(CMIPS&, uint32, uint32, uint64 = 0);
	bool IsFull() const;

private:
	struct RECORD
	{
		char cpu[4];
		uint32 address;
		uint64 before;
		uint64 after;
	};

	struct PENDING_BLOCK
	{
		uint64 stateHash = 0;
		MIPSSTATE state;
	};

	void Dump(CMIPS&, uint32, uint32, const MIPSSTATE&);

	uint64 m_index = 0;
	uint64 m_limit = 0;
	std::atomic<bool> m_full = false;
	DumpIndexSet m_dumpIndices;
	FILE* m_records = nullptr;
	FILE* m_dump = nullptr;
	std::map<const CMIPS*, std::string> m_cpuNames;
	std::map<const CMIPS*, PENDING_BLOCK> m_pendingBlocks;
};
