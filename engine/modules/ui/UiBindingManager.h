#pragma once

#include <unordered_map>
#include <cstddef>
#include <vector>

#include "UiAnimationManager.h"
#include "UiBindingTypes.h"
#include "UiDocument.h"

class UiAccessibilityManager;

class UiBindingManager
{
    public:
    void clear();

    UiBindingId bind(UiDocument&             document,
                     UiAnimationManager&     animationManager,
                     UiBindingDesc           desc,
                     UiAccessibilityManager* accessibilityManager = nullptr);
    bool        unbind(UiBindingId bindingId);
    uint32_t    unbindTarget(UiHandle target);
    uint32_t    unbindSubtree(const UiDocument& document, UiHandle root);
    uint32_t    unbindMount(UiMountId mountId);
    void        pruneInvalidNodes(const UiDocument& document);

    UiBindingFrameResult update(UiDocument&             document,
                                UiAnimationManager&     animationManager,
                                UiAccessibilityManager* accessibilityManager = nullptr);

    std::size_t              activeCount() const;
    std::vector<UiBindingId> bindingsForTarget(UiHandle target) const;

    private:
    struct UiBinding
    {
        UiBindingId    id = UI_INVALID_BINDING;
        UiBindingDesc  desc;
        UiBindingValue lastValue;
        uint64_t       lastRevision = 0;
        bool           initialized  = false;
    };

    bool sourceAlive(const UiBindingSource& source) const;
    bool evaluateAndApply(UiBinding&              binding,
                          UiDocument&             document,
                          UiAnimationManager&     animationManager,
                          UiAccessibilityManager* accessibilityManager,
                          bool                    initial);
    bool animate(UiBinding&              binding,
                 UiDocument&             document,
                 UiAnimationManager&     animationManager,
                 UiAnimationProperty     property,
                 const UiAnimationValue& to,
                 bool                    initial) const;

    std::unordered_map<UiBindingId, UiBinding> bindings;
    UiBindingId                                nextBindingId = UI_INVALID_BINDING + 1;
};
