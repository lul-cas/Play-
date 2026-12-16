#pragma once

#include <chrono>
#include "Types.h"

#ifdef _WIN32
#include <Windows.h>
#endif

class CFrameLimiter
{
public:
	typedef std::chrono::high_resolution_clock::time_point TimePoint;

	CFrameLimiter();
	~CFrameLimiter();

	void BeginFrame();
	void EndFrame();

	void SetFrameRate(uint32);

	TimePoint GetFrameEndTime() const;
	bool IsLate() const;

private:
	enum
	{
		MAX_LATE_FRAMES = 4,
		LATE_TOLERANCE_FRAMES = 1,
	};

	std::chrono::microseconds m_minFrameDuration = std::chrono::microseconds(0);
	bool m_frameStarted = false;
	TimePoint m_targetTime;

#ifdef _WIN32
	HANDLE m_timer = 0;
#endif
};
