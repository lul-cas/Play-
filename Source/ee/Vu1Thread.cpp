#include <cassert>
#include <cfenv>
#include "Vu1Thread.h"
#include "GIF.h"
#include "Vpu.h"
#include "Vif.h"
#include "ThreadUtils.h"
#include "../FpUtils.h"
#include "../states/MemoryStateFile.h"

#define STATE_PENDING_PACKETS ("vpu/vu1_pending_packets")
#define VU_EXECUTE_QUOTA 5000

CVu1Thread::CVu1Thread(CVpu& vpu, CGIF& gif)
    : m_vpu(vpu)
    , m_gif(gif)
    , m_batch(std::make_unique<BATCH>())
{
	m_gif.SetPath3ResumeHandler([this]() { ResumeChannel(CHANNEL_GIF); });
	m_thread = std::thread([this]() { ThreadProc(); });
	Framework::ThreadUtils::SetThreadName(m_thread, "VU1 Thread");
}

CVu1Thread::~CVu1Thread()
{
	Call([this]() { m_done = true; });
	m_thread.join();
	m_gif.SetPath3ResumeHandler(nullptr);
}

void CVu1Thread::SendPacket(CHANNEL channel, const uint8* data, uint32 qwc, bool tagIncluded)
{
	if(m_batch->data.size() >= MAX_BATCH_QWC)
	{
		Submit(false);
	}
	auto qwords = reinterpret_cast<const uint128*>(data);
	m_batch->packets.push_back(PACKET{channel, static_cast<uint32>(m_batch->data.size()), qwc, tagIncluded});
	m_batch->data.insert(m_batch->data.end(), qwords, qwords + qwc);
}

void CVu1Thread::Flush()
{
	if(m_batch->packets.empty()) return;
	Submit(true);
}

uint64 CVu1Thread::Post(FunctionType function)
{
	m_batch->call = std::move(function);
	return Submit(true);
}

void CVu1Thread::Call(const FunctionType& function)
{
	std::exception_ptr exception;
	Wait(Post([&]() {
		try
		{
			function();
		}
		catch(...)
		{
			exception = std::current_exception();
		}
	}));
	if(exception)
	{
		std::rethrow_exception(exception);
	}
}

void CVu1Thread::Wait(uint64 ticket)
{
	std::unique_lock lock(m_mutex);
	m_completeCondition.wait(lock, [&]() { return m_completed >= ticket; });
}

void CVu1Thread::WaitUntil(const TimePoint& timePoint)
{
	std::unique_lock lock(m_mutex);
	if(m_completed == m_submitted) return;
	m_completeCondition.wait_until(lock, timePoint, [this]() { return m_completed == m_submitted; });
}

uint64 CVu1Thread::Submit(bool resumePending)
{
	m_batch->resumePending = resumePending;
	{
		std::unique_lock lock(m_mutex);
		m_completeCondition.wait(lock, [this]() { return m_queuedQwc <= MAX_QUEUED_QWC; });
		m_queuedQwc += m_batch->data.size();
		m_queue.push_back(std::move(m_batch));
		if(m_freeBatches.empty())
		{
			m_batch = std::make_unique<BATCH>();
		}
		else
		{
			m_batch = std::move(m_freeBatches.back());
			m_freeBatches.pop_back();
		}
	}
	m_submitCondition.notify_one();
	return ++m_submitted;
}

void CVu1Thread::ThreadProc()
{
	fesetround(FE_TOWARDZERO);
	FpUtils::SetDenormalHandlingMode();
	while(!m_done)
	{
		BatchPtr batch;
		{
			std::unique_lock lock(m_mutex);
			if(!m_vpu.IsVuRunning())
			{
				m_submitCondition.wait(lock, [this]() { return !m_queue.empty(); });
			}
			if(!m_queue.empty())
			{
				batch = std::move(m_queue.front());
				m_queue.pop_front();
			}
		}
		if(batch)
		{
			size_t qwc = batch->data.size();
			ProcessBatch(*batch);
			batch->packets.clear();
			batch->data.clear();
			batch->call = nullptr;
			{
				std::lock_guard lock(m_mutex);
				m_queuedQwc -= qwc;
				m_completed++;
				m_freeBatches.push_back(std::move(batch));
			}
			m_completeCondition.notify_all();
		}
		if(m_vpu.IsVuRunning())
		{
			m_vpu.Execute(VU_EXECUTE_QUOTA);
			ResumePendingPackets();
		}
	}
}

void CVu1Thread::ProcessBatch(BATCH& batch)
{
	for(const auto& packet : batch.packets)
	{
		ProcessPacket(packet.channel, batch.data.data() + packet.offset, packet.qwc, packet.tagIncluded);
	}
	if(batch.call)
	{
		batch.call();
	}
	if(batch.resumePending)
	{
		ResumePendingPackets();
	}
}

void CVu1Thread::ProcessPacket(CHANNEL channel, const uint128* data, uint32 qwc, bool tagIncluded)
{
	auto& pending = m_pending[channel];
	uint32 received = pending.empty() ? ReceivePacket(channel, data, qwc, tagIncluded) : 0;
	if(received == qwc) return;
	pending.push_back(PENDING_PACKET{std::vector<uint128>(data + received, data + qwc), 0, tagIncluded && (received == 0)});
}

uint32 CVu1Thread::ReceivePacket(CHANNEL channel, const uint128* data, uint32 qwc, bool tagIncluded)
{
	auto packet = reinterpret_cast<const uint8*>(data);
	uint32 received = (channel == CHANNEL_VIF1) ? m_vpu.GetVif().ReceivePacket(packet, qwc, tagIncluded) : m_gif.ReceivePacket(packet, qwc, tagIncluded);
	assert(received <= qwc);
	return received;
}

bool CVu1Thread::ResumeChannel(CHANNEL channel)
{
	bool progressed = false;
	auto& pending = m_pending[channel];
	while(!pending.empty())
	{
		auto& packet = pending.front();
		uint32 qwc = static_cast<uint32>(packet.data.size()) - packet.offset;
		uint32 received = ReceivePacket(channel, packet.data.data() + packet.offset, qwc, packet.tagIncluded);
		if(received != 0)
		{
			progressed = true;
			packet.offset += received;
			packet.tagIncluded = false;
		}
		if(received != qwc) break;
		pending.pop_front();
	}
	return progressed;
}

void CVu1Thread::ResumePendingPackets()
{
	bool progressed = false;
	do
	{
		progressed = ResumeChannel(CHANNEL_VIF1);
		progressed |= ResumeChannel(CHANNEL_GIF);
	} while(progressed);
}

bool CVu1Thread::HasPendingPackets(CHANNEL channel) const
{
	return !m_pending[channel].empty();
}

void CVu1Thread::DiscardPendingPackets()
{
	for(auto& pending : m_pending)
	{
		pending.clear();
	}
}

void CVu1Thread::SaveState(Framework::CZipArchiveWriter& archive)
{
	m_pendingState.clear();
	for(uint32 channel = 0; channel < CHANNEL_COUNT; channel++)
	{
		for(const auto& packet : m_pending[channel])
		{
			uint32 qwc = static_cast<uint32>(packet.data.size()) - packet.offset;
			m_pendingState.push_back(uint128{{{channel, qwc, packet.tagIncluded ? 1U : 0U, 0}}});
			m_pendingState.insert(m_pendingState.end(), packet.data.begin() + packet.offset, packet.data.end());
		}
	}
	if(m_pendingState.empty()) return;
	archive.InsertFile(std::make_unique<CMemoryStateFile>(STATE_PENDING_PACKETS, m_pendingState.data(), m_pendingState.size() * sizeof(uint128)));
}

void CVu1Thread::LoadState(Framework::CZipArchiveReader& archive)
{
	DiscardPendingPackets();
	auto fileHeader = archive.GetFileHeader(STATE_PENDING_PACKETS);
	if(!fileHeader) return;
	std::vector<uint128> state(fileHeader->uncompressedSize / sizeof(uint128));
	archive.BeginReadFile(STATE_PENDING_PACKETS)->Read(state.data(), state.size() * sizeof(uint128));
	for(size_t index = 0; index < state.size();)
	{
		auto header = state[index++];
		auto data = state.begin() + index;
		m_pending[header.nV0].push_back(PENDING_PACKET{std::vector<uint128>(data, data + header.nV1), 0, header.nV2 != 0});
		index += header.nV1;
	}
}
