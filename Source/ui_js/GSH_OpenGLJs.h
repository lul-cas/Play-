#pragma once

#include <emscripten/threading.h>
#include <map>
#include <mutex>
#include <vector>
#include "gs/GSH_OpenGL/GSH_OpenGL.h"

class CGSH_OpenGLJs : public CGSH_OpenGL
{
public:
	CGSH_OpenGLJs() = default;
	virtual ~CGSH_OpenGLJs() = default;

	static FactoryFunction GetFactoryFunction();

	void InitializeImpl() override;
	void ReleaseImpl() override;
	void PresentBackbuffer() override;

	void RequestCapture(uint32);
	std::vector<uint8> GetCapture(uint32);

protected:
	void FlipImpl(const DISPLAY_INFO&) override;

private:
	uint32 m_presentCount = 0;
	std::chrono::high_resolution_clock::time_point m_presentTime;
	std::mutex m_capturesMutex;
	std::map<uint32, std::vector<uint8>> m_captures;
};
