#pragma once

#include <functional>
#include <utility>

// RAII subscription token. Calling the destructor unsubscribes the handler.
// Move-only — no copy. Systems store tokens as members so that subscriptions
// are automatically cleaned up when the system is destroyed (scene teardown).
class SubscriptionToken
{
    public:
    SubscriptionToken() = default;

    ~SubscriptionToken();

    SubscriptionToken(SubscriptionToken&& other) noexcept;

    SubscriptionToken& operator=(SubscriptionToken&& other) noexcept;

    SubscriptionToken(const SubscriptionToken&)            = delete;
    SubscriptionToken& operator=(const SubscriptionToken&) = delete;

    explicit operator bool() const;

    // Release the subscription without calling the unsubscribe function.
    // Use when the bus has already been destroyed and the lambda would dangle.
    void release();

    private:
    // Only authorized bus types may construct a valid token.
    friend class ECSWorld;
    friend class GtsPlatformEventBus;
    explicit SubscriptionToken(std::function<void()> fn);

    std::function<void()> unsubscribeFn;
};
