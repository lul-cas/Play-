#include "GSH_OpenGLJs.h"
#include <cassert>
#include <emscripten.h>

EM_JS_DEPS(gsh_opengljs, "$GL");

EM_JS(EMSCRIPTEN_WEBGL_CONTEXT_HANDLE, createThreadContext, (), {
	const attributes = { majorVersion: 2, minorVersion: 0, alpha: false };
	const context = new OffscreenCanvas(1, 1).getContext("webgl2", attributes);
	return context ? GL.registerContext(context, attributes) : 0;
});

EM_JS(void, resizeThreadContext, (int width, int height), {
	const canvas = GLctx.canvas;
	if (canvas.width !== width) canvas.width = width;
	if (canvas.height !== height) canvas.height = height;
});

EM_JS(void, presentThreadContext, (double time), {
	const bitmap = GLctx.canvas.transferToImageBitmap();
	postMessage({ cmd: "callHandler", handler: "presentFrame", args: [bitmap, time] }, [bitmap]);
});

CGSH_OpenGL::FactoryFunction CGSH_OpenGLJs::GetFactoryFunction()
{
	return []() { return new CGSH_OpenGLJs(); };
}

void CGSH_OpenGLJs::InitializeImpl()
{
	auto context = createThreadContext();
	assert(context);
	emscripten_webgl_make_context_current(context);
	CGSH_OpenGL::InitializeImpl();
}

void CGSH_OpenGLJs::ReleaseImpl()
{
	CGSH_OpenGL::ReleaseImpl();
}

void CGSH_OpenGLJs::PresentBackbuffer()
{
	glFlush();
	presentThreadContext(std::chrono::duration<double, std::milli>(m_presentTime.time_since_epoch()).count());
}

void CGSH_OpenGLJs::FlipImpl(const DISPLAY_INFO& displayInfo)
{
	m_presentTime = displayInfo.presentTime;
	resizeThreadContext(m_presentationParams.windowWidth, m_presentationParams.windowHeight);

	std::unique_lock<std::mutex> capturesLock(m_capturesMutex);
	auto captureIterator = m_captures.find(m_presentCount++);
	if(captureIterator == std::end(m_captures))
	{
		capturesLock.unlock();
		CGSH_OpenGL::FlipImpl(displayInfo);
		return;
	}

	auto width = m_presentationParams.windowWidth;
	auto height = m_presentationParams.windowHeight;
	auto& pixels = captureIterator->second;
	pixels.resize(width * height * 4);

	GLuint colorBuffer = 0;
	glGenRenderbuffers(1, &colorBuffer);
	glBindRenderbuffer(GL_RENDERBUFFER, colorBuffer);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, width, height);
	glGenFramebuffers(1, &m_presentFramebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, m_presentFramebuffer);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, colorBuffer);

	CGSH_OpenGL::FlipImpl(displayInfo);

	glBindFramebuffer(GL_FRAMEBUFFER, m_presentFramebuffer);
	glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glDeleteFramebuffers(1, &m_presentFramebuffer);
	glDeleteRenderbuffers(1, &colorBuffer);
	m_presentFramebuffer = 0;
	CHECKGLERROR();
}

void CGSH_OpenGLJs::RequestCapture(uint32 presentIndex)
{
	std::lock_guard<std::mutex> capturesLock(m_capturesMutex);
	m_captures.emplace(presentIndex, std::vector<uint8>());
}

std::vector<uint8> CGSH_OpenGLJs::GetCapture(uint32 presentIndex)
{
	std::lock_guard<std::mutex> capturesLock(m_capturesMutex);
	auto captureIterator = m_captures.find(presentIndex);
	return (captureIterator != std::end(m_captures)) ? captureIterator->second : std::vector<uint8>();
}
