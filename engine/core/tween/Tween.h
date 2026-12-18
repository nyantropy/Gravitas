#pragma once

#include <array>
#include "types/EnumName.h"

#include <algorithm>

namespace gts::tween
{
    enum class TweenEase
    {
        Linear = 0,
        EaseInQuad,
        EaseOutQuad,
        EaseInOutQuad,
        SmoothStep
    };

    inline constexpr std::array tweenEaseNames{gts::EnumName{TweenEase::Linear, "Linear"},
                                               gts::EnumName{TweenEase::EaseInQuad, "EaseInQuad"},
                                               gts::EnumName{TweenEase::EaseOutQuad, "EaseOutQuad"},
                                               gts::EnumName{TweenEase::EaseInOutQuad, "EaseInOutQuad"},
                                               gts::EnumName{TweenEase::SmoothStep, "SmoothStep"}};

    float applyEase(TweenEase ease, float progress);

    template <typename T> inline T lerp(const T& from, const T& to, float progress)
    {
        return from + (to - from) * progress;
    }

    template <typename T> class Tween
    {
        public:
        void start(const T& from, const T& to, float seconds, TweenEase inEase = TweenEase::SmoothStep)
        {
            fromValue       = from;
            toValue         = to;
            currentValue    = from;
            durationSeconds = std::max(0.0f, seconds);
            elapsedSeconds  = 0.0f;
            ease            = inEase;
            active          = durationSeconds > 0.0f;
            completed       = !active;

            if (!active)
                currentValue = toValue;
        }

        bool update(float dt)
        {
            if (!active)
                return false;

            elapsedSeconds         = std::min(durationSeconds, elapsedSeconds + std::max(0.0f, dt));
            const float normalized = durationSeconds <= 0.0f ? 1.0f : elapsedSeconds / durationSeconds;
            currentValue           = lerp(fromValue, toValue, applyEase(ease, normalized));

            if (elapsedSeconds < durationSeconds)
                return false;

            currentValue = toValue;
            active       = false;
            completed    = true;
            return true;
        }

        void finish()
        {
            currentValue   = toValue;
            elapsedSeconds = durationSeconds;
            active         = false;
            completed      = true;
        }

        void clear()
        {
            *this = Tween<T>{};
        }

        const T& value() const
        {
            return currentValue;
        }

        const T& target() const
        {
            return toValue;
        }

        float elapsed() const
        {
            return elapsedSeconds;
        }

        float duration() const
        {
            return durationSeconds;
        }

        float progress() const
        {
            if (durationSeconds <= 0.0f)
                return 1.0f;

            return std::clamp(elapsedSeconds / durationSeconds, 0.0f, 1.0f);
        }

        bool isActive() const
        {
            return active;
        }

        bool isComplete() const
        {
            return completed;
        }

        private:
        T         fromValue{};
        T         toValue{};
        T         currentValue{};
        float     durationSeconds = 0.0f;
        float     elapsedSeconds  = 0.0f;
        TweenEase ease            = TweenEase::SmoothStep;
        bool      active          = false;
        bool      completed       = true;
    };
} // namespace gts::tween
