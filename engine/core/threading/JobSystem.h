#pragma once

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <limits>
#include <mutex>
#include <thread>
#include <vector>

namespace gts
{
    class JobSystem
    {
        public:
        explicit JobSystem(std::uint32_t workerCount);
        ~JobSystem();

        JobSystem(const JobSystem&)            = delete;
        JobSystem& operator=(const JobSystem&) = delete;

        std::uint32_t workerCount() const noexcept;

        // The caller participates. The callable stays borrowed until all indices finish.
        template <typename Task>
        void parallelFor(std::uint32_t count,
                         Task&&        task,
                         std::uint32_t maxWorkers = std::numeric_limits<std::uint32_t>::max())
        {
            dispatch(count, std::ref(task), maxWorkers);
        }

        private:
        struct Batch;
        void dispatch(std::uint32_t count, const std::function<void(std::uint32_t)>& task, std::uint32_t maxWorkers);
        void workerLoop(std::uint32_t index);
        void stopWorkers();

        std::vector<std::thread>             workers;
        std::mutex                           mutex;
        std::vector<std::condition_variable> workAvailable;
        std::condition_variable              workersFinished;
        bool                                 stopping    = false;
        Batch*                               active      = nullptr;
        std::uint64_t                        generation  = 0;
        std::uint32_t                        helperLimit = 0;
        std::uint32_t                        running     = 0;
    };
} // namespace gts
