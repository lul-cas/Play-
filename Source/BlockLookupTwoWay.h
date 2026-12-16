#pragma once

#include <algorithm>
#include "Types.h"
#include "BasicBlock.h"

class BlockLookupTwoWay
{
public:
	typedef CBasicBlock* BlockType;

	BlockLookupTwoWay(BlockType emptyBlock, uint32 maxAddress)
	    : m_emptyBlock(emptyBlock)
	{
		m_subTableCount = (maxAddress + SUBTABLE_MASK) / SUBTABLE_SIZE;
		assert(m_subTableCount != 0);
		m_blockTable = new BlockType*[m_subTableCount];
		m_emptySubTable = CreateSubTable();
		std::fill(m_blockTable, m_blockTable + m_subTableCount, m_emptySubTable);
	}

	~BlockLookupTwoWay()
	{
		Clear();
		delete[] m_emptySubTable;
		delete[] m_blockTable;
	}

	void* GetTable() const
	{
		return m_blockTable;
	}

	void Clear()
	{
		for(unsigned int i = 0; i < m_subTableCount; i++)
		{
			auto subTable = m_blockTable[i];
			if(subTable != m_emptySubTable)
			{
				delete[] subTable;
				m_blockTable[i] = m_emptySubTable;
			}
		}
	}

	void AddBlock(BlockType block)
	{
		uint32 address = block->GetBeginAddress();
		uint32 hiAddress = address >> SUBTABLE_BITS;
		uint32 loAddress = address & SUBTABLE_MASK;
		assert(hiAddress < m_subTableCount);
		auto& subTable = m_blockTable[hiAddress];
		if(subTable == m_emptySubTable)
		{
			subTable = CreateSubTable();
		}
		assert(subTable[loAddress / INSTRUCTION_SIZE] == m_emptyBlock);
		subTable[loAddress / INSTRUCTION_SIZE] = block;
	}

	void DeleteBlock(BlockType block)
	{
		uint32 address = block->GetBeginAddress();
		uint32 hiAddress = address >> SUBTABLE_BITS;
		uint32 loAddress = address & SUBTABLE_MASK;
		assert(hiAddress < m_subTableCount);
		auto& subTable = m_blockTable[hiAddress];
		assert(subTable != m_emptySubTable);
		assert(subTable[loAddress / INSTRUCTION_SIZE] != m_emptyBlock);
		subTable[loAddress / INSTRUCTION_SIZE] = m_emptyBlock;
	}

	BlockType FindBlockAt(uint32 address) const
	{
		uint32 hiAddress = address >> SUBTABLE_BITS;
		uint32 loAddress = address & SUBTABLE_MASK;
		assert(hiAddress < m_subTableCount);
		auto& subTable = m_blockTable[hiAddress];
		auto result = subTable[loAddress / INSTRUCTION_SIZE];
		return result;
	}

	enum
	{
		SUBTABLE_BITS = 16,
		SUBTABLE_SIZE = (1 << SUBTABLE_BITS),
		SUBTABLE_MASK = (SUBTABLE_SIZE - 1),
		INSTRUCTION_SIZE = 4,
	};

private:
	BlockType* CreateSubTable() const
	{
		const uint32 subTableSize = SUBTABLE_SIZE / INSTRUCTION_SIZE;
		auto subTable = new BlockType[subTableSize];
		std::fill(subTable, subTable + subTableSize, m_emptyBlock);
		return subTable;
	}

	BlockType m_emptyBlock = nullptr;
	BlockType** m_blockTable = nullptr;
	BlockType* m_emptySubTable = nullptr;
	uint32 m_subTableCount = 0;
};
