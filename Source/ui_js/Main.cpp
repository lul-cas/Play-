#include <cstdio>
#include <future>
#include <thread>
#include <emscripten/bind.h>
#include "Ps2VmJs.h"
#include "GSH_OpenGLJs.h"
#include "SH_AudioWorklet.h"
#include "PH_GenericInputJs.h"
#include "InputProviderEmscripten.h"
#include "ui_shared/StatsManager.h"
#include "AppConfig.h"
#include "DefaultAppConfig.h"
#include "PS2VM_Preferences.h"
#include "BlockCache.h"

static const int SPU_BLOCK_COUNT = 5;

CPs2VmJs* g_virtualMachine = nullptr;
CGSHandler::NewFrameEvent::Connection g_gsNewFrameConnection;
std::shared_ptr<CInputProviderEmscripten> g_inputProvider;

int main(int argc, const char** argv)
{
	printf("Play! - Version %s\r\n", PLAY_VERSION);
	return 0;
}

EM_BOOL keyboardCallback(int eventType, const EmscriptenKeyboardEvent* keyEvent, void* userData)
{
	if(keyEvent->repeat)
	{
		return true;
	}
	switch(eventType)
	{
	case EMSCRIPTEN_EVENT_KEYDOWN:
		g_inputProvider->OnKeyDown(keyEvent->code);
		break;
	case EMSCRIPTEN_EVENT_KEYUP:
		g_inputProvider->OnKeyUp(keyEvent->code);
		break;
	}
	return true;
}

void initVideo()
{
	g_virtualMachine->CreateGSHandler(CGSH_OpenGLJs::GetFactoryFunction());

	//Size here needs to match the size of the canvas in HTML file.

	CGSHandler::PRESENTATION_PARAMS presentationParams;
	presentationParams.mode = CGSHandler::PRESENTATION_MODE_FIT;
	presentationParams.windowWidth = 854;
	presentationParams.windowHeight = 480;

	auto gs = g_virtualMachine->GetGSHandler();
	gs->SetPresentationParams(presentationParams);
	g_gsNewFrameConnection = gs->OnNewFrame.Connect(std::bind(&CStatsManager::OnGsNewFrame, &CStatsManager::GetInstance(), std::placeholders::_1));

	MAIN_THREAD_ASYNC_EM_ASM({ Module["onVmReady"](); });
}

EM_JS(void, startPresentation, (), {
	const maxQueuedFrames = 8;
	const maxExtraDelay = 40;
	const maxClockJump = 500;
	const context = document.getElementById("outputCanvas").getContext("bitmaprenderer");
	const queue = [];
	let average = Infinity;
	let delay = 0;
	let scheduled = false;
	const show = (now) => {
		let next;
		while (queue.length && queue[0].time + delay <= now) {
			if (next) next.bitmap.close();
			next = queue.shift();
		}
		if (next) context.transferFromImageBitmap(next.bitmap);
		scheduled = queue.length !== 0;
		if (scheduled) requestAnimationFrame(show);
	};
	Module["presentFrame"] = (bitmap, time) => {
		const lateness = performance.now() - time;
		if (Math.abs(lateness - average) > maxClockJump) {
			average = delay = lateness;
			while (queue.length) queue.shift().bitmap.close();
		}
		average += (lateness - average) * 0.05;
		delay = Math.min(average + maxExtraDelay, Math.max(lateness, delay - 0.05));
		if (queue.length === maxQueuedFrames) queue.shift().bitmap.close();
		queue.push({ bitmap, time });
		if (scheduled) return;
		scheduled = true;
		requestAnimationFrame(show);
	};
});

extern "C" void initVm()
{
	startPresentation();

	CAppConfig::GetInstance().RegisterPreferenceInteger(PREF_AUDIO_SPUBLOCKCOUNT, SPU_BLOCK_COUNT);
	CAppConfig::GetInstance().RegisterPreferenceBoolean(PREF_CGSHANDLER_WIDESCREEN, true);
	g_virtualMachine = new CPs2VmJs();
	g_virtualMachine->Initialize();

	{
		g_virtualMachine->CreatePadHandler(CPH_GenericInputJs::GetFactoryFunction());
		auto padHandler = static_cast<CPH_GenericInputJs*>(g_virtualMachine->GetPadHandler());
		auto& bindingManager = padHandler->GetBindingManager();

		g_inputProvider = std::make_shared<CInputProviderEmscripten>();
		bindingManager.RegisterInputProvider(g_inputProvider);

		bindingManager.SetSimpleBinding(0, PS2::CControllerInfo::START, CInputProviderEmscripten::MakeBindingTarget("Enter"));
		bindingManager.SetSimpleBinding(0, PS2::CControllerInfo::SELECT, CInputProviderEmscripten::MakeBindingTarget("Backspace"));
		bindingManager.SetSimpleBinding(0, PS2::CControllerInfo::DPAD_LEFT, CInputProviderEmscripten::MakeBindingTarget("ArrowLeft"));
		bindingManager.SetSimpleBinding(0, PS2::CControllerInfo::DPAD_RIGHT, CInputProviderEmscripten::MakeBindingTarget("ArrowRight"));
		bindingManager.SetSimpleBinding(0, PS2::CControllerInfo::DPAD_UP, CInputProviderEmscripten::MakeBindingTarget("ArrowUp"));
		bindingManager.SetSimpleBinding(0, PS2::CControllerInfo::DPAD_DOWN, CInputProviderEmscripten::MakeBindingTarget("ArrowDown"));
		bindingManager.SetSimpleBinding(0, PS2::CControllerInfo::SQUARE, CInputProviderEmscripten::MakeBindingTarget("KeyA"));
		bindingManager.SetSimpleBinding(0, PS2::CControllerInfo::CROSS, CInputProviderEmscripten::MakeBindingTarget("KeyZ"));
		bindingManager.SetSimpleBinding(0, PS2::CControllerInfo::TRIANGLE, CInputProviderEmscripten::MakeBindingTarget("KeyS"));
		bindingManager.SetSimpleBinding(0, PS2::CControllerInfo::CIRCLE, CInputProviderEmscripten::MakeBindingTarget("KeyX"));
		bindingManager.SetSimpleBinding(0, PS2::CControllerInfo::L1, CInputProviderEmscripten::MakeBindingTarget("Digit1"));
		bindingManager.SetSimpleBinding(0, PS2::CControllerInfo::L2, CInputProviderEmscripten::MakeBindingTarget("Digit2"));
		bindingManager.SetSimpleBinding(0, PS2::CControllerInfo::L3, CInputProviderEmscripten::MakeBindingTarget("Digit3"));
		bindingManager.SetSimpleBinding(0, PS2::CControllerInfo::R1, CInputProviderEmscripten::MakeBindingTarget("Digit8"));
		bindingManager.SetSimpleBinding(0, PS2::CControllerInfo::R2, CInputProviderEmscripten::MakeBindingTarget("Digit9"));
		bindingManager.SetSimpleBinding(0, PS2::CControllerInfo::R3, CInputProviderEmscripten::MakeBindingTarget("Digit0"));

		bindingManager.SetSimulatedAxisBinding(0, PS2::CControllerInfo::ANALOG_LEFT_X,
		                                       CInputProviderEmscripten::MakeBindingTarget("KeyF"),
		                                       CInputProviderEmscripten::MakeBindingTarget("KeyH"));
		bindingManager.SetSimulatedAxisBinding(0, PS2::CControllerInfo::ANALOG_LEFT_Y,
		                                       CInputProviderEmscripten::MakeBindingTarget("KeyT"),
		                                       CInputProviderEmscripten::MakeBindingTarget("KeyG"));

		bindingManager.SetSimulatedAxisBinding(0, PS2::CControllerInfo::ANALOG_RIGHT_X,
		                                       CInputProviderEmscripten::MakeBindingTarget("KeyJ"),
		                                       CInputProviderEmscripten::MakeBindingTarget("KeyL"));
		bindingManager.SetSimulatedAxisBinding(0, PS2::CControllerInfo::ANALOG_RIGHT_Y,
		                                       CInputProviderEmscripten::MakeBindingTarget("KeyI"),
		                                       CInputProviderEmscripten::MakeBindingTarget("KeyK"));
	}

	CSH_AudioWorklet::Start();
	g_virtualMachine->CreateSoundHandler(CSH_AudioWorklet::GetFactoryFunction());

	EMSCRIPTEN_RESULT result = EMSCRIPTEN_RESULT_SUCCESS;

	result = emscripten_set_keydown_callback("#outputCanvas", nullptr, false, &keyboardCallback);
	assert(result == EMSCRIPTEN_RESULT_SUCCESS);

	result = emscripten_set_keyup_callback("#outputCanvas", nullptr, false, &keyboardCallback);
	assert(result == EMSCRIPTEN_RESULT_SUCCESS);

	std::thread(initVideo).detach();
}

void bootElf(std::string path)
{
	g_virtualMachine->BootElf(path);
}

void bootDiscImage(std::string path)
{
	g_virtualMachine->BootDiscImage(path);
}

void notifyStateResult(std::future<bool> result)
{
	std::thread([result = std::move(result)]() mutable {
		bool succeeded = result.get();
		MAIN_THREAD_ASYNC_EM_ASM({ Module["onStateResult"]($0 !== 0); }, succeeded);
	}).detach();
}

void saveState(std::string path)
{
	notifyStateResult(g_virtualMachine->SaveState(path));
}

void loadState(std::string path)
{
	notifyStateResult(g_virtualMachine->LoadState(path));
}

void setGamepadInput(uint32 button, uint32 value)
{
	static_cast<CPH_GenericInputJs*>(g_virtualMachine->GetPadHandler())->SetGamepadInput(button, value);
}

void setEeFrequencyScale(uint32 numerator, uint32 denominator)
{
	g_virtualMachine->SelectEeFrequencyScale(numerator, denominator);
}

void setEeSlowdownWhenLate(bool eeSlowdownWhenLate)
{
	g_virtualMachine->SetEeSlowdownWhenLate(eeSlowdownWhenLate);
}

void setMinDrawInterval(uint32 vblankCount)
{
	g_virtualMachine->SelectMinDrawInterval(vblankCount);
}

void setVu1Threaded(bool threaded)
{
	g_virtualMachine->SelectVu1Threaded(threaded);
}

emscripten::val toUint8Array(const std::vector<uint8>& bytes)
{
	return emscripten::val::global("Uint8Array").new_(emscripten::typed_memory_view(bytes.size(), bytes.data()));
}

void loadBlocks(emscripten::val records)
{
	CBlockCache::GetInstance().Load(emscripten::convertJSArrayToNumberVector<uint8>(records));
}

void cacheBlocks(uint32 codeStart, uint32 codeEnd)
{
	g_virtualMachine->CacheBlocks(codeStart, codeEnd);
}

emscripten::val takeNewBlocks()
{
	return toUint8Array(CBlockCache::GetInstance().TakeNewRecords());
}

emscripten::val getAudioStats()
{
	auto stats = CSH_AudioWorklet::GetStats();
	auto result = emscripten::val::object();
	result.set("underruns", stats.underrunCount);
	result.set("droppedFrames", stats.droppedFrameCount);
	result.set("bufferedFrames", stats.bufferedFrames);
	return result;
}

int getFrames()
{
	return CStatsManager::GetInstance().GetFrames();
}

void clearStats()
{
	CStatsManager::GetInstance().ClearStats();
}

void requestCapture(int presentIndex)
{
	static_cast<CGSH_OpenGLJs*>(g_virtualMachine->GetGSHandler())->RequestCapture(presentIndex);
}

emscripten::val getCapture(int presentIndex)
{
	auto pixels = static_cast<CGSH_OpenGLJs*>(g_virtualMachine->GetGSHandler())->GetCapture(presentIndex);
	if(pixels.empty()) return emscripten::val::null();
	return toUint8Array(pixels);
}

EMSCRIPTEN_BINDINGS(Play)
{
	using namespace emscripten;

	function("bootElf", &bootElf);
	function("bootDiscImage", &bootDiscImage);
	function("saveState", &saveState);
	function("loadState", &loadState);
	function("setGamepadInput", &setGamepadInput);
	function("setEeFrequencyScale", &setEeFrequencyScale);
	function("setEeSlowdownWhenLate", &setEeSlowdownWhenLate);
	function("setMinDrawInterval", &setMinDrawInterval);
	function("setVu1Threaded", &setVu1Threaded);
	function("loadBlocks", &loadBlocks);
	function("cacheBlocks", &cacheBlocks);
	function("takeNewBlocks", &takeNewBlocks);
	function("getAudioStats", &getAudioStats);
	function("getFrames", &getFrames);
	function("clearStats", &clearStats);
	function("requestCapture", &requestCapture);
	function("getCapture", &getCapture);
}
