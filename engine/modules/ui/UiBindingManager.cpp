#include "UiBindingManager.h"

#include <cstddef>
#include "UiPropertyAccess.h"

#include <algorithm>
#include <utility>

#include "UiAccessibilityManager.h"

void UiBindingManager::clear()
{
    bindings.clear();
    nextBindingId = UI_INVALID_BINDING + 1;
}

UiBindingId UiBindingManager::bind(UiDocument&             document,
                                   UiAnimationManager&     animationManager,
                                   UiBindingDesc           desc,
                                   UiAccessibilityManager* accessibilityManager)
{
    if (desc.target == UI_INVALID_HANDLE || desc.source.read == nullptr || document.findNode(desc.target) == nullptr ||
        !sourceAlive(desc.source))
    {
        return UI_INVALID_BINDING;
    }

    UiBinding binding;
    binding.id   = nextBindingId++;
    binding.desc = std::move(desc);

    const UiBindingId bindingId = binding.id;
    bindings.emplace(bindingId, std::move(binding));

    if (bindings.at(bindingId).desc.applyImmediately)
    {
        if (!evaluateAndApply(bindings.at(bindingId), document, animationManager, accessibilityManager, true))
        {
            bindings.erase(bindingId);
            return UI_INVALID_BINDING;
        }
    }

    return bindingId;
}

bool UiBindingManager::unbind(UiBindingId bindingId)
{
    return bindings.erase(bindingId) > 0;
}

uint32_t UiBindingManager::unbindTarget(UiHandle target)
{
    uint32_t removed = 0;
    for (auto it = bindings.begin(); it != bindings.end();)
    {
        if (it->second.desc.target == target)
        {
            it = bindings.erase(it);
            ++removed;
        }
        else
        {
            ++it;
        }
    }
    return removed;
}

uint32_t UiBindingManager::unbindSubtree(const UiDocument& document, UiHandle root)
{
    if (root == UI_INVALID_HANDLE)
        return 0;

    uint32_t removed = 0;
    for (auto it = bindings.begin(); it != bindings.end();)
    {
        const UiHandle target = it->second.desc.target;
        if (target == root || document.isDescendantOf(target, root))
        {
            it = bindings.erase(it);
            ++removed;
        }
        else
        {
            ++it;
        }
    }
    return removed;
}

uint32_t UiBindingManager::unbindMount(UiMountId mountId)
{
    if (mountId == UI_INVALID_MOUNT)
        return 0;

    uint32_t removed = 0;
    for (auto it = bindings.begin(); it != bindings.end();)
    {
        if (it->second.desc.ownerMount == mountId)
        {
            it = bindings.erase(it);
            ++removed;
        }
        else
        {
            ++it;
        }
    }
    return removed;
}

void UiBindingManager::pruneInvalidNodes(const UiDocument& document)
{
    for (auto it = bindings.begin(); it != bindings.end();)
    {
        if (document.findNode(it->second.desc.target) == nullptr || !sourceAlive(it->second.desc.source))
            it = bindings.erase(it);
        else
            ++it;
    }
}

UiBindingFrameResult UiBindingManager::update(UiDocument&             document,
                                              UiAnimationManager&     animationManager,
                                              UiAccessibilityManager* accessibilityManager)
{
    UiBindingFrameResult     result;
    std::vector<UiBindingId> ids;
    ids.reserve(bindings.size());
    for (const auto& [id, _] : bindings)
        ids.push_back(id);
    std::sort(ids.begin(), ids.end());

    for (UiBindingId id : ids)
    {
        auto it = bindings.find(id);
        if (it == bindings.end())
            continue;

        UiBinding& binding = it->second;
        if (document.findNode(binding.desc.target) == nullptr || !sourceAlive(binding.desc.source))
        {
            bindings.erase(it);
            ++result.removed;
            continue;
        }

        ++result.evaluated;
        if (evaluateAndApply(binding, document, animationManager, accessibilityManager, false))
            ++result.applied;
    }

    result.active = static_cast<uint32_t>(bindings.size());
    return result;
}

std::vector<UiBindingId> UiBindingManager::bindingsForTarget(UiHandle target) const
{
    std::vector<UiBindingId> result;
    for (const auto& [id, binding] : bindings)
    {
        if (binding.desc.target == target)
            result.push_back(id);
    }
    std::sort(result.begin(), result.end());
    return result;
}

bool UiBindingManager::sourceAlive(const UiBindingSource& source) const
{
    return source.alive == nullptr || source.alive();
}

bool UiBindingManager::evaluateAndApply(UiBinding&              binding,
                                        UiDocument&             document,
                                        UiAnimationManager&     animationManager,
                                        UiAccessibilityManager* accessibilityManager,
                                        bool                    initial)
{
    if (binding.desc.source.read == nullptr || !sourceAlive(binding.desc.source))
        return false;

    const uint64_t revision = binding.desc.source.revision == nullptr ? 0 : binding.desc.source.revision();
    if (binding.initialized && binding.desc.source.revision != nullptr && revision == binding.lastRevision)
        return false;

    UiBindingValue value = binding.desc.source.read();
    if (binding.desc.transform)
        value = binding.desc.transform(value);

    if (binding.initialized && value == binding.lastValue)
    {
        binding.lastRevision = revision;
        return false;
    }

    bool           applied = false;
    const UiHandle target  = binding.desc.target;
    const UiNode*  node    = document.findNode(target);
    if (node == nullptr)
        return false;

    switch (binding.desc.property)
    {
    case UiBindableProperty::Text:
    {
        if (node->type != UiNodeType::Text)
            break;
        UiTextData data =
            std::holds_alternative<UiTextData>(node->payload) ? std::get<UiTextData>(node->payload) : UiTextData{};
        data.text = binding.desc.formatter ? binding.desc.formatter(value) : uiBindingValueToString(value);
        applied   = document.setPayload(target, data);
        break;
    }
    case UiBindableProperty::Visible:
    case UiBindableProperty::Enabled:
    case UiBindableProperty::Interactable:
    {
        bool flag = false;
        if (!uiBindingValueAsBool(value, flag))
            break;
        UiStateFlags state = node->state;
        if (binding.desc.property == UiBindableProperty::Visible)
            state.visible = flag;
        else if (binding.desc.property == UiBindableProperty::Enabled)
            state.enabled = flag;
        else
            state.interactable = flag;
        if (!flag && binding.desc.property != UiBindableProperty::Interactable)
        {
            state.hovered = false;
            state.focused = false;
            state.pressed = false;
        }
        applied = document.setState(target, state);
        break;
    }
    case UiBindableProperty::Opacity:
    {
        float opacity = 1.0f;
        if (!uiBindingValueAsFloat(value, opacity))
            break;
        opacity = std::clamp(opacity, 0.0f, 1.0f);
        applied = animate(binding, document, animationManager, UiAnimationProperty::Opacity, opacity, initial) ||
                  gts::ui::detail::setUiAnimationProperty(document, target, UiAnimationProperty::Opacity, opacity);
        break;
    }
    case UiBindableProperty::Progress:
    {
        float progress = 0.0f;
        if (!uiBindingValueAsFloat(value, progress))
            break;
        progress            = std::clamp(progress, 0.0f, 1.0f);
        UiLayoutSpec layout = node->layout;
        layout.positionMode = UiPositionMode::Anchored;
        layout.widthMode    = UiSizeMode::FromAnchors;
        layout.heightMode   = UiSizeMode::FromAnchors;
        if (layout.anchorMax.y <= layout.anchorMin.y)
            layout.anchorMax.y = 1.0f;
        layout.anchorMax.x = progress;
        applied            = animate(binding,
                                     document,
                                     animationManager,
                                     UiAnimationProperty::LayoutAnchorMax,
                                     UiVec2{progress, layout.anchorMax.y},
                                     initial) ||
                             document.setLayout(target, layout);
        break;
    }
    case UiBindableProperty::RectColor:
    case UiBindableProperty::TextColor:
    case UiBindableProperty::ImageTint:
    {
        UiColor color;
        if (!uiBindingValueAsColor(value, color))
            break;
        UiAnimationProperty property = UiAnimationProperty::ImageTint;
        if (binding.desc.property == UiBindableProperty::RectColor)
            property = UiAnimationProperty::RectColor;
        else if (binding.desc.property == UiBindableProperty::TextColor)
            property = UiAnimationProperty::TextColor;
        applied = animate(binding, document, animationManager, property, color, initial) ||
                  gts::ui::detail::setUiAnimationProperty(document, target, property, color);
        break;
    }
    case UiBindableProperty::ImageAsset:
    {
        const auto* image = std::get_if<UiImageData>(&node->payload);
        if (image == nullptr)
            break;
        UiImageData data = *image;
        data.imageAsset  = uiBindingValueToString(value);
        applied          = document.setPayload(target, data);
        break;
    }
    case UiBindableProperty::StyleClass:
    {
        UiStyle style    = node->style;
        style.styleClass = uiBindingValueToString(value);
        applied          = document.setStyle(target, style);
        break;
    }
    case UiBindableProperty::Layout:
    {
        if (const auto* layout = std::get_if<UiLayoutSpec>(&value))
            applied = document.setLayout(target, *layout);
        break;
    }
    case UiBindableProperty::LayoutOffsetMin:
    case UiBindableProperty::LayoutOffsetMax:
    case UiBindableProperty::LayoutAnchorMin:
    case UiBindableProperty::LayoutAnchorMax:
    case UiBindableProperty::LayoutFixedSize:
    case UiBindableProperty::LayoutContentOffset:
    {
        UiVec2 vector;
        if (!uiBindingValueAsVec2(value, vector))
            break;
        UiAnimationProperty property;
        switch (binding.desc.property)
        {
        case UiBindableProperty::LayoutOffsetMin:
            property = UiAnimationProperty::LayoutOffsetMin;
            break;
        case UiBindableProperty::LayoutOffsetMax:
            property = UiAnimationProperty::LayoutOffsetMax;
            break;
        case UiBindableProperty::LayoutAnchorMin:
            property = UiAnimationProperty::LayoutAnchorMin;
            break;
        case UiBindableProperty::LayoutAnchorMax:
            property = UiAnimationProperty::LayoutAnchorMax;
            break;
        case UiBindableProperty::LayoutFixedSize:
            property = UiAnimationProperty::LayoutFixedSize;
            break;
        case UiBindableProperty::LayoutContentOffset:
            property = UiAnimationProperty::LayoutContentOffset;
            break;
        default:
            return false;
        }
        applied = animate(binding, document, animationManager, property, vector, initial) ||
                  gts::ui::detail::setUiAnimationProperty(document, target, property, vector);
        break;
    }
    }

    if (applied)
    {
        binding.lastValue    = value;
        binding.lastRevision = revision;
        binding.initialized  = true;
        if (accessibilityManager != nullptr)
        {
            const UiHandle accessibilityTarget = binding.desc.accessibilityTarget == UI_INVALID_HANDLE
                                                     ? binding.desc.target
                                                     : binding.desc.accessibilityTarget;
            accessibilityManager->applyBindingValue(document, accessibilityTarget, binding.desc.property, value);
        }
    }
    return applied;
}

bool UiBindingManager::animate(UiBinding&              binding,
                               UiDocument&             document,
                               UiAnimationManager&     animationManager,
                               UiAnimationProperty     property,
                               const UiAnimationValue& to,
                               bool                    initial) const
{
    if (!binding.desc.animation || (initial && !binding.desc.animateInitial))
        return false;

    UiAnimationDesc animation;
    animation.target   = binding.desc.target;
    animation.property = property;
    animation.to       = to;
    animation.timing   = *binding.desc.animation;
    return animationManager.animate(document, std::move(animation)) != UI_INVALID_ANIMATION;
}

std::size_t UiBindingManager::activeCount() const
{
    return bindings.size();
}
