#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <typeindex>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "SubscriptionToken.h"

// Event bus for platform-layer events such as window resize and raw key input.
//
// Events may originate outside the game loop. They are queued on emit() and
// delivered to all subscribers on the next dispatch() call. The owning adapter
// dispatches once per frame on the main thread.
//
// Use this bus for infrastructure events that cross the platform boundary.
// For ECS gameplay events between game systems, use ECSWorld::publish/subscribe.
//
// Subscription lifetime: subscribe() returns a SubscriptionToken. Hold it as a
// member; the subscription is removed when the token is destroyed. The token is
// safe to destroy after the bus — the weak sentinel prevents a use-after-free.
class GtsPlatformEventBus
{
    // Sentinel shared with every SubscriptionToken lambda. When the bus is
    // destroyed, m_alive expires and token destructors skip the unsubscribe.
    // Declared first so it is destroyed last (reverse declaration order).
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);

    using ListenerEntry = std::pair<uint64_t, std::function<void(const void*)>>;
    using QueuedEvent   = std::unique_ptr<void, void (*)(void*)>;
    std::unordered_map<std::type_index, std::vector<ListenerEntry>> listeners;
    std::unordered_map<std::type_index, std::vector<QueuedEvent>>   queue;
    uint64_t                                                        nextId = 1;

    public:
    GtsPlatformEventBus()                                      = default;
    GtsPlatformEventBus(const GtsPlatformEventBus&)            = delete;
    GtsPlatformEventBus& operator=(const GtsPlatformEventBus&) = delete;
    GtsPlatformEventBus(GtsPlatformEventBus&&)                 = delete;
    GtsPlatformEventBus& operator=(GtsPlatformEventBus&&)      = delete;

    // Queue an event for delivery on the next dispatch() call.
    // Call from event callbacks on the owning thread.
    template <typename Event> void emit(Event&& event)
    {
        using EventType           = std::decay_t<Event>;
        const std::type_index key = std::type_index(typeid(EventType));

        auto ownedEvent = std::make_unique<EventType>(std::forward<Event>(event));
        queue[key].push_back(QueuedEvent(ownedEvent.release(),
                                         [](void* payload)
                                         {
                                             delete static_cast<EventType*>(payload);
                                         }));
    }

    // Deliver all queued events to subscribers, then clear the queue.
    // Call once per frame from the main thread.
    void dispatch();

    // Subscribe to event type E. Returns a SubscriptionToken that unsubscribes
    // on destruction. Store the token as a member of the subscribing object.
    template <typename E> SubscriptionToken subscribe(std::function<void(const E&)> handler)
    {
        const std::type_index key = std::type_index(typeid(E));
        const uint64_t        id  = nextId++;

        listeners[key].emplace_back(id,
                                    [h = std::move(handler)](const void* payload)
                                    {
                                        h(*static_cast<const E*>(payload));
                                    });

        std::weak_ptr<bool> weakAlive = m_alive;
        return SubscriptionToken(
            [this, key, id, weakAlive = std::move(weakAlive)]()
            {
                if (weakAlive.expired())
                    return;

                const auto it = listeners.find(key);
                if (it == listeners.end())
                    return;

                std::erase_if(it->second,
                              [id](const ListenerEntry& entry)
                              {
                                  return entry.first == id;
                              });
            });
    }
};
