#pragma once

#include <deque>
#include <map>
#include <mutex>
#include <vector>
#include "BasicBlock.h"

class CBlockCache
{
public:
	typedef std::vector<uint8> ByteArray;

	static CBlockCache& GetInstance();

	void Load(ByteArray);
	ByteArray TakeNewRecords();

	bool Fetch(const AOT_BLOCK_KEY&, CMemoryFunction&, uint32*);
	bool Contains(const AOT_BLOCK_KEY&);
	void Store(const AOT_BLOCK_KEY&, const CMemoryFunction::MODULE&, const uint32*);
	void StoreRepeated(const AOT_BLOCK_KEY&);
	void ResetDomain(uint32);

private:
	enum
	{
		GROUP_SIZE = 64,
	};

#pragma pack(push, 1)
	struct RECORD
	{
		AOT_BLOCK_KEY key;
		uint32 linkOffsets[LINK_SLOT_MAX];
		uint32 moduleSize;
	};
#pragma pack(pop)

	struct ENTRY
	{
		CMemoryFunction::MODULE module;
		uint32 linkOffsets[LINK_SLOT_MAX];
		uint32 recordedInstances = 0;
		uint32 usedInstances = 0;
		std::vector<uint32> groups;
		uint32 nextGroup = 0;
		std::vector<CMemoryFunction> preparedFunctions;
	};

	struct GROUP
	{
		std::vector<ENTRY*> entries;
		bool prepared = false;
	};

	struct DOMAIN
	{
		std::map<AOT_BLOCK_KEY, ENTRY> entries;
		std::vector<GROUP> groups;
		std::deque<ByteArray> modules;
	};

	DOMAIN& GetDomain(uint32);
	static std::vector<CMemoryFunction::MODULE> GetModules(const GROUP&);
	void OptimizeGroups();
	void PrepareGroup(GROUP&);
	void AppendRecord(const RECORD&, const uint8*);

	std::mutex m_mutex;
	std::map<uint32, DOMAIN> m_domains;
	ByteArray m_loadedRecords;
	ByteArray m_newRecords;
};
