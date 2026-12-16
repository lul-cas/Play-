#include "BlockCache.h"
#include <algorithm>
#include <cassert>
#include <cstring>
#include <thread>

CBlockCache& CBlockCache::GetInstance()
{
	static CBlockCache instance;
	return instance;
}

void CBlockCache::Load(ByteArray records)
{
	assert(m_loadedRecords.empty());
	m_loadedRecords = std::move(records);

	size_t position = 0;
	while((m_loadedRecords.size() - position) >= sizeof(RECORD))
	{
		RECORD record;
		memcpy(&record, m_loadedRecords.data() + position, sizeof(record));
		position += sizeof(record);
		if((m_loadedRecords.size() - position) < record.moduleSize) break;

		auto& domain = GetDomain(record.key.category);
		auto [entryIterator, inserted] = domain.entries.try_emplace(record.key);
		auto& entry = entryIterator->second;
		if(record.moduleSize != 0)
		{
			entry.module = {m_loadedRecords.data() + position, record.moduleSize};
			std::copy(std::begin(record.linkOffsets), std::end(record.linkOffsets), entry.linkOffsets);
			position += record.moduleSize;
		}
		if(entry.module.size == 0)
		{
			domain.entries.erase(entryIterator);
			continue;
		}
		entry.recordedInstances++;

		if(domain.groups.empty() || (domain.groups.back().entries.size() == GROUP_SIZE))
		{
			domain.groups.emplace_back();
		}
		domain.groups.back().entries.push_back(&entry);
		entry.groups.push_back(static_cast<uint32>(domain.groups.size() - 1));
	}

	OptimizeGroups();
}

CBlockCache::ByteArray CBlockCache::TakeNewRecords()
{
	std::lock_guard lock(m_mutex);
	return std::exchange(m_newRecords, {});
}

bool CBlockCache::Fetch(const AOT_BLOCK_KEY& key, CMemoryFunction& function, uint32* linkOffsets)
{
	auto& domain = GetDomain(key.category);
	auto entryIterator = domain.entries.find(key);
	if(entryIterator == std::end(domain.entries)) return false;

	auto& entry = entryIterator->second;
	while(entry.preparedFunctions.empty() && (entry.nextGroup != entry.groups.size()))
	{
		PrepareGroup(domain.groups[entry.groups[entry.nextGroup++]]);
	}

	if(entry.preparedFunctions.empty())
	{
		function = CMemoryFunction(entry.module.data, entry.module.size);
	}
	else
	{
		function = std::move(entry.preparedFunctions.back());
		entry.preparedFunctions.pop_back();
	}
	std::copy(std::begin(entry.linkOffsets), std::end(entry.linkOffsets), linkOffsets);

	entry.usedInstances++;
	if(entry.usedInstances > entry.recordedInstances)
	{
		entry.recordedInstances = entry.usedInstances;
		AppendRecord(RECORD{key}, nullptr);
	}
	return true;
}

bool CBlockCache::Contains(const AOT_BLOCK_KEY& key)
{
	return GetDomain(key.category).entries.count(key) != 0;
}

void CBlockCache::StoreRepeated(const AOT_BLOCK_KEY& key)
{
	GetDomain(key.category).entries.at(key).recordedInstances++;
	AppendRecord(RECORD{key}, nullptr);
}

void CBlockCache::Store(const AOT_BLOCK_KEY& key, const CMemoryFunction::MODULE& module, const uint32* linkOffsets)
{
	auto& domain = GetDomain(key.category);
	const auto& storedModule = domain.modules.emplace_back(module.data, module.data + module.size);

	auto& entry = domain.entries[key];
	assert(entry.module.size == 0);
	entry.module = {storedModule.data(), storedModule.size()};
	std::copy(linkOffsets, linkOffsets + LINK_SLOT_MAX, entry.linkOffsets);
	entry.recordedInstances = 1;
	entry.usedInstances = 1;

	RECORD record = {key};
	std::copy(linkOffsets, linkOffsets + LINK_SLOT_MAX, record.linkOffsets);
	record.moduleSize = static_cast<uint32>(module.size);
	AppendRecord(record, module.data);
}

void CBlockCache::ResetDomain(uint32 domainId)
{
	auto& domain = GetDomain(domainId);
	for(auto& [key, entry] : domain.entries)
	{
		entry.usedInstances = 0;
		entry.nextGroup = 0;
		entry.preparedFunctions.clear();
	}
	for(auto& group : domain.groups)
	{
		group.prepared = false;
	}
}

CBlockCache::DOMAIN& CBlockCache::GetDomain(uint32 domainId)
{
	std::lock_guard lock(m_mutex);
	return m_domains[domainId];
}

std::vector<CMemoryFunction::MODULE> CBlockCache::GetModules(const GROUP& group)
{
	std::vector<CMemoryFunction::MODULE> modules;
	for(const auto* entry : group.entries)
	{
		modules.push_back(entry->module);
	}
	return modules;
}

void CBlockCache::OptimizeGroups()
{
	std::vector<std::vector<CMemoryFunction::MODULE>> groups;
	for(const auto& [domainId, domain] : m_domains)
	{
		for(const auto& group : domain.groups)
		{
			groups.push_back(GetModules(group));
		}
	}
	std::thread([groups = std::move(groups)]() {
		for(const auto& modules : groups)
		{
			CMemoryFunction::Optimize(modules);
		}
	}).detach();
}

void CBlockCache::PrepareGroup(GROUP& group)
{
	if(group.prepared) return;
	group.prepared = true;

	auto functions = CMemoryFunction::CreateInstances(GetModules(group));
	for(uint32 i = 0; i < functions.size(); i++)
	{
		group.entries[i]->preparedFunctions.push_back(std::move(functions[i]));
	}
}

void CBlockCache::AppendRecord(const RECORD& record, const uint8* module)
{
	std::lock_guard lock(m_mutex);
	auto recordBytes = reinterpret_cast<const uint8*>(&record);
	m_newRecords.insert(m_newRecords.end(), recordBytes, recordBytes + sizeof(record));
	m_newRecords.insert(m_newRecords.end(), module, module + record.moduleSize);
}
