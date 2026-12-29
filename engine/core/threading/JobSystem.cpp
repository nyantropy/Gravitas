#include "JobSystem.h"

#include <algorithm>
#include <atomic>
#include <exception>
#include <stdexcept>
#include <utility>

namespace gts
{
    namespace
    {
        thread_local const JobSystem* executing = nullptr;
    }

    struct JobSystem::Batch
    {
        const std::uint32_t                       count;
        const std::function<void(std::uint32_t)>& task;
        std::atomic<std::uint64_t>                next{0};
        std::mutex                                errorMutex;
        std::uint32_t                             firstFailure = count;
        std::exception_ptr                        error;

        Batch(std::uint32_t count, const std::function<void(std::uint32_t)>& task) : count(count), task(task) {}

        void run(const JobSystem& jobs) noexcept
        {
            const auto* previous = std::exchange(executing, &jobs);
            for (;;)
            {
                const auto index = next.fetch_add(1, std::memory_order_relaxed);
                if (index >= count)
                    break;
                try
                {
                    task(static_cast<std::uint32_t>(index));
                }
                catch (...)
                {
                    std::lock_guard lock(errorMutex);
                    if (index < firstFailure)
                    {
                        firstFailure = static_cast<std::uint32_t>(index);
                        error        = std::current_exception();
                    }
                }
            }
            executing = previous;
        }
    };

    JobSystem::JobSystem(std::uint32_t workerCount) : workAvailable(workerCount)
    {
        workers.reserve(workerCount);
        try
        {
            for (std::uint32_t i = 0; i < workerCount; ++i)
                workers.emplace_back(&JobSystem::workerLoop, this, i);
        }
        catch (...)
        {
            stopWorkers();
            throw;
        }
    }

    JobSystem::~JobSystem()
    {
        stopWorkers();
    }

    void JobSystem::stopWorkers()
    {
        {
            std::lock_guard lock(mutex);
            stopping = true;
        }
        for (auto& signal : workAvailable)
            signal.notify_one();
        for (auto& worker : workers)
            worker.join();
    }

    std::uint32_t JobSystem::workerCount() const noexcept
    {
        return static_cast<std::uint32_t>(workers.size());
    }

    void
    JobSystem::dispatch(std::uint32_t count, const std::function<void(std::uint32_t)>& task, std::uint32_t maxWorkers)
    {
        if (count == 0)
            return;

        Batch batch(count, task);
        if (executing == this)
        {
            // Nested work cannot wait for the participants already running its parent.
            batch.run(*this);
        }
        else
        {
            const auto       helpers = std::min({workerCount(), maxWorkers, count - 1});
            std::unique_lock lock(mutex);
            if (active)
                throw std::logic_error("Overlapping job dispatches on one JobSystem");

            active      = &batch;
            helperLimit = helpers;
            ++generation;
            lock.unlock();

            // Reuse the same workers for short batches. Wider calls can still wake the entire set.
            for (std::uint32_t i = 0; i < helpers; ++i)
                workAvailable[i].notify_one();
            batch.run(*this);

            // A late wake must not acquire the stack-owned batch after this point.
            lock.lock();
            helperLimit = 0;
            workersFinished.wait(lock,
                                 [this]
                                 {
                                     return running == 0;
                                 });
            active = nullptr;
        }
        if (batch.error)
            std::rethrow_exception(batch.error);
    }

    void JobSystem::workerLoop(std::uint32_t index)
    {
        std::uint64_t    observed = 0;
        std::unique_lock lock(mutex);
        for (;;)
        {
            workAvailable[index].wait(lock,
                                      [&]
                                      {
                                          return stopping || (index < helperLimit && observed != generation);
                                      });
            if (stopping)
                return;

            observed = generation;
            ++running;
            auto& batch = *active;
            lock.unlock();
            batch.run(*this);
            lock.lock();
            if (--running == 0)
                workersFinished.notify_one();
        }
    }
} // namespace gts
