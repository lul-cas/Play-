#include <atomic>
#include <cfenv>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <memory>
#include <thread>
#include <vector>
#include "DefaultAppConfig.h"
#include "FpUtils.h"
#include "PS2VM.h"
#include "RandomBlocks.h"
#include "StdStream.h"
#include "TraceWriter.h"
#include "gs/GSH_Null.h"
#include "iop/IopBios.h"
#ifdef __EMSCRIPTEN__
#include "ui_js/WasmFunctions.h"
#endif
#if defined(_M_X64) || defined(__x86_64__)
#include <xmmintrin.h>
#endif

static void SetFpMode(const std::string& mode)
{
	if(mode == "ps2")
	{
		fesetround(FE_TOWARDZERO);
		FpUtils::SetDenormalHandlingMode();
	}
	else if(mode == "wasm")
	{
#if defined(_M_X64) || defined(__x86_64__)
		constexpr unsigned int defaultControlStatus = 0x1F80;
		_mm_setcsr(defaultControlStatus);
#endif
	}
	else
	{
		throw std::runtime_error("Unknown floating point mode: " + mode);
	}
}

class CTraceVm : public CPS2VM
{
public:
	void Start(const std::string& elfPath, const std::string& fpMode, Framework::CStream* stdoutStream)
	{
		std::promise<void> started;
		m_mailBox.SendCall([&]() {
			try
			{
				SetFpMode(fpMode);
				Reset();
				m_ee->m_os->BootFromFile(elfPath);
				auto iopBios = dynamic_cast<CIopBios*>(m_iop->m_bios.get());
				iopBios->GetIoman()->SetFileStream(Iop::CIoman::FID_STDOUT, stdoutStream);
				ResumeImpl();
				started.set_value();
			}
			catch(...)
			{
				started.set_exception(std::current_exception());
			}
		});
		started.get_future().get();
	}
};

static void InstallTraceHandlers(CTraceWriter& writer)
{
	CBasicBlock::SetTraceHandler([&writer](CMIPS& context, const CBasicBlock& block, CBasicBlock::TRACE_POINT point) {
		if(point == CBasicBlock::TRACE_POINT_BEFORE)
		{
			writer.BeforeBlock(context, block.GetBeginAddress());
		}
		else
		{
			writer.AfterBlock(context, block.GetBeginAddress(), block.GetEndAddress());
		}
	});
}

static void TraceElf(CTraceWriter& writer, const std::string& elfPath, const std::string& fpMode, const std::string& stdoutPath)
{
	auto virtualMachine = std::make_unique<CTraceVm>();
	virtualMachine->Initialize();
	virtualMachine->CreateGSHandler(CGSH_Null::GetFactoryFunction());
	writer.NameCpu(virtualMachine->m_ee->m_EE, "EE");
	writer.NameCpu(virtualMachine->m_ee->m_VU0, "VU0");
	writer.NameCpu(virtualMachine->m_ee->m_VU1, "VU1");
	writer.NameCpu(virtualMachine->m_iop->m_cpu, "IOP");
	InstallTraceHandlers(writer);

	std::atomic<bool> hasExited = false;
	auto exitConnection = virtualMachine->m_ee->m_os->OnRequestExit.Connect([&hasExited]() { hasExited = true; });

	auto stdoutStream = new Framework::CStdStream(stdoutPath.c_str(), "wb");
	virtualMachine->Start(elfPath, fpMode, stdoutStream);
	while(!writer.IsFull() && !hasExited)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(20));
	}
	virtualMachine->Pause();
	stdoutStream->Flush();
	virtualMachine.release();
}

static CTraceWriter::DumpIndexSet ParseDumpIndices(const std::vector<std::string>& args, size_t first)
{
	CTraceWriter::DumpIndexSet result;
	for(size_t i = first; i < args.size(); i++)
	{
		result.insert(std::stoull(args[i]));
	}
	return result;
}

static FloatRange ParseFloatRange(const std::string& name)
{
	if(name == "normal") return FloatRange::Normal;
	if(name == "finite") return FloatRange::Finite;
	if(name == "any") return FloatRange::Any;
	throw std::runtime_error("Unknown float range: " + name);
}

static int Run(const std::vector<std::string>& args)
{
	if((args.size() >= 5) && (args[0] == "elf"))
	{
		CTraceWriter writer(args[3], std::stoull(args[4]), ParseDumpIndices(args, 5));
		TraceElf(writer, args[2], args[1], args[3] + ".stdout");
		return 0;
	}
	if((args.size() >= 7) && (args[0] == "random"))
	{
		uint64 count = std::stoull(args[4]);
		uint64 seed = std::stoull(args[5]);
		auto floatRange = ParseFloatRange(args[6]);
		CTraceWriter writer(args[3], count, ParseDumpIndices(args, 7));
		SetFpMode(args[1]);
		if(args[2] == "ee")
		{
			TraceRandomEeBlocks(writer, count, seed, floatRange);
		}
		else
		{
			TraceRandomVuBlocks(writer, count, seed, floatRange);
		}
		return 0;
	}
	printf("Usage: BlockTrace elf <ps2|wasm> <elf> <output> <count> [dump index...]\n");
	printf("       BlockTrace random <ps2|wasm> <ee|vu> <output> <count> <seed> <normal|finite|any> [dump index...]\n");
	return 1;
}

int main(int argc, const char** argv)
{
#ifdef __EMSCRIPTEN__
	RegisterWasmFunctions();
#endif
	try
	{
		return Run(std::vector<std::string>(argv + 1, argv + argc));
	}
	catch(const std::exception& exception)
	{
		printf("Error: %s\n", exception.what());
		return 1;
	}
}
