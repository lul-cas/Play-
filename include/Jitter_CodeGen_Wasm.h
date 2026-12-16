#pragma once

#include <stack>
#include "Jitter_CodeGen.h"
#include "MemStream.h"

class CWasmModuleBuilder;

namespace Jitter
{
	class CWasmFunctionRegistry
	{
	public:
		struct WASM_FUNCTION_INFO
		{
			int32 id = 0;
			std::string signature;
			uint32 signatureIndex = 0;
		};

		static void RegisterFunction(uintptr_t, const char*);
		static const WASM_FUNCTION_INFO* FindFunction(uintptr_t);
		static void AddSignatures(CWasmModuleBuilder&);

	private:
		static std::vector<std::string> m_signatures;
		static std::map<uintptr_t, WASM_FUNCTION_INFO> m_functions;
	};

	class CCodeGen_Wasm : public CCodeGen
	{
	public:
		CCodeGen_Wasm();

		void GenerateCode(const StatementList&, unsigned int) override;
		void SetStream(Framework::CStream*) override;
		void RegisterExternalSymbols(CObjectFile*) const override;

		unsigned int GetAvailableRegisterCount() const override;
		unsigned int GetAvailableMdRegisterCount() const override;
		bool Has128BitsCallOperands() const override;
		bool CanHold128BitsReturnValueInRegisters() const override;
		bool SupportsExternalJumps() const override;
		bool SupportsCmpSelect() const override;
		bool SupportsPagedAccess() const override;
		bool SupportsIndirectJumps() const override;
		uint32 GetPointerSize() const override;

	private:
		enum LABEL_FLOW
		{
			LABEL_FLOW_BLOCK,
			LABEL_FLOW_IF,
			LABEL_FLOW_ELSE,
			LABEL_FLOW_ENDIF,
			LABEL_FLOW_LOOP,
		};

		typedef void (CCodeGen_Wasm::*ConstCodeEmitterType)(const STATEMENT&);

		typedef std::function<void(void)> ParamEmitterFunction;
		typedef std::stack<ParamEmitterFunction> ParamStack;

		struct CONSTMATCHER
		{
			OPERATION op;
			MATCHTYPE dstType;
			MATCHTYPE src1Type;
			MATCHTYPE src2Type;
			MATCHTYPE src3Type;
			ConstCodeEmitterType emitter;
		};

		static CONSTMATCHER g_constMatchers[];
		static CONSTMATCHER g_64ConstMatchers[];
		static CONSTMATCHER g_fpuConstMatchers[];
		static CONSTMATCHER g_mdConstMatchers[];

		void BuildLabelFlows(const StatementList&);
		void PrepareLocalVars(const StatementList&);

		uint32 GetTemporaryLocation(CSymbol*) const;

		void EmitFunctionCall(const CWasmFunctionRegistry::WASM_FUNCTION_INFO*);
		void EmitTailCall();
		void AddBranchHint(BRANCH_HINT);

		void PushPagedAddress(CSymbol*);
		void BeginPagedAccess(CSymbol*, const PAGED_ACCESS&, uint8);
		void WritePagedMemArg(CSymbol*, const PAGED_ACCESS&, uint8);
		void PushScratchAddress(const PAGED_ACCESS&);

		void PushContext();

		void WriteRelativeMemArg(CSymbol*, uint8);
		void PushRelative(CSymbol*);

		void PushTemporary(CSymbol*);
		void PullTemporary(CSymbol*);

		void PushRelativeRef(CSymbol*);

		void PushTemporaryRef(CSymbol*);
		void PullTemporaryRef(CSymbol*);

		void PushRelative64(CSymbol*);

		void PushTemporary64(CSymbol*);
		void PullTemporary64(CSymbol*);

		void PushRelativeFp32(CSymbol*);

		void PushTemporaryFp32(CSymbol*);
		void PullTemporaryFp32(CSymbol*);

		void PushRelative128(CSymbol*);

		void PushTemporary128(CSymbol*);
		void PullTemporary128(CSymbol*);

		void PrepareSymbolUse(CSymbol*);
		void PrepareSymbolDef(CSymbol*);
		void CommitSymbol(CSymbol*);

		void MdBlendValues(uint8);

		void MarkLabel(const STATEMENT&);

		void Emit_Nop(const STATEMENT&);
		void Emit_LoadPaged(const STATEMENT&);
		void Emit_StorePaged(const STATEMENT&);
		void Emit_ExternJmpIndirect(const STATEMENT&);
		void Emit_Break(const STATEMENT&);

		void Emit_Mov_VarAny(const STATEMENT&);

		void Emit_RelToRef_VarCst(const STATEMENT&);

		void Emit_AddRef_AnyAnyAny(const STATEMENT&);
		void Emit_IsRefNull_VarVar(const STATEMENT&);

		template <uint32>
		void Emit_Generic_Binary_MemAnyAny(const STATEMENT&);

		template <uint8, uint8>
		void Emit_Generic_LoadFromRef_MemVar(const STATEMENT&);

		template <uint8, uint8>
		void Emit_Generic_LoadFromRef_MemVarAny(const STATEMENT&);

		template <uint8, uint8>
		void Emit_Generic_StoreAtRef_VarAny(const STATEMENT&);

		template <uint8, uint8>
		void Emit_Generic_StoreAtRef_VarAnyAny(const STATEMENT&);

		void Emit_LoadFromRef_VarVar(const STATEMENT&);
		void Emit_LoadFromRef_VarVarAny(const STATEMENT&);

		void Emit_StoreAtRef_VarAny(const STATEMENT&);
		void Emit_StoreAtRef_VarAnyAny(const STATEMENT&);

		void Emit_Param_Ctx(const STATEMENT&);
		void Emit_Param_Any(const STATEMENT&);

		void Emit_Call(const STATEMENT&);
		void Emit_RetVal_Tmp(const STATEMENT&);

		void Emit_ExternJmp(const STATEMENT&);
		void Emit_ExternJmpDynamic(const STATEMENT&);

		void Emit_Jmp(const STATEMENT&);
		void Emit_CondJmp_AnyAny(const STATEMENT&);

		void Emit_Cmp_AnyAnyAny(const STATEMENT&);

		void Emit_Select_VarVarAnyAny(const STATEMENT&);

		void Emit_Not_AnyAny(const STATEMENT&);
		void Emit_Lzc_AnyAny(const STATEMENT&);

		template <uint32>
		void Emit_Alu64_MemAnyAny(const STATEMENT&);
		template <uint32>
		void Emit_Shift64_MemAnyAny(const STATEMENT&);

		void Emit_Mov64_MemAny(const STATEMENT&);
		void Emit_Cmp64_MemAnyAny(const STATEMENT&);

		void Emit_RetVal_Tmp64(const STATEMENT&);

		//MUL
		template <bool>
		void Emit_Mul_Tmp64AnyAny(const STATEMENT&);

		//DIV
		template <bool>
		void Emit_Div_Tmp64AnyAny(const STATEMENT&);

		void Emit_ExtLow64VarMem64(const STATEMENT&);
		void Emit_ExtHigh64VarMem64(const STATEMENT&);
		void Emit_MergeTo64_Mem64AnyAny(const STATEMENT&);

		//FPU
		template <uint32>
		void Emit_Fpu_MemMem(const STATEMENT&);
		template <uint32>
		void Emit_Fpu_MemMemMem(const STATEMENT&);
		void Emit_Fp_Cmp_AnyMemMem(const STATEMENT&);
		void Emit_Fp_Rcpl_MemMem(const STATEMENT&);
		void Emit_Fp_Rsqrt_MemMem(const STATEMENT&);
		void Emit_Fp_Clamp_MemMem(const STATEMENT&);
		void Emit_Fp_ToSingleI32_MemMem(const STATEMENT&);
		void Emit_Fp_ToInt32TruncS_MemMem(const STATEMENT&);
		void Emit_Fp_LdCst_TmpCst(const STATEMENT&);
		void Emit_Fp_SetRoundingMode_Cst(const STATEMENT&);

		//MD
		template <uint32>
		void Emit_Md_MemMem(const STATEMENT&);
		template <uint32>
		void Emit_Md_MemMemMem(const STATEMENT&);
		template <uint32>
		void Emit_Md_Shift_MemMemCst(const STATEMENT&);
		template <const uint8*>
		void Emit_Md_Unpack_MemMemMemRev(const STATEMENT&);
		void Emit_Md_Mov_MemMem(const STATEMENT&);
		void Emit_Md_AddSSW_MemMemMem(const STATEMENT&);
		void Emit_Md_AddUSW_MemMemMem(const STATEMENT&);
		void Emit_Md_SubSSW_MemMemMem(const STATEMENT&);
		void Emit_Md_SubUSW_MemMemMem(const STATEMENT&);
		void Emit_Md_ClampS_MemMem(const STATEMENT&);
		void Emit_Md_MakeClip_MemMemMemMem(const STATEMENT&);
		void Emit_Md_MakeSz_MemMem(const STATEMENT&);
		void Emit_Md_LoadFromRef_MemMem(const STATEMENT&);
		void Emit_Md_LoadFromRef_MemMemAny(const STATEMENT&);
		void Emit_Md_StoreAtRef_MemMem(const STATEMENT&);
		void Emit_Md_StoreAtRef_MemAnyMem(const STATEMENT&);
		void Emit_Md_LoadFromRefMasked_MemMemAnyMem(const STATEMENT&);
		void Emit_Md_StoreAtRefMasked_MemAnyMem(const STATEMENT&);
		void Emit_Md_MovMasked_MemMemMem(const STATEMENT&);
		void Emit_Md_ExpandW_MemAny(const STATEMENT&);
		void Emit_Md_ExpandW_MemMemCst(const STATEMENT&);
		void Emit_Md_BitSelect_MemMemMemMem(const STATEMENT&);
		void Emit_Md_Srl256_MemMemVar(const STATEMENT&);
		void Emit_Md_Srl256_MemMemCst(const STATEMENT&);
		void Emit_MergeTo256_MemMemMem(const STATEMENT&);

		typedef std::pair<SYM_TYPE, uint32> TemporaryInstance;

		Framework::CStream* m_stream = nullptr;
		Framework::CMemStream m_functionStream;
		std::map<uint32, LABEL_FLOW> m_labelFlows;
		std::vector<uint32> m_linkTargets;
		std::vector<uint32> m_linkReferences;
		std::vector<uint32> m_branchHints;
		BRANCH_HINT m_nextIfHint = BRANCH_HINT_NONE;
		uint32 m_pagedAddressLocal = -1;
		uint32 m_pageLocal = -1;
		std::map<TemporaryInstance, uint32> m_temporaryLocations;
		uint32 m_localI32Count = 0;
		uint32 m_localI64Count = 0;
		uint32 m_localF32Count = 0;
		uint32 m_localV128Count = 0;
		bool m_isInsideBlock = false;
		bool m_isInsideLoop = false;
		bool m_isReturnValueUsed = false;
		uint32 m_currentBlockDepth = 0;
		uint32 m_loopBlock = -1;
		ParamStack m_params;
	};
}
