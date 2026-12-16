#pragma once

#include <chrono>
#include <condition_variable>
#include <deque>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
#include "Types.h"
#include "../uint128.h"
#include "zip/ZipArchiveWriter.h"
#include "zip/ZipArchiveReader.h"

class CGIF;
class CVpu;

class CVu1Thread
{
public:
	enum CHANNEL
	{
		CHANNEL_VIF1,
		CHANNEL_GIF,
		CHANNEL_COUNT,
	};

	typedef std::function<void()> FunctionType;
	typedef std::chrono::high_resolution_clock::time_point TimePoint;

	CVu1Thread(CVpu&, CGIF&);
	~CVu1Thread();

	void SendPacket(CHANNEL, const uint8*, uint32, bool);
	void Flush();
	uint64 Post(FunctionType);
	void Call(const FunctionType&);
	void Wait(uint64);
	void WaitUntil(const TimePoint&);

	bool HasPendingPackets(CHANNEL) const;
	void DiscardPendingPackets();
	void SaveState(Framework::CZipArchiveWriter&);
	void LoadState(Framework::CZipArchiveReader&);

private:
	enum
	{
		MAX_BATCH_QWC = 0x1000,
		MAX_QUEUED_QWC = 0x100000,
	};

	struct PACKET
	{
		CHANNEL channel;
		uint32 offset;
		uint32 qwc;
		bool tagIncluded;
	};

	struct BATCH
	{
		std::vector<PACKET> packets;
		std::vector<uint128> data;
		FunctionType call;
		bool resumePending = false;
	};

	struct PENDING_PACKET
	{
		std::vector<uint128> data;
		uint32 offset;
		bool tagIncluded;
	};

	typedef std::unique_ptr<BATCH> BatchPtr;
	typedef std::deque<PENDING_PACKET> PendingPacketQueue;

	uint64 Submit(bool);

	void ThreadProc();
	void ProcessBatch(BATCH&);
	void ProcessPacket(CHANNEL, const uint128*, uint32, bool);
	uint32 ReceivePacket(CHANNEL, const uint128*, uint32, bool);
	bool ResumeChannel(CHANNEL);
	void ResumePendingPackets();

	CVpu& m_vpu;
	CGIF& m_gif;

	BatchPtr m_batch;
	uint64 m_submitted = 0;

	std::mutex m_mutex;
	std::condition_variable m_submitCondition;
	std::condition_variable m_completeCondition;
	std::deque<BatchPtr> m_queue;
	std::vector<BatchPtr> m_freeBatches;
	size_t m_queuedQwc = 0;
	uint64 m_completed = 0;

	PendingPacketQueue m_pending[CHANNEL_COUNT];
	std::vector<uint128> m_pendingState;
	bool m_done = false;
	std::thread m_thread;
};
