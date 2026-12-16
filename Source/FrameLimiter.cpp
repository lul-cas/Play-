#include "FrameLimiter.h"
#include <algorithm>
#include <cassert>
#include <thread>

CFrameLimiter::CFrameLimiter()
{
#ifdef _WIN32
	timeBeginPeriod(1);
	m_timer = CreateWaitableTimer(NULL, TRUE, NULL);
#endif
}

CFrameLimiter::~CFrameLimiter()
{
#ifdef _WIN32
	CloseHandle(m_timer);
	timeEndPeriod(1);
#endif
}

void CFrameLimiter::BeginFrame()
{
	assert(!m_frameStarted);
	m_frameStarted = true;
}

void CFrameLimiter::EndFrame()
{
	assert(m_frameStarted);

	auto currentTime = std::chrono::high_resolution_clock::now();
	m_targetTime = std::max<TimePoint>(m_targetTime + m_minFrameDuration, currentTime - m_minFrameDuration * MAX_LATE_FRAMES);

	if(currentTime < m_targetTime)
	{
#ifdef _WIN32
		{
			LARGE_INTEGER ft = {};
			auto delay = std::chrono::duration_cast<std::chrono::microseconds>(m_targetTime - currentTime);
			ft.QuadPart = -static_cast<int64>(delay.count() * 10);
			SetWaitableTimer(m_timer, &ft, 0, NULL, NULL, 0);
			WaitForSingleObject(m_timer, INFINITE);
		}
#elif defined(__APPLE__) || defined(__EMSCRIPTEN__)
		//Sleeping for the whole delay on some platforms doesn't provide a good enough resolution
		while(currentTime < m_targetTime)
		{
			std::this_thread::sleep_for(std::chrono::microseconds(250));
			currentTime = std::chrono::high_resolution_clock::now();
		}
#else
		std::this_thread::sleep_until(m_targetTime);
#endif
	}
	m_frameStarted = false;
}

void CFrameLimiter::SetFrameRate(uint32 fps)
{
	if(fps == 0)
	{
		m_minFrameDuration = std::chrono::microseconds(0);
	}
	else
	{
		m_minFrameDuration = std::chrono::microseconds(1000000 / fps);
	}
}

CFrameLimiter::TimePoint CFrameLimiter::GetFrameEndTime() const
{
	return m_targetTime + m_minFrameDuration;
}

bool CFrameLimiter::IsLate() const
{
	if(m_minFrameDuration == std::chrono::microseconds(0)) return false;
	return std::chrono::high_resolution_clock::now() > GetFrameEndTime() + m_minFrameDuration * LATE_TOLERANCE_FRAMES;
}
