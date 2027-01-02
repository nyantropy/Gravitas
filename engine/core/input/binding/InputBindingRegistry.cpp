#include "InputBindingRegistry.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <unordered_set>
#include <utility>

#include "GtsKey.h"

namespace
{
    template <typename T> void hashCombine(size_t& seed, const T& value)
    {
        seed ^= std::hash<T>{}(value) + 0x9e3779b9u + (seed << 6u) + (seed >> 2u);
    }

} // namespace

ModifierFlags InputBindingRegistry::modifierFlagForKey(GtsKey key)
{
    switch (key)
    {
    case GtsKey::LeftShift:
    case GtsKey::RightShift:
        return ModifierFlags::Shift;
    case GtsKey::LeftCtrl:
    case GtsKey::RightCtrl:
        return ModifierFlags::Ctrl;
    case GtsKey::LeftAlt:
    case GtsKey::RightAlt:
        return ModifierFlags::Alt;
    case GtsKey::LeftSuper:
    case GtsKey::RightSuper:
        return ModifierFlags::Super;
    default:
        return ModifierFlags::None;
    }
}

bool InputBindingRegistry::ConsumedInput::operator==(const ConsumedInput& other) const
{
    return type == other.type && code == other.code && axisIndex == other.axisIndex &&
           std::fabs(axisDirection - other.axisDirection) < 0.0001f;
}

void InputBindingRegistry::bindDefaults(std::span<const InputBinding> defaults)
{
    std::unordered_set<std::string> existingActions;
    for (const auto& binding : bindings)
        existingActions.insert(binding.action);
    for (const auto& binding : defaults)
    {
        if (!existingActions.contains(binding.action))
            bind(binding);
    }
}

void InputBindingRegistry::bind(const InputBinding& binding)
{
    if (binding.action.empty())
        return;

    const auto existing = std::find(bindings.begin(), bindings.end(), binding);
    if (existing != bindings.end())
        return;

    bindings.push_back(binding);
    rebuildActionIndex();
    clearSimulationEdges();
}

void InputBindingRegistry::bind(const std::string& action,
                                InputTrigger       trigger,
                                ActivationMode     mode,
                                const std::string& context,
                                PausePolicy        pausePolicy)
{
    bind(InputBinding{action, trigger, mode, context, pausePolicy, false});
}

void InputBindingRegistry::unbind(const std::string& action, const InputTrigger& trigger)
{
    std::erase_if(bindings,
                  [&](const InputBinding& binding)
                  {
                      return binding.action == action && binding.trigger == trigger;
                  });
    rebuildActionIndex();
    clearSimulationEdges();
}

void InputBindingRegistry::allowModifiersWhileHeld(const std::string& action, const std::string& heldAction)
{
    modifierRoutes[action] = heldAction;
}

void InputBindingRegistry::unbindAll(const std::string& action)
{
    modifierRoutes.erase(action);
    std::erase_if(bindings,
                  [&](const InputBinding& binding)
                  {
                      return binding.action == action;
                  });
    rebuildActionIndex();
    clearSimulationEdges();
}

void InputBindingRegistry::rebind(const std::string&  action,
                                  const InputTrigger& oldTrigger,
                                  const InputTrigger& newTrigger)
{
    for (auto& binding : bindings)
    {
        if (binding.action == action && binding.trigger == oldTrigger)
        {
            binding.trigger = newTrigger;
        }
    }
    rebuildActionIndex();
    clearSimulationEdges();
}

void InputBindingRegistry::loadBindings(const std::vector<InputBinding>& newBindings)
{
    modifierRoutes.clear();
    bindings = newBindings;
    rebuildActionIndex();
    clearSimulationEdges();
}

std::vector<InputBinding> InputBindingRegistry::exportBindings() const
{
    return bindings;
}

void InputBindingRegistry::clearAllBindings()
{
    modifierRoutes.clear();
    bindings.clear();
    bindingsByAction.clear();
    clearActionRuntimeState();
}

void InputBindingRegistry::pushContext(const std::string& context)
{
    if (context.empty())
        return;

    pendingContextOps.push_back({PendingContextOpType::Push, context});
}

void InputBindingRegistry::popContext(const std::string& context)
{
    if (context.empty())
        return;

    pendingContextOps.push_back({PendingContextOpType::Pop, context});
}

void InputBindingRegistry::clearContextStack()
{
    pendingContextOps.push_back({PendingContextOpType::Clear, {}});
}

bool InputBindingRegistry::isContextActive(const std::string& context) const
{
    if (context.empty())
        return true;

    return std::find(activeContexts.begin(), activeContexts.end(), context) != activeContexts.end();
}

bool InputBindingRegistry::isPressed(const std::string& action) const
{
    const ActionState& state = actionStateFor(action);
    return state.alwaysActive.pressed() || (!paused && state.gameplay.pressed());
}

bool InputBindingRegistry::isHeld(const std::string& action) const
{
    const ActionState& state = actionStateFor(action);
    return state.alwaysActive.current || (!paused && state.gameplay.current);
}

bool InputBindingRegistry::isReleased(const std::string& action) const
{
    const ActionState& state = actionStateFor(action);
    return state.alwaysActive.released() || (!paused && state.gameplay.released());
}

float InputBindingRegistry::axisValue(const std::string& action) const
{
    const ActionState& state = actionStateFor(action);
    if (paused)
        return state.alwaysActive.axisCurrent;

    const float gameplayValue = state.gameplay.axisCurrent;
    const float alwaysValue   = state.alwaysActive.axisCurrent;
    return std::fabs(alwaysValue) > std::fabs(gameplayValue) ? alwaysValue : gameplayValue;
}

bool InputBindingRegistry::isSimulationPressed(const std::string& action) const
{
    const SimulationEdgeState& edges = simulationEdgesFor(action);
    return edges.alwaysActivePressed > 0 || (!paused && edges.gameplayPressed > 0);
}

bool InputBindingRegistry::isSimulationReleased(const std::string& action) const
{
    const SimulationEdgeState& edges = simulationEdgesFor(action);
    return edges.alwaysActiveReleased > 0 || (!paused && edges.gameplayReleased > 0);
}

std::span<const GtsKeyEvent> InputBindingRegistry::keyboardEvents() const
{
    return frameKeyboardEvents;
}

double InputBindingRegistry::mouseX() const
{
    return currentMouseX;
}

double InputBindingRegistry::mouseY() const
{
    return currentMouseY;
}

double InputBindingRegistry::scrollX() const
{
    return currentScrollX;
}

double InputBindingRegistry::scrollY() const
{
    return currentScrollY;
}

std::optional<InputTrigger> InputBindingRegistry::getLastPressedTrigger() const
{
    return lastPressedTrigger;
}

void InputBindingRegistry::setPaused(bool pausedValue)
{
    if (paused != pausedValue)
        clearSimulationEdges();
    paused = pausedValue;
}

bool InputBindingRegistry::isPaused() const
{
    return paused;
}

glm::dvec2 InputBindingRegistry::requestRelativeMouse()
{
    captureMouse = true;
    return mouseMotion;
}

bool InputBindingRegistry::relativeMouseRequested() const
{
    return captureMouse;
}

void InputBindingRegistry::update(const InputSnapshot&              rawInput,
                                  glm::dvec2                        relativeMotion,
                                  std::span<const std::string_view> keyboardActions)
{
    mouseMotion                     = relativeMouseRequested() ? relativeMotion : glm::dvec2{};
    captureMouse                    = false;
    const bool hadPendingContextOps = !pendingContextOps.empty();
    for (const auto& op : pendingContextOps)
    {
        switch (op.type)
        {
        case PendingContextOpType::Push:
        {
            std::erase(activeContexts, op.context);
            activeContexts.push_back(op.context);
            break;
        }
        case PendingContextOpType::Pop:
            std::erase(activeContexts, op.context);
            break;
        case PendingContextOpType::Clear:
            activeContexts.clear();
            break;
        }
    }

    pendingContextOps.clear();
    if (hadPendingContextOps)
        clearActionRuntimeState();
    routingConflicts.clear();
    const auto events = rawInput.keyboardEvents();
    frameKeyboardEvents.assign(events.begin(), events.end());
    currentMouseX  = rawInput.mouseX();
    currentMouseY  = rawInput.mouseY();
    currentScrollX = rawInput.scrollX();
    currentScrollY = rawInput.scrollY();

    const ModifierFlags currentModifiers = rawInput.modifiers;
    lastPressedTrigger.reset();
    // Keep a key with its owner through release, even if focus leaves while it is held.
    const bool capturing = !keyboardActions.empty();
    for (int keyCode = static_cast<int>(GtsKey::Unknown) + 1; keyCode < static_cast<int>(GtsKey::COUNT); ++keyCode)
    {
        const auto key = static_cast<GtsKey>(keyCode);
        if (capturing)
        {
            capturedKeys[keyCode] = rawInput.isKeyDown(key);
            continue;
        }
        if (!rawInput.isKeyPressed(key))
            continue;

        capturedKeys.reset(keyCode);
        if (lastPressedTrigger)
            continue;

        const ModifierFlags modifiers = currentModifiers & ~modifierFlagForKey(key);

        lastPressedTrigger = InputTrigger{InputTrigger::Type::Key, keyCode, modifiers};
    }

    if (!lastPressedTrigger.has_value())
    {
        for (int button = 0; button < MaxMouseButtons; ++button)
        {
            if (!rawInput.isMouseButtonPressed(button))
                continue;

            lastPressedTrigger = InputTrigger{InputTrigger::Type::MouseButton, button, currentModifiers};
            break;
        }
    }

    for (auto& [action, state] : actionStates)
    {
        state.gameplay.beginFrame();
        state.alwaysActive.beginFrame();
    }

    std::unordered_set<ConsumedInput, ConsumedInputHash> consumed;
    consumed.reserve(bindings.size());
    std::array<std::unordered_set<std::string>, 2> queuedPressedActions;
    std::array<std::unordered_set<std::string>, 2> queuedReleasedActions;

    struct TriggerGroup
    {
        std::vector<const InputBinding*> candidates;
        const std::string*               owner = nullptr;
        std::vector<std::string>         conflicts;

        void add(const InputBinding& binding)
        {
            candidates.push_back(&binding);
            if (binding.passthrough)
                return;
            if (!owner)
                owner = &binding.action;
            else if (*owner != binding.action)
                conflicts.push_back(binding.action);
        }
    };

    const auto processContext = [&](const std::string& context)
    {
        std::unordered_map<ConsumedInput, TriggerGroup, ConsumedInputHash> groups;
        std::vector<const InputBinding*>                                   routed;
        for (const auto& binding : bindings)
        {
            if (binding.context != context)
                continue;
            if (paused && binding.pausePolicy == PausePolicy::Gameplay)
                continue;
            ModifierFlags effectiveModifiers = currentModifiers;
            if (binding.trigger.type == InputTrigger::Type::Key)
                effectiveModifiers =
                    effectiveModifiers & ~modifierFlagForKey(static_cast<GtsKey>(binding.trigger.code));

            if (!isTriggerActive(rawInput, binding.trigger, ActivationMode::Held) &&
                !isTriggerActive(rawInput, binding.trigger, ActivationMode::Pressed) &&
                !isTriggerActive(rawInput, binding.trigger, ActivationMode::Released))
                continue;
            if (binding.trigger.type == InputTrigger::Type::Key)
            {
                if (capturing && std::ranges::find(keyboardActions, binding.action) == keyboardActions.end())
                    continue;
                if (!capturing && capturedKeys[binding.trigger.code])
                    continue;
            }

            const ConsumedInput consumedInput{
                binding.trigger.type, binding.trigger.code, binding.trigger.axisIndex, binding.trigger.axisDirection};
            if (consumed.contains(consumedInput))
                continue;

            if (effectiveModifiers != binding.trigger.modifiers)
            {
                if (modifierRoutes.contains(binding.action) &&
                    (effectiveModifiers & binding.trigger.modifiers) == binding.trigger.modifiers)
                {
                    auto chord = binding.trigger;
                    chord.modifiers = effectiveModifiers;
                    if (!getActionForTrigger(chord, context))
                        routed.push_back(&binding);
                }
                continue;
            }

            groups[consumedInput].add(binding);
        }

        // Only an exact, routed hold can supply modifiers in this context.
        // Resolve all exceptions before inserting any, so they cannot activate each other.
        std::erase_if(routed,
                      [&](const InputBinding* binding)
                      {
                          const auto& held = modifierRoutes.at(binding->action);
                          for (const auto& [physical, group] : groups)
                              for (const auto* candidate : group.candidates)
                                  if (candidate->action == held && candidate->mode == ActivationMode::Held &&
                                      (candidate->passthrough || group.conflicts.empty()) &&
                                      isTriggerActive(rawInput, candidate->trigger, ActivationMode::Held))
                                      return false;
                          return true;
                      });
        for (const auto* binding : routed)
        {
            const auto& trigger = binding->trigger;
            groups[{trigger.type, trigger.code, trigger.axisIndex, trigger.axisDirection}].add(*binding);
        }

        for (auto& [physicalInput, group] : groups)
        {
            if (group.owner)
                consumed.insert(physicalInput);
            const bool passthroughOnly = !group.conflicts.empty();
            if (passthroughOnly)
            {
                auto& actions = group.conflicts;
                actions.push_back(*group.owner);
                std::ranges::sort(actions);
                actions.erase(std::unique(actions.begin(), actions.end()), actions.end());
                routingConflicts.push_back({context, physicalInput.type, physicalInput.code, std::move(actions)});
            }

            for (const auto* candidate : group.candidates)
            {
                const auto& binding = *candidate;
                if (passthroughOnly && !binding.passthrough)
                    continue;

                ActionState& actionState = actionStates[binding.action];
                const size_t policyIndex = binding.pausePolicy == PausePolicy::AlwaysActive ? 1 : 0;
                PolicyState& policyState =
                    binding.pausePolicy == PausePolicy::AlwaysActive ? actionState.alwaysActive : actionState.gameplay;
                if (isTriggerActive(rawInput, binding.trigger, binding.mode))
                {
                    policyState.current = true;
                    if (binding.mode == ActivationMode::Pressed &&
                        queuedPressedActions[policyIndex].insert(binding.action).second)
                    {
                        queueSimulationEdge(binding);
                    }
                    else if (binding.mode == ActivationMode::Released &&
                             queuedReleasedActions[policyIndex].insert(binding.action).second)
                    {
                        queueSimulationEdge(binding);
                    }
                }
                else if (binding.mode == ActivationMode::Held &&
                         binding.trigger.type == InputTrigger::Type::MouseButton &&
                         rawInput.isMouseButtonPressed(binding.trigger.code) &&
                         rawInput.isMouseButtonReleased(binding.trigger.code))
                {
                    // A complete click between polls has both edges but no held state.
                    policyState.mouseClick = true;
                }

                const bool  heldKey    = binding.mode == ActivationMode::Held &&
                                         binding.trigger.type == InputTrigger::Type::Key &&
                                         rawInput.isKeyDown(static_cast<GtsKey>(binding.trigger.code));
                const float signalAxis = heldKey ? 1.0f : 0.0f;
                if (std::fabs(signalAxis) > std::fabs(policyState.axisCurrent))
                    policyState.axisCurrent = signalAxis;
            }
        }
    };

    for (auto it = activeContexts.rbegin(); it != activeContexts.rend(); ++it)
        processContext(*it);

    processContext("");
    std::sort(routingConflicts.begin(),
              routingConflicts.end(),
              [](const auto& lhs, const auto& rhs)
              {
                  if (lhs.context != rhs.context)
                      return lhs.context < rhs.context;
                  if (lhs.type != rhs.type)
                      return lhs.type < rhs.type;
                  if (lhs.code != rhs.code)
                      return lhs.code < rhs.code;
                  return lhs.actions < rhs.actions;
              });
}

void InputBindingRegistry::finishSimulationTick()
{
    for (auto& [_, edge] : simulationEdges)
    {
        if (edge.gameplayPressed > 0)
            --edge.gameplayPressed;
        if (edge.gameplayReleased > 0)
            --edge.gameplayReleased;
        if (edge.alwaysActivePressed > 0)
            --edge.alwaysActivePressed;
        if (edge.alwaysActiveReleased > 0)
            --edge.alwaysActiveReleased;
    }
}

void InputBindingRegistry::clearSimulationEdges()
{
    for (auto& [_, edge] : simulationEdges)
        edge = {};
}

std::vector<InputTrigger> InputBindingRegistry::getTriggersForAction(const std::string& action) const
{
    std::vector<InputTrigger> result;
    const auto                it = bindingsByAction.find(action);
    if (it == bindingsByAction.end())
        return result;

    result.reserve(it->second.size());
    for (size_t index : it->second)
        result.push_back(bindings[index].trigger);
    return result;
}

std::optional<std::string> InputBindingRegistry::getActionForTrigger(const InputTrigger& trigger,
                                                                     const std::string&  context) const
{
    for (const auto& binding : bindings)
    {
        if (binding.trigger != trigger)
            continue;
        if (binding.context != context)
            continue;
        return binding.action;
    }

    if (!context.empty())
    {
        for (const auto& binding : bindings)
        {
            if (binding.trigger == trigger && binding.context.empty())
                return binding.action;
        }
    }

    return std::nullopt;
}

std::vector<std::string> InputBindingRegistry::getAllActions() const
{
    std::vector<std::string> actions;
    actions.reserve(bindingsByAction.size());
    for (const auto& [action, _] : bindingsByAction)
        actions.push_back(action);
    std::sort(actions.begin(), actions.end());
    return actions;
}

std::vector<InputBinding> InputBindingRegistry::getBindingsForContext(const std::string& context) const
{
    std::vector<InputBinding> result;
    for (const auto& binding : bindings)
    {
        if (binding.context == context)
            result.push_back(binding);
    }
    return result;
}

std::optional<InputBindingRegistry::BindingConflict>
InputBindingRegistry::checkConflict(const InputTrigger& trigger, const std::string& context) const
{
    for (const auto& binding : bindings)
    {
        if (binding.trigger == trigger && binding.context == context)
            return BindingConflict{binding.action, binding.context, binding.trigger};
    }

    return std::nullopt;
}

void InputBindingRegistry::rebuildActionIndex()
{
    bindingsByAction.clear();
    bindingsByAction.reserve(bindings.size());

    for (size_t i = 0; i < bindings.size(); ++i)
    {
        bindingsByAction[bindings[i].action].push_back(i);
        actionStates.try_emplace(bindings[i].action);
        simulationEdges.try_emplace(bindings[i].action);
    }
}

void InputBindingRegistry::queueSimulationEdge(const InputBinding& binding)
{
    auto&      edge         = simulationEdges[binding.action];
    const bool alwaysActive = binding.pausePolicy == PausePolicy::AlwaysActive;
    uint32_t&  pressed      = alwaysActive ? edge.alwaysActivePressed : edge.gameplayPressed;
    uint32_t&  released     = alwaysActive ? edge.alwaysActiveReleased : edge.gameplayReleased;
    uint32_t&  counter      = binding.mode == ActivationMode::Pressed ? pressed : released;
    if (counter < std::numeric_limits<uint32_t>::max())
        ++counter;
}

void InputBindingRegistry::clearActionRuntimeState()
{
    routingConflicts.clear();
    for (auto& [_, state] : actionStates)
        state = {};
    clearSimulationEdges();
    lastPressedTrigger.reset();
}

bool InputBindingRegistry::isTriggerActive(const InputSnapshot& rawInput,
                                           const InputTrigger&  trigger,
                                           ActivationMode       mode)
{
    if (trigger.type != InputTrigger::Type::Key && trigger.type != InputTrigger::Type::MouseButton)
        return false;

    switch (mode)
    {
    case ActivationMode::Pressed:
        if (trigger.type == InputTrigger::Type::MouseButton)
            return rawInput.isMouseButtonPressed(trigger.code);
        return rawInput.isKeyPressed(static_cast<GtsKey>(trigger.code));
    case ActivationMode::Released:
        if (trigger.type == InputTrigger::Type::MouseButton)
            return rawInput.isMouseButtonReleased(trigger.code);
        return rawInput.isKeyReleased(static_cast<GtsKey>(trigger.code));
    case ActivationMode::Held:
        if (trigger.type == InputTrigger::Type::MouseButton)
            return rawInput.isMouseButtonDown(trigger.code);
        return rawInput.isKeyDown(static_cast<GtsKey>(trigger.code));
    case ActivationMode::Repeated:
        return false;
    }
    return false;
}

const InputBindingRegistry::ActionState& InputBindingRegistry::actionStateFor(const std::string& action) const
{
    const auto               found = actionStates.find(action);
    static const ActionState inactive;
    return found == actionStates.end() ? inactive : found->second;
}

const InputBindingRegistry::SimulationEdgeState&
InputBindingRegistry::simulationEdgesFor(const std::string& action) const
{
    const auto                       found = simulationEdges.find(action);
    static const SimulationEdgeState inactive;
    return found == simulationEdges.end() ? inactive : found->second;
}

void InputBindingRegistry::PolicyState::beginFrame()
{
    previous    = current;
    current     = false;
    mouseClick  = false;
    axisCurrent = 0.0f;
}

bool InputBindingRegistry::PolicyState::pressed() const
{
    return !previous && (current || mouseClick);
}

bool InputBindingRegistry::PolicyState::released() const
{
    return !current && (previous || mouseClick);
}

const std::vector<InputBindingRegistry::RoutingConflict>& InputBindingRegistry::getRoutingConflicts() const
{
    return routingConflicts;
}

size_t InputBindingRegistry::ConsumedInputHash::operator()(const ConsumedInput& input) const
{
    size_t seed = 0;
    hashCombine(seed, static_cast<int>(input.type));
    hashCombine(seed, input.code);
    hashCombine(seed, input.axisIndex);
    hashCombine(seed, static_cast<int>(input.axisDirection * 10000.0f));
    return seed;
}
