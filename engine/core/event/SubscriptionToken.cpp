#include "SubscriptionToken.h"

#include <utility>

SubscriptionToken::~SubscriptionToken()
{
    if (unsubscribeFn)
        unsubscribeFn();
}

SubscriptionToken::SubscriptionToken(SubscriptionToken&& other) noexcept
    : unsubscribeFn(std::exchange(other.unsubscribeFn, nullptr))
{
}

SubscriptionToken& SubscriptionToken::operator=(SubscriptionToken&& other) noexcept
{
    if (this != &other)
    {
        if (unsubscribeFn)
            unsubscribeFn();
        unsubscribeFn = std::exchange(other.unsubscribeFn, nullptr);
    }
    return *this;
}

SubscriptionToken::operator bool() const
{
    return unsubscribeFn != nullptr;
}

void SubscriptionToken::release()
{
    unsubscribeFn = nullptr;
}

SubscriptionToken::SubscriptionToken(std::function<void()> fn) : unsubscribeFn(std::move(fn)) {}
