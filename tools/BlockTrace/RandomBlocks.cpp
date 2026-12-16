#include "RandomBlocks.h"
#include <cstring>
#include <memory>
#include <set>
#include "AlignedAlloc.h"
#include "COP_FPU.h"
#include "COP_SCU.h"
#include "GenericMipsExecutor.h"
#include "Ps2Const.h"
#include "ee/COP_VU.h"
#include "ee/MA_EE.h"
#include "ee/MA_VU.h"
#include "ee/VUShared.h"
#include "ee/VuExecutor.h"
#include "xxhash.h"

namespace
{
	constexpr uint32 MAX_INSTRUCTIONS = 12;

	class CRandom
	{
	public:
		CRandom(uint64 seed, FloatRange floatRange)
		    : m_state(seed * 2 + 1)
		    , m_floatRange(floatRange)
		{
		}

		uint32 Next()
		{
			m_state += 0x9E3779B97F4A7C15ULL;
			uint64 value = m_state;
			value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9ULL;
			value = (value ^ (value >> 27)) * 0x94D049BB133111EBULL;
			return static_cast<uint32>((value ^ (value >> 31)) >> 32);
		}

		uint32 Below(uint32 limit)
		{
			return Next() % limit;
		}

		uint32 Float()
		{
			while(true)
			{
				uint32 value = FloatCandidate();
				bool isFinite = (value & 0x7F800000) != 0x7F800000;
				if(isFinite || (m_floatRange == FloatRange::Any)) return value;
			}
		}

		uint32 Integer()
		{
			switch(Below(4))
			{
			case 0:
				return static_cast<uint32>(static_cast<int32>(Below(64)) - 32);
			case 1:
				return 1u << Below(32);
			default:
				return Next();
			}
		}

	private:
		uint32 FloatCandidate()
		{
			static const uint32 specialValues[] =
			    {
			        0x00000000, 0x80000000, 0x00000001, 0x807FFFFF, 0x00800000, 0x80800000,
			        0x3F800000, 0xBF800000, 0x7F7FFFFF, 0xFF7FFFFF, 0x7F800000, 0xFF800000,
			        0x7FFFFFFF, 0xFFFFFFFF, 0x7FC00000, 0x7F800001, 0x4F000000, 0xCF000000};
			bool useExtremeValues = (m_floatRange != FloatRange::Normal);
			uint32 selector = Below(8);
			if(useExtremeValues && selector < 3)
			{
				return specialValues[Below(sizeof(specialValues) / sizeof(specialValues[0]))];
			}
			if(useExtremeValues && selector == 3)
			{
				return Next();
			}
			return (Next() & 0x807FFFFF) | ((112 + Below(32)) << 23);
		}

		uint64 m_state = 0;
		FloatRange m_floatRange = FloatRange::Normal;
	};

	struct AlignedDeleter
	{
		void operator()(void* memory) const
		{
			framework_aligned_free(memory);
		}
	};
	typedef std::unique_ptr<uint8, AlignedDeleter> AlignedMemory;

	AlignedMemory AllocateMemory(size_t size)
	{
		auto memory = reinterpret_cast<uint8*>(framework_aligned_alloc(size, 0x1000));
		memset(memory, 0, size);
		return AlignedMemory(memory);
	}

	template <typename Type>
	struct AlignedObject
	{
		template <typename... Args>
		AlignedObject(Args&&... args)
		    : memory(AllocateMemory(sizeof(Type)))
		    , object(new(memory.get()) Type(std::forward<Args>(args)...))
		{
		}

		~AlignedObject()
		{
			object->~Type();
		}

		AlignedMemory memory;
		Type* object = nullptr;
	};

	void FillWithFloats(CRandom& random, uint8* memory, uint32 size)
	{
		auto words = reinterpret_cast<uint32*>(memory);
		for(uint32 i = 0; i < size / sizeof(uint32); i++)
		{
			words[i] = random.Float();
		}
	}

	void RandomizeVuState(CRandom& random, MIPSSTATE& state)
	{
		state.nCOP2[0].nV3 = 0x3F800000;
		for(uint32 i = 1; i < 32; i++)
		{
			for(auto& element : state.nCOP2[i].nV)
			{
				element = random.Float();
			}
		}
		for(auto& element : state.nCOP2A.nV)
		{
			element = random.Float();
		}
		for(uint32 i = 1; i < 16; i++)
		{
			state.nCOP2VI[i] = random.Integer() & 0xFFFF;
		}
		state.nCOP2Q = random.Float();
		state.nCOP2I = random.Float();
		state.nCOP2P = random.Float();
		state.nCOP2R = 0x3F800000 | (random.Next() & 0x7FFFFF);
	}

	void ExecuteBlock(CTraceWriter& writer, CMIPS& context, CMipsExecutor& executor, uint32 begin, uint32 end, const uint8* memory, uint32 memorySize)
	{
		context.m_State.nPC = begin;
		writer.BeforeBlock(context, begin);
		executor.Execute(1);
		writer.AfterBlock(context, begin, end, XXH3_64bits(memory, memorySize));
	}

	std::string GetMnemonic(CMIPS& context, uint32 address, uint32 opcode)
	{
		char mnemonic[256] = {};
		context.m_pArch->GetInstructionMnemonic(&context, address, opcode, mnemonic, sizeof(mnemonic));
		return mnemonic;
	}

	class CEeGenerator
	{
	public:
		enum
		{
			BASE_REGISTER = CMIPS::SP,
		};

		CEeGenerator(CRandom& random, CMIPS& context)
		    : m_random(random)
		    , m_context(context)
		{
		}

		uint32 Generate()
		{
			while(true)
			{
				uint32 opcode = GenerateCandidate();
				if(IsUsable(opcode)) return opcode;
			}
		}

	private:
		uint32 GenerateCandidate()
		{
			static const uint32 memoryOperations[] =
			    {
			        0x1A, 0x1B, 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27,
			        0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x31, 0x36, 0x37, 0x39, 0x3E, 0x3F};
			static const uint32 alignmentMasks[] =
			    {
			        0x0, 0x0, 0xF, 0xF, 0x0, 0x1, 0x0, 0x3, 0x0, 0x1, 0x0, 0x3,
			        0x0, 0x1, 0x0, 0x3, 0x0, 0x0, 0x0, 0x3, 0xF, 0x7, 0x3, 0xF, 0x7};
			uint32 fields = m_random.Next() & 0x03FFFFFF;
			switch(m_random.Below(8))
			{
			case 0:
			case 1:
				return fields & 0x03FFFFFF;
			case 2:
			case 3:
				return (0x1C << 26) | fields;
			case 4:
				return (0x11 << 26) | (0x10 << 21) | (fields & 0x001FFFFF);
			case 5:
				return (0x12 << 26) | fields;
			case 6:
			{
				uint32 index = m_random.Below(sizeof(memoryOperations) / sizeof(memoryOperations[0]));
				return (memoryOperations[index] << 26) | (BASE_REGISTER << 21) | (fields & 0x001FFFFF & ~alignmentMasks[index]);
			}
			default:
				return m_random.Next();
			}
		}

		bool IsUsable(uint32 opcode)
		{
			static const std::set<std::string> excluded =
			    {
			        "", "???", "J", "JAL", "JR", "JALR", "COP0", "SYSCALL", "BREAK", "SYNC", "TEQ", "TEQI", "TGE", "TGEU", "TLT",
			        "TLTU", "TNE", "CACHE", "PREF", "LL", "SC", "LLD", "SCD", "LDC2", "SDC2", "VCALLMS", "VCALLMSR",
			        "DMULT", "DMULTU", "DDIV", "DDIVU", "VWAITQ"};
			uint32 operation = opcode >> 26;
			bool isMemoryOperation = (operation == 0x1A) || (operation == 0x1B) || (operation == 0x1E) || (operation >= 0x1F);
			uint32 rs = (opcode >> 21) & 0x1F;
			uint32 rt = (opcode >> 16) & 0x1F;
			uint32 rd = (opcode >> 11) & 0x1F;
			if(operation == 0x10) return false;
			if(isMemoryOperation && (rs != BASE_REGISTER)) return false;
			if((rt == BASE_REGISTER) || (!isMemoryOperation && (rd == BASE_REGISTER))) return false;
			if(m_context.m_pArch->IsInstructionBranch(&m_context, 0, opcode) != MIPS_BRANCH_NONE) return false;
			auto mnemonic = GetMnemonic(m_context, 0, opcode);
			return excluded.count(mnemonic) == 0;
		}

		CRandom& m_random;
		CMIPS& m_context;
	};

	class CVuGenerator
	{
	public:
		CVuGenerator(CRandom& random, CMIPS& context, CMA_VU& arch)
		    : m_random(random)
		    , m_context(context)
		    , m_arch(arch)
		{
		}

		void Generate(uint32* instruction)
		{
			while(true)
			{
				uint32 upper = m_random.Next() & 0x01FFFFFF;
				if(!IsUsable(4, upper)) continue;
				if(m_random.Below(12) == 0)
				{
					instruction[0] = m_random.Float();
					instruction[1] = upper | VUShared::VU_UPPEROP_BIT_I;
					return;
				}
				uint32 lower = GenerateLower();
				auto upperOperands = m_arch.GetAffectedOperands(&m_context, 4, upper);
				auto lowerOperands = m_arch.GetAffectedOperands(&m_context, 0, lower);
				if((upperOperands.writeF != 0) && (upperOperands.writeF == lowerOperands.writeF)) continue;
				instruction[0] = lower;
				instruction[1] = upper;
				return;
			}
		}

	private:
		uint32 GenerateLower()
		{
			while(true)
			{
				uint32 opcode = m_random.Next();
				if(m_random.Below(2) == 0) opcode = 0x80000000 | (opcode & 0x01FFFFFF);
				if(!IsUsable(0, opcode)) continue;
				return HasIntegerRegister(opcode) ? KeepLowIntegerRegisters(opcode) : opcode;
			}
		}

		bool HasIntegerRegister(uint32 opcode)
		{
			static const std::set<std::string> vectorOnly =
			    {
			        "DIV", "SQRT", "RSQRT", "MOVE", "MR32", "RINIT", "RXOR", "RGET", "RNEXT", "MFP", "ESADD", "ERSADD",
			        "ELENG", "ERLENG", "ESUM", "ERCPR", "ESQRT", "ERSQRT", "ESIN", "EATAN", "EATANxy", "EATANxz", "EEXP",
			        "FCEQ", "FCSET", "FCAND", "FCOR", "WAITP", "WAITQ"};
			return vectorOnly.count(GetMnemonic(m_context, 0, opcode)) == 0;
		}

		uint32 KeepLowIntegerRegisters(uint32 opcode)
		{
			static const std::set<std::string> threeRegisters = {"IADD", "ISUB", "IAND", "IOR"};
			uint32 mask = (1 << 20) | (1 << 15);
			if(threeRegisters.count(GetMnemonic(m_context, 0, opcode))) mask |= (1 << 10);
			return opcode & ~mask;
		}

		bool IsUsable(uint32 address, uint32 opcode)
		{
			static const std::set<std::string> excluded = {"", "???", "LOI", "XGKICK", "XTOP", "XITOP"};
			if(m_context.m_pArch->IsInstructionBranch(&m_context, address, opcode) != MIPS_BRANCH_NONE) return false;
			return excluded.count(GetMnemonic(m_context, address, opcode)) == 0;
		}

		CRandom& m_random;
		CMIPS& m_context;
		CMA_VU& m_arch;
	};
}

void TraceRandomEeBlocks(CTraceWriter& writer, uint64 count, uint64 seed, FloatRange floatRange)
{
	constexpr uint32 ramSize = 0x00100000;
	constexpr uint32 codeAddress = 0x00010000;
	constexpr uint32 dataAddress = 0x00020000;
	constexpr uint32 dataSize = 0x00010000;

	auto ram = AllocateMemory(ramSize);
	auto vuMem = AllocateMemory(PS2::VUMEM0SIZE);
	CMA_EE arch;
	CCOP_SCU copScu(MIPS_REGSIZE_64);
	CCOP_FPU copFpu(MIPS_REGSIZE_64);
	CCOP_VU copVu(MIPS_REGSIZE_64);
	AlignedObject<CMIPS> cpu(MEMORYMAP_ENDIAN_LSBF, true);
	auto& context = *cpu.object;
	context.m_pMemoryMap->InsertReadMap(0, ramSize - 1, ram.get(), 0x00);
	context.m_pMemoryMap->InsertWriteMap(0, ramSize - 1, ram.get(), 0x00);
	context.m_pMemoryMap->InsertInstructionMap(0, ramSize - 1, ram.get(), 0x00);
	context.MapPages(0, ramSize, ram.get());
	context.m_pArch = &arch;
	context.m_pCOP[0] = &copScu;
	context.m_pCOP[1] = &copFpu;
	context.m_pCOP[2] = &copVu;
	context.m_pAddrTranslator = CMIPS::TranslateAddress64;
	context.m_vuMem = vuMem.get();
	CGenericMipsExecutor<BlockLookupTwoWay> executor(context, ramSize, BLOCK_CATEGORY_PS2_EE);
	writer.NameCpu(context, "EE");

	for(uint64 i = 0; i < count; i++)
	{
		CRandom random(seed + i, floatRange);
		CEeGenerator generator(random, context);
		context.Reset();
		executor.Reset();
		FillWithFloats(random, ram.get() + dataAddress, dataSize);
		FillWithFloats(random, vuMem.get(), PS2::VUMEM0SIZE);

		auto& state = context.m_State;
		RandomizeVuState(random, state);
		for(uint32 registerIndex = 1; registerIndex < 32; registerIndex++)
		{
			for(auto& element : state.nGPR[registerIndex].nV)
			{
				element = random.Integer();
			}
			state.nCOP1[registerIndex] = random.Float();
		}
		state.nCOP1[0] = random.Float();
		state.nCOP1A = random.Float();
		for(uint32 half = 0; half < 2; half++)
		{
			state.nHI[half] = random.Integer();
			state.nLO[half] = random.Integer();
			state.nHI1[half] = random.Integer();
			state.nLO1[half] = random.Integer();
		}
		state.nSA = random.Below(16);
		state.nGPR[CEeGenerator::BASE_REGISTER].nD0 = dataAddress + (dataSize / 2);
		state.nGPR[CEeGenerator::BASE_REGISTER].nD1 = 0;

		uint32 instructionCount = 1 + random.Below(MAX_INSTRUCTIONS);
		auto code = reinterpret_cast<uint32*>(ram.get() + codeAddress);
		for(uint32 instruction = 0; instruction < instructionCount; instruction++)
		{
			code[instruction] = generator.Generate();
		}
		code[instructionCount] = 0x10000000;
		code[instructionCount + 1] = 0;

		ExecuteBlock(writer, context, executor, codeAddress, codeAddress + (instructionCount + 1) * 4, ram.get() + dataAddress, dataSize);
	}
}

void TraceRandomVuBlocks(CTraceWriter& writer, uint64 count, uint64 seed, FloatRange floatRange)
{
	auto vuMem = AllocateMemory(PS2::VUMEM1SIZE);
	auto microMem = AllocateMemory(PS2::MICROMEM1SIZE);
	CMA_VU arch(PS2::VUMEM1SIZE - 1);
	AlignedObject<CMIPS> cpu(MEMORYMAP_ENDIAN_LSBF);
	auto& context = *cpu.object;
	context.m_pMemoryMap->InsertReadMap(0, PS2::VUMEM1SIZE - 1, vuMem.get(), 0x00);
	context.m_pMemoryMap->InsertWriteMap(0, PS2::VUMEM1SIZE - 1, vuMem.get(), 0x00);
	context.m_pMemoryMap->InsertInstructionMap(0, PS2::MICROMEM1SIZE - 1, microMem.get(), 0x01);
	context.m_pArch = &arch;
	context.m_pAddrTranslator = CMIPS::TranslateAddress64;
	context.m_vuMem = vuMem.get();
	CVuExecutor executor(context, PS2::MICROMEM1SIZE);
	writer.NameCpu(context, "VU");

	for(uint64 i = 0; i < count; i++)
	{
		CRandom random(seed + i, floatRange);
		CVuGenerator generator(random, context, arch);
		context.Reset();
		executor.Reset();
		memset(microMem.get(), 0, PS2::MICROMEM1SIZE);
		FillWithFloats(random, vuMem.get(), PS2::VUMEM1SIZE);
		RandomizeVuState(random, context.m_State);

		uint32 instructionCount = 1 + random.Below(MAX_INSTRUCTIONS);
		uint32 instructions[MAX_INSTRUCTIONS * 2];
		for(uint32 instruction = 0; instruction < instructionCount; instruction++)
		{
			generator.Generate(instructions + (instruction * 2));
		}
		auto code = reinterpret_cast<uint32*>(microMem.get());
		memcpy(code, instructions, instructionCount * 8);
		static const uint32 nop[] = {0x8000033C, 0x000002FF};
		auto tail = code + (instructionCount * 2);
		memcpy(tail, nop, sizeof(nop));
		memcpy(tail + 2, nop, sizeof(nop));
		tail[1] |= VUShared::VU_UPPEROP_BIT_E;

		ExecuteBlock(writer, context, executor, 0, (instructionCount * 8) + 0xC, vuMem.get(), PS2::VUMEM1SIZE);
	}
}
