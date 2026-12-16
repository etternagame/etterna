#ifndef RAGE_CHANNEL_H
#define RAGE_CHANNEL_H

#include <queue>
#include <optional>
#include <condition_variable>
#include <mutex>
#include <atomic>
#include <assert.h>

// Blocking multiple producer - multiple consumer channel
template<typename EntryType>
class RageChannel
{
  public:
	explicit RageChannel(size_t capacity)
	  : m_Capacity{ capacity }
	  , m_IsClosed{ false }
	{
		assert(capacity > 0);
	}

	~RageChannel() {
		// crash the game incase someone forgets the thingamajig
		assert(IsClosed());
	}

	bool Send(EntryType&& entry)
	{
		std::unique_lock eventLock(m_EventMutex);
		m_BufferEvent.wait(eventLock, [&]() {
			return IsClosed() || m_Buffer.size() < m_Capacity;
		});

		if (IsClosed()) {
			return false;
		}

		m_Buffer.emplace(std::move(entry));

		eventLock.unlock();
		m_BufferEvent.notify_all();
		return true;
	}

	std::optional<EntryType> Receive()
	{
		std::unique_lock eventLock(m_EventMutex);
		m_BufferEvent.wait(eventLock, [&]() {
			return m_Buffer.size() > 0 || (IsClosed() && m_Buffer.size() == 0);
		});

		std::optional<EntryType> entry = std::nullopt;
		if (IsClosed() && m_Buffer.size() == 0) {
			return entry;
		}

		entry.emplace(std::move(m_Buffer.front()));
		m_Buffer.pop();

		eventLock.unlock();
		m_BufferEvent.notify_all();
		return entry;
	}
	void Close()
	{
		{
			std::scoped_lock eventLock(m_EventMutex);
			m_IsClosed = true;
		}
		m_BufferEvent.notify_all();
	}
	bool IsClosed() { return m_IsClosed; }

	RageChannel(const RageChannel&) = delete;
	RageChannel& operator=(const RageChannel&) = delete;
	RageChannel(RageChannel&&) = delete;
	RageChannel& operator=(RageChannel&&) = delete;

  private:
	std::queue<EntryType> m_Buffer;
	const size_t m_Capacity;

	std::atomic_bool m_IsClosed;
	std::mutex m_EventMutex;
	std::condition_variable m_BufferEvent;
};

#endif
