#include "RageThreadPool.h"

RageThreadPool::RageThreadPool(size_t threadCount,
							   size_t maxQueuedRequests,
							   std::string_view poolName)
  : m_Tasks(maxQueuedRequests)
  , m_PoolName(poolName)
{
	for (size_t i = 0; i < threadCount; i++) {
		m_Threads.emplace_back([this]() { RunWorker(); });
	}
}

bool
RageThreadPool::Submit(std::function<void()> task)
{
	return m_Tasks.Send(std::move(task));
}

void
RageThreadPool::Shutdown()
{
	m_Tasks.Close();
	for (auto& thread : m_Threads) {
		if (thread.joinable()) {
			thread.join();
		}
	}
}

void
RageThreadPool::RunWorker()
{
	while (true) {
		auto task = m_Tasks.Receive();
		if (!task.has_value()) {
			return;
		}

		try {
			(*task)();
		} catch (const std::exception& ex) {
			Locator::getLogger()->error(
			  "Exception in {} worker: {}", m_PoolName, ex.what());
		} catch (...) {
			Locator::getLogger()->error("Exception in {} worker: ?????",
										m_PoolName);
		}
	}
}
