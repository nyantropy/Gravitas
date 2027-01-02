#pragma once

#include <bitset>
#include <cstdint>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "GlmConfig.h"
#include "GtsKey.h"
#include "GtsKeyEvent.h"
#include "InputBinding.h"
#include "InputSnapshot.h"

class InputBindingRegistry
{
    public:
    static constexpr int MaxMouseButtons = 8;
    void bind(const InputBinding& binding);
    void bindDefaults(std::span<const InputBinding> defaults);
    void bind(const std::string& action,
              InputTrigger       trigger,
              ActivationMode     mode        = ActivationMode::Pressed,
              const std::string& context     = "",
              PausePolicy        pausePolicy = PausePolicy::Gameplay);

    void unbind(const std::string& action, const InputTrigger& trigger);
    void unbindAll(const std::string& action);
    void allowModifiersWhileHeld(const std::string& action, const std::string& heldAction);
    void rebind(const std::string& action, const InputTrigger& oldTrigger, const InputTrigger& newTrigger);

    void                      loadBindings(const std::vector<InputBinding>& bindings);
    std::vector<InputBinding> exportBindings() const;
    void                      clearAllBindings();

    void pushContext(const std::string& context);
    void popContext(const std::string& context);
    void clearContextStack();
    bool isContextActive(const std::string& context) const;

    bool                        isPressed(const std::string& action) const;
    bool                        isHeld(const std::string& action) const;
    bool                        isReleased(const std::string& action) const;
    bool                        isSimulationPressed(const std::string& action) const;
    bool                        isSimulationReleased(const std::string& action) const;
    float                       axisValue(const std::string& action) const;
    std::span<const GtsKeyEvent> keyboardEvents() const;
    double                      mouseX() const;
    double                      mouseY() const;
    double                      scrollX() const;
    double                      scrollY() const;
    std::optional<InputTrigger> getLastPressedTrigger() const;

    void setPaused(bool paused);
    bool isPaused() const;

    static ModifierFlags modifierFlagForKey(GtsKey key);

    glm::dvec2 requestRelativeMouse();
    bool       relativeMouseRequested() const;
    void       update(const InputSnapshot&              rawInput,
                      glm::dvec2                        relativeMotion  = {},
                      std::span<const std::string_view> keyboardActions = {});
    void finishSimulationTick();
    void clearSimulationEdges();

    struct RoutingConflict
    {
        std::string              context;
        InputTrigger::Type       type;
        int                      code;
        std::vector<std::string> actions;
    };

    const std::vector<RoutingConflict>& getRoutingConflicts() const;

    std::vector<InputTrigger>  getTriggersForAction(const std::string& action) const;
    std::optional<std::string> getActionForTrigger(const InputTrigger& trigger, const std::string& context = "") const;
    std::vector<std::string>   getAllActions() const;
    std::vector<InputBinding>  getBindingsForContext(const std::string& context) const;

    struct BindingConflict
    {
        std::string  existingAction;
        std::string  existingContext;
        InputTrigger trigger;
    };

    std::optional<BindingConflict> checkConflict(const InputTrigger& trigger, const std::string& context) const;

    private:
    struct PolicyState
    {
        bool  current     = false;
        bool  previous    = false;
        bool  mouseClick  = false;
        float axisCurrent = 0.0f;
        void  beginFrame();
        bool  pressed() const;
        bool  released() const;
    };

    struct ActionState
    {
        PolicyState gameplay;
        PolicyState alwaysActive;
    };

    struct SimulationEdgeState
    {
        uint32_t gameplayPressed      = 0;
        uint32_t gameplayReleased     = 0;
        uint32_t alwaysActivePressed  = 0;
        uint32_t alwaysActiveReleased = 0;
    };

    enum class PendingContextOpType
    {
        Push,
        Pop,
        Clear
    };

    struct PendingContextOp
    {
        PendingContextOpType type = PendingContextOpType::Push;
        std::string          context;
    };

    struct ConsumedInput
    {
        InputTrigger::Type type          = InputTrigger::Type::Key;
        int                code          = 0;
        int                axisIndex     = -1;
        float              axisDirection = 0.0f;

        bool operator==(const ConsumedInput& other) const;
    };

    struct ConsumedInputHash
    {
        size_t operator()(const ConsumedInput& input) const;
    };

    std::unordered_map<std::string, std::string>          modifierRoutes;
    std::vector<InputBinding>                            bindings;
    std::vector<RoutingConflict>                         routingConflicts;
    std::vector<std::string>                             activeContexts;
    std::vector<PendingContextOp>                        pendingContextOps;
    std::unordered_map<std::string, ActionState>         actionStates;
    std::unordered_map<std::string, SimulationEdgeState> simulationEdges;
    std::unordered_map<std::string, std::vector<size_t>> bindingsByAction;
    bool                                                 paused         = false;
    bool                                                 captureMouse   = false;
    glm::dvec2                                           mouseMotion{};
    double                                               currentMouseX  = 0.0;
    double                                               currentMouseY  = 0.0;
    std::vector<GtsKeyEvent>                             frameKeyboardEvents;
    std::bitset<static_cast<size_t>(GtsKey::COUNT)>      capturedKeys;
    double                                               currentScrollX = 0.0;
    double                                               currentScrollY = 0.0;
    std::optional<InputTrigger>                          lastPressedTrigger;

    void rebuildActionIndex();
    void queueSimulationEdge(const InputBinding& binding);
    void clearActionRuntimeState();

    static bool        isTriggerActive(const InputSnapshot& rawInput, const InputTrigger& trigger, ActivationMode mode);
    const ActionState& actionStateFor(const std::string& action) const;
    const SimulationEdgeState& simulationEdgesFor(const std::string& action) const;
};
