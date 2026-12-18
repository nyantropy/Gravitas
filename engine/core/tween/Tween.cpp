#include "Tween.h"

#include <cmath>

namespace gts::tween
{
    float applyEase(TweenEase ease, float progress)
    {
        progress = std::clamp(progress, 0.0f, 1.0f);

        switch (ease)
        {
        case TweenEase::EaseInQuad:
            return progress * progress;
        case TweenEase::EaseOutQuad:
            return 1.0f - (1.0f - progress) * (1.0f - progress);
        case TweenEase::EaseInOutQuad:
            return progress < 0.5f ? 2.0f * progress * progress : 1.0f - std::pow(-2.0f * progress + 2.0f, 2.0f) * 0.5f;
        case TweenEase::SmoothStep:
            return progress * progress * (3.0f - 2.0f * progress);
        case TweenEase::Linear:
        default:
            return progress;
        }
    }
} // namespace gts::tween
