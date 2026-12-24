#ifndef RAGE_THREAD_POOL_H
#define RAGE_THREAD_POOL_H

#include "RageChannel.h"
#include <functional>
#include <string_view>
#include <string>
#include <thread>
#include "Core/Services/Locator.hpp"

class RageThreadPool
{
  public:
	explicit RageThreadPool(size_t threadCount,
							size_t maxQueuedRequests,
							std::string_view poolName = "");

	bool Submit(std::function<void()> task);

	void Shutdown();

	bool ShutdownHappened() { return m_Tasks.IsClosed(); }

	~RageThreadPool() { Shutdown(); }

	RageThreadPool(const RageThreadPool&) = delete;
	RageThreadPool& operator=(const RageThreadPool&) = delete;
	RageThreadPool(RageThreadPool&&) = delete;
	RageThreadPool& operator=(RageThreadPool&&) = delete;

  private:
	void RunWorker();

	RageChannel<std::function<void()>> m_Tasks;
	std::vector<std::thread> m_Threads;
	const std::string m_PoolName;
};

#endif
