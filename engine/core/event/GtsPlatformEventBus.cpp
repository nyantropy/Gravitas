#include "GtsPlatformEventBus.h"

void GtsPlatformEventBus::dispatch()
{
    auto pending = std::move(queue);
    queue.clear();

    for (auto& [key, events] : pending)
    {
        const auto it = listeners.find(key);
        if (it == listeners.end())
            continue;

        // Snapshot so subscribe/unsubscribe during dispatch is safe.
        const auto snapshot = it->second;
        for (const auto& event : events)
        {
            const void* payload = event.get();
            for (const auto& [id, handler] : snapshot)
                handler(payload);
        }
    }
}
