#include "UiAnimationManager.h"

#include <cstddef>
#include "UiPropertyAccess.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "UiNode.h"

void UiAnimationManager::clear()
{
    animations.clear();
    propertyAnimations.clear();
    nextAnimationId = UI_INVALID_ANIMATION + 1;
}

UiAnimationId UiAnimationManager::animate(UiDocument& document, UiAnimationDesc desc)
{
    if (desc.target == UI_INVALID_HANDLE || document.findNode(desc.target) == nullptr)
        return UI_INVALID_ANIMATION;

    UiAnimationValue from = desc.from.value_or(currentValue(document, desc.target, desc.property));
    if (from.index() != desc.to.index())
        return UI_INVALID_ANIMATION;

    cancel(document, desc.target, desc.property, false);

    const UiAnimationId id       = nextAnimationId++;
    const float         duration = std::max(0.0f, desc.timing.durationSeconds);
    const float         delay    = std::max(0.0f, desc.timing.delaySeconds);

    if (desc.timing.snapToEnd || (duration <= 0.0f && delay <= 0.0f))
    {
        gts::ui::detail::setUiAnimationProperty(document, desc.target, desc.property, desc.to);
        if (desc.onFinished)
            desc.onFinished(id, true);
        return id;
    }

    UiAnimation animation;
    animation.id                     = id;
    animation.target                 = desc.target;
    animation.property               = desc.property;
    animation.from                   = from;
    animation.to                     = desc.to;
    animation.timing                 = desc.timing;
    animation.timing.durationSeconds = duration;
    animation.timing.delaySeconds    = delay;
    animation.onFinished             = std::move(desc.onFinished);
    animation.delayRemaining         = delay;
    startRun(animation);

    gts::ui::detail::setUiAnimationProperty(document, animation.target, animation.property, animation.from);

    propertyAnimations[propertyKey(animation.target, animation.property)] = id;
    animations.emplace(id, std::move(animation));
    return id;
}

UiAnimationId UiAnimationManager::animateOpacity(UiDocument&              document,
                                                 UiHandle                 target,
                                                 float                    opacity,
                                                 const UiAnimationTiming& timing)
{
    UiAnimationDesc desc;
    desc.target   = target;
    desc.property = UiAnimationProperty::Opacity;
    desc.to       = std::clamp(opacity, 0.0f, 1.0f);
    desc.timing   = timing;
    return animate(document, std::move(desc));
}

std::vector<UiAnimationId> UiAnimationManager::transitionStyleState(
    UiDocument& document, const UiTheme& theme, UiHandle target, UiStyleState state, const UiStyleTransitionDesc& desc)
{
    std::vector<UiAnimationId> ids;
    const UiNode*              node = document.findNode(target);
    if (node == nullptr)
        return ids;

    UiComputedStyle actualStyle;
    theme.resolveNodeStyle(node->style, node->state, actualStyle);

    UiComputedStyle fromStateStyle = actualStyle;
    if (desc.fromState)
    {
        UiStyle fromStyle            = node->style;
        fromStyle.useStyleState      = true;
        fromStyle.styleState         = *desc.fromState;
        fromStyle.useBackgroundColor = false;
        fromStyle.useForegroundColor = false;
        fromStyle.useOpacity         = false;
        theme.resolveNodeStyle(fromStyle, node->state, fromStateStyle);
    }

    UiStyle targetStyle            = node->style;
    targetStyle.useStyleState      = true;
    targetStyle.styleState         = state;
    targetStyle.useBackgroundColor = false;
    targetStyle.useForegroundColor = false;
    targetStyle.useOpacity         = false;

    UiComputedStyle resolvedTargetStyle;
    theme.resolveNodeStyle(targetStyle, node->state, resolvedTargetStyle);
    document.setStyle(target, targetStyle);

    const UiComputedStyle& currentBackgroundStyle =
        (node->style.useBackgroundColor || isAnimating(target, UiAnimationProperty::BackgroundColor)) ? actualStyle
                                                                                                      : fromStateStyle;
    const UiComputedStyle& currentForegroundStyle =
        (node->style.useForegroundColor || isAnimating(target, UiAnimationProperty::ForegroundColor)) ? actualStyle
                                                                                                      : fromStateStyle;
    const UiComputedStyle& currentOpacityStyle =
        (node->style.useOpacity || isAnimating(target, UiAnimationProperty::Opacity)) ? actualStyle : fromStateStyle;

    if (desc.animateBackground && (currentBackgroundStyle.hasBackgroundColor || currentBackgroundStyle.hasSkin ||
                                   resolvedTargetStyle.hasBackgroundColor || resolvedTargetStyle.hasSkin))
    {
        UiAnimationDesc animation;
        animation.target   = target;
        animation.property = UiAnimationProperty::BackgroundColor;
        animation.from = resolvedBackgroundColor(currentBackgroundStyle,
                                                 currentValue(document, target, UiAnimationProperty::BackgroundColor));
        animation.to   = resolvedBackgroundColor(resolvedTargetStyle, *animation.from);
        animation.timing = desc.timing;
        ids.push_back(animate(document, std::move(animation)));
    }

    if (desc.animateForeground && (currentForegroundStyle.hasForegroundColor || resolvedTargetStyle.hasForegroundColor))
    {
        UiAnimationDesc animation;
        animation.target   = target;
        animation.property = UiAnimationProperty::ForegroundColor;
        animation.from = resolvedForegroundColor(currentForegroundStyle,
                                                 currentValue(document, target, UiAnimationProperty::ForegroundColor));
        animation.to   = resolvedForegroundColor(resolvedTargetStyle, *animation.from);
        animation.timing = desc.timing;
        ids.push_back(animate(document, std::move(animation)));
    }

    if (desc.animateOpacity && (currentOpacityStyle.hasOpacity || resolvedTargetStyle.hasOpacity))
    {
        UiAnimationDesc animation;
        animation.target   = target;
        animation.property = UiAnimationProperty::Opacity;
        animation.from   = currentOpacityStyle.hasOpacity ? std::clamp(currentOpacityStyle.opacity, 0.0f, 1.0f) : 1.0f;
        animation.to     = resolvedTargetStyle.hasOpacity ? std::clamp(resolvedTargetStyle.opacity, 0.0f, 1.0f) : 1.0f;
        animation.timing = desc.timing;
        ids.push_back(animate(document, std::move(animation)));
    }

    ids.erase(std::remove(ids.begin(), ids.end(), UI_INVALID_ANIMATION), ids.end());
    return ids;
}

bool UiAnimationManager::cancel(UiDocument& document, UiAnimationId animationId, bool complete)
{
    return finish(document, animationId, complete, complete);
}

uint32_t UiAnimationManager::cancel(UiDocument& document, UiHandle target, bool complete)
{
    std::vector<UiAnimationId> ids;
    for (const auto& [id, animation] : animations)
    {
        if (animation.target == target)
            ids.push_back(id);
    }

    uint32_t cancelled = 0;
    for (UiAnimationId id : ids)
    {
        if (cancel(document, id, complete))
            ++cancelled;
    }
    return cancelled;
}

uint32_t UiAnimationManager::cancel(UiDocument& document, UiHandle target, UiAnimationProperty property, bool complete)
{
    const auto it = propertyAnimations.find(propertyKey(target, property));
    if (it == propertyAnimations.end())
        return 0;

    return cancel(document, it->second, complete) ? 1u : 0u;
}

uint32_t UiAnimationManager::cancelSubtree(UiDocument& document, UiHandle root, bool complete)
{
    if (root == UI_INVALID_HANDLE)
        return 0;

    std::vector<UiAnimationId> ids;
    for (const auto& [id, animation] : animations)
    {
        if (animation.target == root || document.isDescendantOf(animation.target, root))
            ids.push_back(id);
    }

    uint32_t cancelled = 0;
    for (UiAnimationId id : ids)
    {
        if (cancel(document, id, complete))
            ++cancelled;
    }
    return cancelled;
}

void UiAnimationManager::pruneInvalidNodes(UiDocument& document)
{
    std::vector<UiAnimationId> ids;
    for (const auto& [id, animation] : animations)
    {
        if (document.findNode(animation.target) == nullptr)
            ids.push_back(id);
    }

    for (UiAnimationId id : ids)
        finish(document, id, false, false);
}

UiAnimationFrameResult UiAnimationManager::update(UiDocument& document, float dt)
{
    UiAnimationFrameResult result;
    if (animations.empty())
        return result;

    pruneInvalidNodes(document);
    const float step = std::max(0.0f, dt);

    std::vector<UiAnimationId> ids;
    ids.reserve(animations.size());
    for (const auto& [id, _] : animations)
        ids.push_back(id);
    std::sort(ids.begin(), ids.end());

    for (UiAnimationId id : ids)
    {
        auto it = animations.find(id);
        if (it == animations.end())
            continue;

        UiAnimation& animation = it->second;
        if (document.findNode(animation.target) == nullptr)
        {
            finish(document, id, false, false);
            ++result.cancelled;
            continue;
        }

        if (animation.delayRemaining > 0.0f)
        {
            animation.delayRemaining = std::max(0.0f, animation.delayRemaining - step);
            if (animation.delayRemaining > 0.0f)
                continue;
        }

        if (animation.timing.durationSeconds <= 0.0f)
        {
            gts::ui::detail::setUiAnimationProperty(
                document, animation.target, animation.property, animation.reversed ? animation.from : animation.to);
            finish(document, id, true, false);
            ++result.updated;
            ++result.completed;
            continue;
        }

        const bool       runComplete = animation.progress.update(step);
        const float      progress = animation.reversed ? 1.0f - animation.progress.value() : animation.progress.value();
        const float      t        = std::clamp(progress, 0.0f, 1.0f);
        UiAnimationValue value    = animation.to;
        if (const auto* from = std::get_if<float>(&animation.from))
            value = gts::tween::lerp(*from, std::get<float>(animation.to), t);
        else if (const auto* from = std::get_if<UiVec2>(&animation.from))
        {
            const auto& to = std::get<UiVec2>(animation.to);
            value          = UiVec2{gts::tween::lerp(from->x, to.x, t), gts::tween::lerp(from->y, to.y, t)};
        }
        else if (const auto* from = std::get_if<UiColor>(&animation.from))
        {
            const auto& to = std::get<UiColor>(animation.to);
            value          = UiColor{gts::tween::lerp(from->r, to.r, t),
                                     gts::tween::lerp(from->g, to.g, t),
                                     gts::tween::lerp(from->b, to.b, t),
                                     gts::tween::lerp(from->a, to.a, t)};
        }
        gts::ui::detail::setUiAnimationProperty(document, animation.target, animation.property, value);
        ++result.updated;

        if (!runComplete)
            continue;

        const bool repeats = animation.timing.loop || animation.completedRuns < animation.timing.repeatCount;
        if (repeats)
        {
            ++animation.completedRuns;
            if (animation.timing.pingPong)
                animation.reversed = !animation.reversed;
            startRun(animation);
            continue;
        }

        finish(document, id, true, false);
        ++result.completed;
    }

    result.active = static_cast<uint32_t>(animations.size());
    return result;
}

bool UiAnimationManager::isAnimating(UiHandle target) const
{
    for (const auto& [_, animation] : animations)
    {
        if (animation.target == target)
            return true;
    }
    return false;
}

bool UiAnimationManager::isAnimating(UiHandle target, UiAnimationProperty property) const
{
    return propertyAnimations.find(propertyKey(target, property)) != propertyAnimations.end();
}

UiAnimationValue
UiAnimationManager::currentValue(const UiDocument& document, UiHandle target, UiAnimationProperty property) const
{
    const UiNode* node = document.findNode(target);
    if (node == nullptr)
        return 0.0f;

    switch (property)
    {
    case UiAnimationProperty::Opacity:
        return node->style.useOpacity ? std::clamp(node->style.opacity, 0.0f, 1.0f) : 1.0f;

    case UiAnimationProperty::BackgroundColor:
        if (node->style.useBackgroundColor)
            return node->style.backgroundColor;
        if (const auto* rect = std::get_if<UiRectData>(&node->payload))
            return rect->color;
        return UiColor{};

    case UiAnimationProperty::ForegroundColor:
        if (node->style.useForegroundColor)
            return node->style.foregroundColor;
        if (const auto* text = std::get_if<UiTextData>(&node->payload))
            return text->color;
        return UiColor{};

    case UiAnimationProperty::RectColor:
        if (const auto* rect = std::get_if<UiRectData>(&node->payload))
            return rect->color;
        return UiColor{};

    case UiAnimationProperty::TextColor:
        if (const auto* text = std::get_if<UiTextData>(&node->payload))
            return text->color;
        return UiColor{};

    case UiAnimationProperty::ImageTint:
        if (const auto* image = std::get_if<UiImageData>(&node->payload))
            return image->tint;
        return UiColor{};

    case UiAnimationProperty::NineSliceTint:
        if (const auto* slice = std::get_if<UiNineSliceData>(&node->payload))
            return slice->tint;
        return UiColor{};

    case UiAnimationProperty::LayoutOffsetMin:
        return node->layout.offsetMin;

    case UiAnimationProperty::LayoutOffsetMax:
        return node->layout.offsetMax;

    case UiAnimationProperty::LayoutAnchorMin:
        return node->layout.anchorMin;

    case UiAnimationProperty::LayoutAnchorMax:
        return node->layout.anchorMax;

    case UiAnimationProperty::LayoutFixedSize:
        return UiVec2{node->layout.fixedWidth, node->layout.fixedHeight};

    case UiAnimationProperty::LayoutContentOffset:
        return node->layout.contentOffset;
    }

    return 0.0f;
}

void UiAnimationManager::startRun(UiAnimation& animation)
{
    animation.progress.start(0.0f, 1.0f, std::max(0.0f, animation.timing.durationSeconds), animation.timing.ease);
}

bool UiAnimationManager::finish(UiDocument& document, UiAnimationId animationId, bool completed, bool completeToEnd)
{
    auto it = animations.find(animationId);
    if (it == animations.end())
        return false;

    UiAnimation animation = std::move(it->second);
    if (completeToEnd)
    {
        gts::ui::detail::setUiAnimationProperty(
            document, animation.target, animation.property, animation.reversed ? animation.from : animation.to);
    }

    propertyAnimations.erase(propertyKey(it->second.target, it->second.property));
    animations.erase(it);
    if (animation.onFinished)
        animation.onFinished(animationId, completed);
    return true;
}

uint64_t UiAnimationManager::propertyKey(UiHandle target, UiAnimationProperty property) const
{
    return (static_cast<uint64_t>(target) << 32u) | static_cast<uint64_t>(static_cast<uint8_t>(property));
}

UiColor UiAnimationManager::resolvedBackgroundColor(const UiComputedStyle&  style,
                                                    const UiAnimationValue& fallback) const
{
    if (style.hasSkin && style.skin.type == UiPanelSkinType::SolidColor)
        return style.skin.color;
    if (style.hasBackgroundColor)
        return style.backgroundColor;
    if (const auto* color = std::get_if<UiColor>(&fallback))
        return *color;
    return UiColor{};
}

UiColor UiAnimationManager::resolvedForegroundColor(const UiComputedStyle&  style,
                                                    const UiAnimationValue& fallback) const
{
    if (style.hasForegroundColor)
        return style.foregroundColor;
    if (const auto* color = std::get_if<UiColor>(&fallback))
        return *color;
    return UiColor{};
}

bool UiAnimationManager::active() const
{
    return !animations.empty();
}

std::size_t UiAnimationManager::activeCount() const
{
    return animations.size();
}
