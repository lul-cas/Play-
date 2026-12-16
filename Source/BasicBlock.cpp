#include "BasicBlock.h"
#include "BlockLookupTwoWay.h"
#include "MemStream.h"
#include "offsetof_def.h"
#include "MipsJitter.h"
#include "Jitter_CodeGenFactory.h"

#if defined(AOT_BUILD_CACHE) || defined(AOT_USE_CACHE)
#define AOT_ENABLED
#endif

#ifdef AOT_ENABLED

#include "xxhash.h"

#include "StdStream.h"
#include "StdStreamUtils.h"

#endif

#ifdef __EMSCRIPTEN__
#include "BlockCache.h"
#endif

#ifdef VTUNE_ENABLED
#include <jitprofiling.h>
#include "string_format.h"
#endif

#ifdef AOT_USE_CACHE

#pragma pack(push, 1)
struct AOT_BLOCK
{
	AOT_BLOCK_KEY key;
	void* fct;
};
#pragma pack(pop)

extern "C"
{
	extern AOT_BLOCK _aot_firstBlock;
	extern uint32 _aot_blockCount;
}

#endif

#define INVALID_LINK_SLOT (~0U)

#ifdef BLOCK_TRACE

static CBasicBlock::TraceHandler g_traceHandler;

void CBasicBlock::SetTraceHandler(TraceHandler traceHandler)
{
	g_traceHandler = std::move(traceHandler);
}

#endif

CBasicBlock::CBasicBlock(CMIPS& context, uint32 begin, uint32 end, BLOCK_CATEGORY category)
    : m_begin(begin)
    , m_end(end)
    , m_category(category)
    , m_context(context)
#ifdef AOT_USE_CACHE
    , m_function(nullptr)
#endif
{
	assert(m_end >= m_begin);
	for(uint32 i = 0; i < LINK_SLOT_MAX; i++)
	{
#ifdef _DEBUG
		m_linkBlock[i] = nullptr;
#endif
		m_linkBlockTrampolineOffset[i] = INVALID_LINK_SLOT;
	}
}

#ifdef AOT_BUILD_CACHE

Framework::CStdStream* CBasicBlock::m_aotBlockOutputStream(nullptr);
std::mutex CBasicBlock::m_aotBlockOutputStreamMutex;

void CBasicBlock::SetAotBlockOutputStream(Framework::CStdStream* outputStream)
{
	assert(m_aotBlockOutputStream == nullptr || outputStream == nullptr);
	m_aotBlockOutputStream = outputStream;
}

#endif

Framework::CMemStream CBasicBlock::GenerateCode()
{
	static thread_local CMipsJitter* jitter = nullptr;
	if(jitter == nullptr)
	{
		Jitter::CCodeGen* codeGen = Jitter::CreateCodeGen();
		jitter = new CMipsJitter(codeGen);
	}

	Framework::CMemStream stream;
	jitter->GetCodeGen()->SetExternalSymbolReferencedHandler([&](auto symbol, auto offset, auto refType) { this->HandleExternalFunctionReference(symbol, offset, refType); });
	jitter->SetStream(&stream);
	jitter->Begin();
	CompileRange(jitter);
	jitter->End();
	return stream;
}

void CBasicBlock::CompileToCache(const AOT_BLOCK_KEY& key)
{
#ifdef __EMSCRIPTEN__
	auto& blockCache = CBlockCache::GetInstance();
	if(blockCache.Contains(key))
	{
		blockCache.StoreRepeated(key);
		return;
	}
	auto stream = GenerateCode();
	blockCache.Store(key, {stream.GetBuffer(), stream.GetSize()}, m_linkBlockTrampolineOffset);
#endif
}

void CBasicBlock::Compile()
{
#ifndef AOT_USE_CACHE

	auto stream = GenerateCode();
	m_function = CMemoryFunction(stream.GetBuffer(), stream.GetSize());

#ifdef VTUNE_ENABLED
	if(iJIT_IsProfilingActive() == iJIT_SAMPLING_ON)
	{
		iJIT_Method_Load jmethod = {};
		jmethod.method_id = iJIT_GetNewMethodID();
		jmethod.class_file_name = "";
		jmethod.source_file_name = __FILE__;

		jmethod.method_load_address = m_function.GetCode();
		jmethod.method_size = m_function.GetSize();
		jmethod.line_number_size = 0;

		auto functionName = string_format("BasicBlock_0x%08X_0x%08X", m_begin, m_end);

		jmethod.method_name = const_cast<char*>(functionName.c_str());
		iJIT_NotifyEvent(iJVM_EVENT_TYPE_METHOD_LOAD_FINISHED, reinterpret_cast<void*>(&jmethod));
	}
#endif

#endif

#ifdef AOT_ENABLED

	size_t blockSize = ((m_end - m_begin) / 4) + 1;
	size_t blockSizeByte = blockSize * 4;
	auto blockData = new uint32[blockSize];

	if(!IsEmpty())
	{
		for(uint32 i = 0; i < blockSize; i++)
		{
			blockData[i] = m_context.m_pMemoryMap->GetInstruction(m_begin + (i * 4));
		}
	}
	else
	{
		//The empty block has no data per se
		assert(blockSize == 1);
		blockData[0] = ~0;
	}

	auto xxHash = XXH3_128bits(blockData, blockSizeByte);
	uint128 hash;
	memcpy(&hash, &xxHash, sizeof(xxHash));

#endif

#ifdef AOT_USE_CACHE

	AOT_BLOCK* blocksBegin = &_aot_firstBlock;
	AOT_BLOCK* blocksEnd = blocksBegin + _aot_blockCount;

	AOT_BLOCK blockRef = {{m_category, hash, blockSizeByte}, nullptr};

	static const auto blockComparer =
	    [](const AOT_BLOCK& item1, const AOT_BLOCK& item2) {
		    return item1.key < item2.key;
	    };

	//	assert(std::is_sorted(blocksBegin, blocksEnd, blockComparer));

	bool blockExists = std::binary_search(blocksBegin, blocksEnd, blockRef, blockComparer);
	auto blockIterator = std::lower_bound(blocksBegin, blocksEnd, blockRef, blockComparer);

	assert(blockExists);
	assert(blockIterator != blocksEnd);
	assert(blockIterator->key.hash == hash);
	assert(blockIterator->key.size == blockSizeByte);

	m_function = reinterpret_cast<void (*)(void*)>(blockIterator->fct);

#endif

#ifdef AOT_BUILD_CACHE
	if(m_aotBlockOutputStream)
	{
		std::lock_guard<std::mutex> lock(m_aotBlockOutputStreamMutex);

		m_aotBlockOutputStream->Write32(m_category);
		m_aotBlockOutputStream->Write(&hash, sizeof(hash));
		m_aotBlockOutputStream->Write32(blockSizeByte);
		m_aotBlockOutputStream->Write(blockData, blockSizeByte);
	}
#endif
}

void CBasicBlock::AddBlockCompileHints(uint32 compileHints)
{
	m_blockCompileHints |= compileHints;
}

void CBasicBlock::CompileRange(CMipsJitter* jitter)
{
	if(IsEmpty())
	{
		jitter->JumpTo(reinterpret_cast<void*>(&EmptyBlockHandler));
		return;
	}

	bool loopsOnItself = [&]() {
		if(m_begin == m_end)
		{
			return false;
		}
		uint32 branchInstAddr = m_end - 4;
		uint32 inst = m_context.m_pMemoryMap->GetInstruction(branchInstAddr);
		if(m_context.m_pArch->IsInstructionBranch(&m_context, branchInstAddr, inst) != MIPS_BRANCH_NORMAL)
		{
			return false;
		}
		uint32 target = m_context.m_pArch->GetInstructionEffectiveAddress(&m_context, branchInstAddr, inst);
		if(target == MIPS_INVALID_PC)
		{
			return false;
		}
		return target == m_begin;
	}();

	m_context.m_pArch->SetCompileHints(m_blockCompileHints);

	jitter->SetUsesPagedAccess(jitter->GetCodeGen()->SupportsPagedAccess() && CanUsePagedAccess());

	CompileProlog(jitter);
	jitter->MarkFirstBlockLabel();

	for(uint32 address = m_begin; address <= m_end; address += 4)
	{
		m_context.m_pArch->CompileInstruction(
		    address,
		    jitter,
		    &m_context, address - m_begin);
		//Sanity check
		assert(jitter->IsStackEmpty());
	}

	jitter->MarkLastBlockLabel();
	CompileEpilog(jitter, loopsOnItself);
}

void CBasicBlock::CompileProlog(CMipsJitter* jitter)
{
#ifdef DEBUGGER_INCLUDED
	if(HasBreakpoint())
	{
		jitter->PushCtx();
		jitter->Call(reinterpret_cast<void*>(&BreakpointFilter), 1, Jitter::CJitter::RETURN_VALUE_32);

		jitter->PushCst(0);
		jitter->BeginIf(Jitter::CONDITION_EQ);
		{
			jitter->JumpTo(reinterpret_cast<void*>(&BreakpointHandler));
		}
		jitter->EndIf();
	}
#endif
}

void CBasicBlock::CompileEpilog(CMipsJitter* jitter, bool loopsOnItself)
{
	jitter->PushRel(offsetof(CMIPS, m_State.cycleQuota));
	jitter->PushCst(((m_end - m_begin) / 4) + 1);
	jitter->Sub();
	jitter->PullRel(offsetof(CMIPS, m_State.cycleQuota));

	auto branchType = GetBranchType();
	if(branchType != BRANCH_TYPE_OTHER)
	{
		CompileBranchExit(jitter, branchType, loopsOnItself);
	}
	else
	{
		jitter->PushCst(MIPS_INVALID_PC);
		jitter->PushRel(offsetof(CMIPS, m_State.nDelayedJumpAddr));
		jitter->BeginIf(Jitter::CONDITION_NE);
		{
			CompileBranchExit(jitter, branchType, loopsOnItself);
		}
		jitter->Else();
		{
			CompileNextExit(jitter);
		}
		jitter->EndIf();
	}

	jitter->PushRel(offsetof(CMIPS, m_State.cycleQuota));
	jitter->PushCst(0);
	jitter->BeginIf(Jitter::CONDITION_LE);
	{
		jitter->PushRel(offsetof(CMIPS, m_State.nHasException));
		jitter->PushCst(MIPS_EXCEPTION_STATUS_QUOTADONE);
		jitter->Or();
		jitter->PullRel(offsetof(CMIPS, m_State.nHasException));
	}
	jitter->EndIf();
}

static void BeginIfCanContinue(CMipsJitter* jitter)
{
	jitter->PushRel(offsetof(CMIPS, m_State.cycleQuota));
	jitter->PushCst(0);
	jitter->Cmp(Jitter::CONDITION_LE);
	jitter->PushRel(offsetof(CMIPS, m_State.nHasException));
	jitter->Or();

	jitter->PushCst(0);
	jitter->BeginIf(Jitter::CONDITION_EQ, Jitter::BRANCH_HINT_LIKELY);
}

void CBasicBlock::CompileBranchExit(CMipsJitter* jitter, BRANCH_TYPE branchType, bool loopsOnItself)
{
	jitter->PushRel(offsetof(CMIPS, m_State.nDelayedJumpAddr));
	jitter->PullRel(offsetof(CMIPS, m_State.nPC));

	jitter->PushCst(MIPS_INVALID_PC);
	jitter->PullRel(offsetof(CMIPS, m_State.nDelayedJumpAddr));

	if(loopsOnItself)
	{
		BeginIfCanContinue(jitter);
		{
			jitter->Goto(jitter->GetFirstBlockLabel());
		}
		jitter->EndIf();
		return;
	}

#if !defined(AOT_BUILD_CACHE) && !defined(BLOCK_TRACE)
	if(branchType == BRANCH_TYPE_INDIRECT)
	{
		if(!jitter->GetCodeGen()->SupportsIndirectJumps() || !m_context.m_blockLookup) return;
		BeginIfCanContinue(jitter);
		{
			CompileIndirectJump(jitter);
		}
		jitter->EndIf();
	}
	else if(jitter->GetCodeGen()->SupportsExternalJumps())
	{
		BeginIfCanContinue(jitter);
		{
			jitter->JumpToDynamic(reinterpret_cast<void*>(&BranchBlockTrampoline));
		}
		jitter->EndIf();
	}
#endif
}

void CBasicBlock::CompileNextExit(CMipsJitter* jitter)
{
	jitter->PushRel(offsetof(CMIPS, m_State.nPC));
	jitter->PushCst(m_end - m_begin + 4);
	jitter->Add();
	jitter->PullRel(offsetof(CMIPS, m_State.nPC));

#if !defined(AOT_BUILD_CACHE) && !defined(BLOCK_TRACE)
	if(jitter->GetCodeGen()->SupportsExternalJumps())
	{
		BeginIfCanContinue(jitter);
		{
			jitter->JumpToDynamic(reinterpret_cast<void*>(&NextBlockTrampoline));
		}
		jitter->EndIf();
	}
#endif
}

void CBasicBlock::CompileIndirectJump(CMipsJitter* jitter)
{
	jitter->PushRelRef(offsetof(CMIPS, m_blockLookup));

	jitter->PushRel(offsetof(CMIPS, m_State.nPC));
	jitter->PushCst(m_context.m_blockLookupMask);
	jitter->And();
	jitter->Srl(BlockLookupTwoWay::SUBTABLE_BITS);
	jitter->LoadRefFromRefIdx();

	jitter->PushRel(offsetof(CMIPS, m_State.nPC));
	jitter->PushCst(BlockLookupTwoWay::SUBTABLE_MASK);
	jitter->And();
	jitter->Srl(2);
	jitter->LoadRefFromRefIdx();

	jitter->PushCst(offsetof(CBasicBlock, m_function) + CMemoryFunction::GetCodeOffset());
	jitter->AddRef();
	jitter->LoadRefFromRef();

	jitter->JumpToRef();
}

CBasicBlock::BRANCH_TYPE CBasicBlock::GetBranchType() const
{
	if((m_category != BLOCK_CATEGORY_PS2_EE) && (m_category != BLOCK_CATEGORY_PS2_IOP)) return BRANCH_TYPE_OTHER;

	const auto isBranch =
	    [&](uint32 address) {
		    uint32 opcode = m_context.m_pMemoryMap->GetInstruction(address);
		    return m_context.m_pArch->IsInstructionBranch(&m_context, address, opcode) == MIPS_BRANCH_NORMAL;
	    };
	uint32 branchAddress = m_end;
	if((m_begin != m_end) && isBranch(m_end - 4))
	{
		branchAddress = m_end - 4;
	}
	else if(!isBranch(m_end))
	{
		return BRANCH_TYPE_OTHER;
	}

	uint32 opcode = m_context.m_pMemoryMap->GetInstruction(branchAddress);
	uint32 operation = opcode >> 26;
	uint32 rs = (opcode >> 21) & 0x1F;
	uint32 rt = (opcode >> 16) & 0x1F;
	if((operation == 0x02) || (operation == 0x03)) return BRANCH_TYPE_ALWAYS;
	if((operation == 0x04) && (rs == rt)) return BRANCH_TYPE_ALWAYS;
	if(operation == 0x00) return BRANCH_TYPE_INDIRECT;
	return BRANCH_TYPE_OTHER;
}

bool CBasicBlock::CanUsePagedAccess() const
{
	if((m_category != BLOCK_CATEGORY_PS2_EE) && (m_category != BLOCK_CATEGORY_PS2_IOP)) return false;
	for(uint32 address = m_begin; address <= m_end; address += 4)
	{
		uint32 operation = m_context.m_pMemoryMap->GetInstruction(address) >> 26;
		if(operation == 0x10) return false;
	}
	return true;
}

void CBasicBlock::Execute()
{
#ifdef BLOCK_TRACE
	bool mustTrace = g_traceHandler && !IsEmpty();
	if(mustTrace) g_traceHandler(m_context, *this, TRACE_POINT_BEFORE);
#endif

	m_function(&m_context);

#ifdef BLOCK_TRACE
	if(mustTrace) g_traceHandler(m_context, *this, TRACE_POINT_AFTER);
#endif

	assert(m_context.m_State.nGPR[0].nV0 == 0);
	assert(m_context.m_State.nGPR[0].nV1 == 0);
	assert(m_context.m_State.nGPR[0].nV2 == 0);
	assert(m_context.m_State.nGPR[0].nV3 == 0);
	assert((m_context.m_State.nPC & 3) == 0);
	assert(m_context.m_State.nCOP2[0].nV0 == 0x00000000);
	assert(m_context.m_State.nCOP2[0].nV1 == 0x00000000);
	assert(m_context.m_State.nCOP2[0].nV2 == 0x00000000);
	assert(m_context.m_State.nCOP2[0].nV3 == 0x3F800000);
	assert(m_context.m_State.nCOP2VI[0] == 0);
}

uint32 CBasicBlock::GetBeginAddress() const
{
	return m_begin;
}

uint32 CBasicBlock::GetEndAddress() const
{
	return m_end;
}

bool CBasicBlock::IsCompiled() const
{
#ifndef AOT_USE_CACHE
	return !m_function.IsEmpty();
#else
	return (m_function != nullptr);
#endif
}

bool CBasicBlock::IsEmpty() const
{
	return (m_begin == MIPS_INVALID_PC) &&
	       (m_end == MIPS_INVALID_PC);
}

uint32 CBasicBlock::GetRecycleCount() const
{
	return m_recycleCount;
}

void CBasicBlock::SetRecycleCount(uint32 recycleCount)
{
	m_recycleCount = recycleCount;
}

bool CBasicBlock::HasLinkSlot(LINK_SLOT linkSlot) const
{
	return m_linkBlockTrampolineOffset[linkSlot] != INVALID_LINK_SLOT;
}

BlockOutLinkPointer CBasicBlock::GetOutLink(LINK_SLOT linkSlot) const
{
	assert(linkSlot < LINK_SLOT_MAX);
	return m_outLinks[linkSlot];
}

void CBasicBlock::SetOutLink(LINK_SLOT linkSlot, BlockOutLinkPointer link)
{
	assert(linkSlot < LINK_SLOT_MAX);
	m_outLinks[linkSlot] = link;
}

void CBasicBlock::LinkBlock(LINK_SLOT linkSlot, CBasicBlock* otherBlock)
{
#if !defined(AOT_ENABLED) && !defined(BLOCK_TRACE)
	if(!HasLinkSlot(linkSlot)) return;
	assert(!IsEmpty());
	assert(!otherBlock->IsEmpty());
	assert(linkSlot < LINK_SLOT_MAX);
#ifdef _DEBUG
	assert(m_linkBlock[linkSlot] == nullptr);
	m_linkBlock[linkSlot] = otherBlock;
#endif
	auto patchValue = reinterpret_cast<uintptr_t>(otherBlock->m_function.GetCode());
	auto code = reinterpret_cast<uint8*>(m_function.GetPatchBase());
	m_function.BeginModify();
	*reinterpret_cast<uintptr_t*>(code + m_linkBlockTrampolineOffset[linkSlot]) = patchValue;
	m_function.EndModify();
#endif //!AOT_ENABLED && !BLOCK_TRACE
}

void CBasicBlock::UnlinkBlock(LINK_SLOT linkSlot)
{
#if !defined(AOT_ENABLED) && !defined(BLOCK_TRACE)
	if(!HasLinkSlot(linkSlot)) return;
	assert(!IsEmpty());
	assert(linkSlot < LINK_SLOT_MAX);
#ifdef _DEBUG
	assert(m_linkBlock[linkSlot] != nullptr);
	m_linkBlock[linkSlot] = nullptr;
#endif
	ResetLink(linkSlot);
#endif //!AOT_ENABLED && !BLOCK_TRACE
}

void CBasicBlock::ResetLink(LINK_SLOT linkSlot)
{
#if !defined(AOT_ENABLED) && !defined(BLOCK_TRACE)
	if(!HasLinkSlot(linkSlot)) return;
	auto patchValue = (linkSlot == LINK_SLOT_NEXT) ? reinterpret_cast<uintptr_t>(&NextBlockTrampoline) : reinterpret_cast<uintptr_t>(&BranchBlockTrampoline);
	auto code = reinterpret_cast<uint8*>(m_function.GetPatchBase());
	m_function.BeginModify();
	*reinterpret_cast<uintptr_t*>(code + m_linkBlockTrampolineOffset[linkSlot]) = patchValue;
	m_function.EndModify();
#endif //!AOT_ENABLED && !BLOCK_TRACE
}

void CBasicBlock::HandleExternalFunctionReference(uintptr_t symbol, uint32 offset, Jitter::CCodeGen::SYMBOL_REF_TYPE refType)
{
	if(symbol == reinterpret_cast<uintptr_t>(&NextBlockTrampoline))
	{
		assert(refType == Jitter::CCodeGen::SYMBOL_REF_TYPE::NATIVE_POINTER);
		assert(m_linkBlockTrampolineOffset[LINK_SLOT_NEXT] == INVALID_LINK_SLOT);
		m_linkBlockTrampolineOffset[LINK_SLOT_NEXT] = offset;
	}
	else if(symbol == reinterpret_cast<uintptr_t>(&BranchBlockTrampoline))
	{
		assert(refType == Jitter::CCodeGen::SYMBOL_REF_TYPE::NATIVE_POINTER);
		assert(m_linkBlockTrampolineOffset[LINK_SLOT_BRANCH] == INVALID_LINK_SLOT);
		m_linkBlockTrampolineOffset[LINK_SLOT_BRANCH] = offset;
	}
}

void CBasicBlock::CopyFunctionFrom(const std::shared_ptr<CBasicBlock>& other)
{
#ifndef AOT_USE_CACHE
	m_function = other->m_function.CreateInstance();
	std::copy(std::begin(other->m_linkBlockTrampolineOffset), std::end(other->m_linkBlockTrampolineOffset), m_linkBlockTrampolineOffset);
#ifdef _DEBUG
	std::copy(std::begin(other->m_linkBlock), std::end(other->m_linkBlock), m_linkBlock);
#endif
	if(
	    HasLinkSlot(LINK_SLOT_NEXT)
#ifdef _DEBUG
	    && m_linkBlock[LINK_SLOT_NEXT]
#endif
	)
	{
		UnlinkBlock(LINK_SLOT_NEXT);
	}
	if(
	    HasLinkSlot(LINK_SLOT_BRANCH)
#ifdef _DEBUG
	    && m_linkBlock[LINK_SLOT_BRANCH]
#endif
	)
	{
		UnlinkBlock(LINK_SLOT_BRANCH);
	}
#else
	m_function = basicBlock->m_function;
#endif
}

bool CBasicBlock::LoadCachedFunction(const AOT_BLOCK_KEY& key)
{
#ifdef __EMSCRIPTEN__
	if(!CBlockCache::GetInstance().Fetch(key, m_function, m_linkBlockTrampolineOffset)) return false;
	ResetLink(LINK_SLOT_NEXT);
	ResetLink(LINK_SLOT_BRANCH);
	return true;
#else
	return false;
#endif
}

void CBasicBlock::StoreCachedFunction(const AOT_BLOCK_KEY& key) const
{
#ifdef __EMSCRIPTEN__
	CBlockCache::GetInstance().Store(key, m_function.GetModule(), m_linkBlockTrampolineOffset);
#endif
}

#ifdef DEBUGGER_INCLUDED

bool CBasicBlock::HasBreakpoint() const
{
	return m_context.HasBreakpointInRange(GetBeginAddress(), GetEndAddress());
}

uint32 CBasicBlock::BreakpointFilter(CMIPS* context)
{
	return context->m_executor->FilterBreakpoint();
}

void CBasicBlock::BreakpointHandler(CMIPS* context)
{
	assert(context->m_State.nHasException == MIPS_EXCEPTION_NONE);
	context->m_State.nHasException = MIPS_EXCEPTION_BREAKPOINT;
}

#endif

void EmptyBlockHandler(CMIPS* context)
{
	context->m_emptyBlockHandler(context);
}

void NextBlockTrampoline(CMIPS* context)
{
}

void BranchBlockTrampoline(CMIPS* context)
{
}
