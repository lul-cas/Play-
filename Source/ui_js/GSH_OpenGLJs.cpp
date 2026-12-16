#include "GSH_OpenGLJs.h"

CGSH_OpenGLJs::CGSH_OpenGLJs(EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context)
    : m_context(context)
{
}

CGSH_OpenGL::FactoryFunction CGSH_OpenGLJs::GetFactoryFunction(EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context)
{
	return [context]() { return new CGSH_OpenGLJs(context); };
}

void CGSH_OpenGLJs::InitializeImpl()
{
	emscripten_webgl_make_context_current(m_context);
	CGSH_OpenGL::InitializeImpl();
}

void CGSH_OpenGLJs::ReleaseImpl()
{
	CGSH_OpenGL::ReleaseImpl();
}

void CGSH_OpenGLJs::PresentBackbuffer()
{
}

void CGSH_OpenGLJs::FlipImpl(const DISPLAY_INFO& displayInfo)
{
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
