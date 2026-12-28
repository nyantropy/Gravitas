#pragma once

#include <array>
#include <unordered_map>
#include <memory>
#include <typeindex>
#include <typeinfo>
#include <vector>
#include <tuple>
#include <type_traits>
#include <cassert>
#include <functional>
#include <initializer_list>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>
#include <stdexcept>

#include "Archetype.h"
#include "Entity.h"
#include "ECSSimulationSystem.h"
#include "ECSControllerSystem.h"
#include "EcsExecutionSelection.h"
#include "SubscriptionToken.h"

namespace gts::ecs
{
    class WorldStorage;
}

// Integrated ECS world with component storage, systems, and an event bus.
// Simulation systems run at a fixed tick rate; controller systems run every frame.
// The event bus uses immediate dispatch: publish<E>() calls handlers synchronously.
// SubscriptionTokens RAII-unsubscribe on destruction — store them as system members.
template <typename... Components> class ECSQuery;

class ECSWorld
{
    public:
    // Teardown callbacks release external state by world identity only. They
    // must not access ECS storage, register more callbacks, or throw.
    using TeardownCallback = void (*)(ECSWorld&) noexcept;

    class EntityCommandBuffer
    {
        public:
        explicit EntityCommandBuffer(ECSWorld& world);

        Entity createEntity();

        void destroyEntity(Entity entity);

        template <typename Component> void addComponent(Entity entity, const Component& component)
        {
            world.enqueueStructuralCommand(
                [entity, component](ECSWorld& world)
                {
                    world.addComponent<Component>(entity, component);
                });
        }

        template <typename... Components> void insertComponents(Entity entity, const Components&... components)
        {
            world.enqueueStructuralCommand(
                [entity, components...](ECSWorld& world)
                {
                    if (entity.id >= world.entityLocations.size() || !world.entityLocations[entity.id].isAssigned())
                        throw std::invalid_argument("Cannot insert components into a missing entity");
                    world.insertComponents(entity, world.getEntitySignature(entity), components...);
                });
        }

        template <typename Component> void removeComponent(Entity entity)
        {
            world.enqueueStructuralCommand(
                [entity](ECSWorld& world)
                {
                    world.removeComponent<Component>(entity);
                });
        }

        template <typename Component, typename... Args> Entity createSingleton(Args&&... args)
        {
            Entity entity = createEntity();
            addComponent<Component>(entity, Component{std::forward<Args>(args)...});
            return entity;
        }

        bool empty() const;

        void flush();

        private:
        ECSWorld& world;
    };

    private:
    template <typename... Components> friend class ECSQuery;

    static constexpr uint32_t MAX_SIGNATURE_BITS = ComponentSignature::BitCapacity;

    struct ComponentTypeOps
    {
        std::type_index                                    type = typeid(void);
        std::function<std::unique_ptr<IArchetypeColumn>()> createColumn;
        void (*appendValue)(IArchetypeColumn&, const void*) = nullptr;
    };

    friend class gts::ecs::WorldStorage;

    struct TeardownEntry
    {
        TeardownCallback                       callback;
        const gts::ecs::WorldStorage*          owner;
        std::unique_ptr<void, void (*)(void*)> state;
    };

    struct TeardownCallbacks
    {
        ECSWorld&                  world;
        std::vector<TeardownEntry> callbacks;

        ~TeardownCallbacks();

        void run() noexcept;
    };

    // Declared first so external state is released after all other members
    // on destruction, including components and their removal machinery.
    TeardownCallbacks teardownCallbacks{*this, {}};

    // ── Event bus ─────────────────────────────────────────────────────────
    // m_alive and eventHandlers precede ECS storage so they are destroyed
    // after it (C++ destroys members in reverse declaration order). The
    // identity-only teardown callbacks run after these members as well.
    //
    // m_alive is a shared sentinel: the unsubscribe lambda in each
    // SubscriptionToken holds a weak_ptr to it. If the ECSWorld is fully
    // destroyed before a token (e.g., an external holder outlives the
    // world), the weak_ptr expires and the lambda returns without touching
    // the dead eventHandlers map.
    //
    // For tokens held inside the world (system members), the ordering
    // guarantee alone is sufficient: controllerSystems/simulationSystems
    // are destroyed before eventHandlers, so their token destructors always
    // find a live map.

    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);

    using SubscriptionId = uint64_t;

    struct HandlerEntry
    {
        SubscriptionId                   id;
        std::function<void(const void*)> callback;
    };

    std::unordered_map<std::type_index, std::vector<HandlerEntry>> eventHandlers;
    SubscriptionId                                                 nextSubscriptionId = 1;

    // ── ECS core ──────────────────────────────────────────────────────────

    uint32_t                                                                 nextEntityId = 0;
    std::vector<EntityLocation>                                              entityLocations;
    std::vector<Archetype>                                                   archetypes;
    std::unordered_map<ComponentSignature, uint32_t, ComponentSignatureHash> archetypeIndexBySignature;
    std::array<std::vector<uint32_t>, MAX_SIGNATURE_BITS>                   archetypesByComponent;

    struct RegisteredSimulationSystem
    {
        std::unique_ptr<ECSSimulationSystem> system;
        EcsSystemGroup                       group = EcsSystemGroup{};
    };

    struct RegisteredControllerSystem
    {
        std::unique_ptr<ECSControllerSystem> system;
        EcsSystemGroup                       group = EcsSystemGroup{};
    };

    std::vector<RegisteredSimulationSystem> simulationSystems;
    std::vector<RegisteredControllerSystem> controllerSystems;
    EcsExecutionSelection                   defaultExecutionSelection;
    bool                                    defaultExecutionSelectionConfigured = false;
    std::vector<EcsExecutionSelection>      executionSelectionStack             = {defaultExecutionSelection};
    struct SystemProfile
    {
        float totalMs = 0.0f;
        float maxMs   = 0.0f;
        int   calls   = 0;

        void record(float elapsedMs);
    };
    std::unordered_map<std::string_view, SystemProfile>             simulationProfiles;
    mutable std::vector<std::pair<std::string_view, SystemProfile>> simulationProfilePrintScratch;
    std::unordered_map<std::string_view, SystemProfile>             controllerProfiles;
    mutable std::vector<std::pair<std::string_view, SystemProfile>> controllerProfilePrintScratch;
    std::vector<EcsSystemTimingSample>                              lastControllerTimingSamples;
    std::unordered_map<std::string_view, uint32_t>                  controllerInstanceScratch;

    static void printSystemProfiles(const std::unordered_map<std::string_view, SystemProfile>& profiles,
                                    std::vector<std::pair<std::string_view, SystemProfile>>&   rows,
                                    std::string_view                                           heading);

    void resetControllerTimings();

    void recordControllerTimingSample(
        std::string_view name, EcsSystemGroup group, uint32_t instanceIndex, float updateMs, float commandFlushMs);

    void invokeRemoveCallback(const std::type_index& type, Entity entity, void* componentData);

    std::unordered_map<std::type_index, std::function<void(ECSWorld&, Entity, void*)>> addCallbacks;
    std::unordered_map<std::type_index, std::function<void(ECSWorld&, Entity, void*)>> removeCallbacks;
    std::vector<uint32_t>                                                              forEachScratch;
    std::vector<std::function<void(ECSWorld&)>>                                        deferredStructuralCommands;
    bool                flushingDeferredStructuralCommands = false;
    EntityCommandBuffer commandBuffer;
    uint32_t            nonstructuralTraversalDepth = 0;

    class NonstructuralTraversalScope
    {
        public:
        explicit NonstructuralTraversalScope(ECSWorld& world);

        ~NonstructuralTraversalScope();

        NonstructuralTraversalScope(const NonstructuralTraversalScope&)            = delete;
        NonstructuralTraversalScope& operator=(const NonstructuralTraversalScope&) = delete;

        private:
        ECSWorld& world;
    };

    void requireStructuralMutationAllowed() const;

    template <typename Component> static Component* nonstructuralColumnData(Archetype& archetype)
    {
        using StoredComponent = std::remove_const_t<Component>;
        auto& column =
            static_cast<ArchetypeColumn<StoredComponent>&>(*archetype.columns[componentBitIndex<StoredComponent>()]);
        return &column.get(0);
    }

    Entity reserveDeferredEntity();

    void enqueueStructuralCommand(std::function<void(ECSWorld&)> command);

    void flushDeferredStructuralCommands();

    template <typename Component> Component* tryGetComponentPtr(Entity entity)
    {
        if (!hasSignatureBit<Component>(entity))
            return nullptr;

        if (entity.id >= entityLocations.size())
            return nullptr;

        const auto& location = entityLocations[entity.id];
        if (!location.isAssigned())
            return nullptr;

        Archetype& archetype = archetypes[location.archetypeIndex];
        return static_cast<Component*>(archetype.columns[componentBitIndex<Component>()]->rawPtr(location.rowIndex));
    }

    template <typename Component> const Component* tryGetComponentPtr(Entity entity) const
    {
        if (!hasSignatureBit<Component>(entity))
            return nullptr;

        if (entity.id >= entityLocations.size())
            return nullptr;

        const auto& location = entityLocations[entity.id];
        if (!location.isAssigned())
            return nullptr;

        const Archetype& archetype = archetypes[location.archetypeIndex];
        return static_cast<const Component*>(
            archetype.columns[componentBitIndex<Component>()]->rawPtr(location.rowIndex));
    }

    void invokeAddCallback(const std::type_index& type, Entity entity, void* componentData);

    void ensureEntityLocationCapacity(EntityId id);

    template <typename Component> static uint32_t componentBitIndex()
    {
        static const uint32_t bitIndex = []()
        {
            const uint32_t index    = allocateComponentBit();
            auto&          registry = componentOpsRegistry();
            if (registry.size() <= index)
                registry.resize(index + 1);

            ComponentTypeOps operations;
            operations.type         = std::type_index(typeid(Component));
            operations.createColumn = []()
            {
                return std::make_unique<ArchetypeColumn<Component>>();
            };
            operations.appendValue = [](IArchetypeColumn& destination, const void* value)
            {
                static_cast<ArchetypeColumn<Component>&>(destination).append(*static_cast<const Component*>(value));
            };
            registry[index] = std::move(operations);
            return index;
        }();
        return bitIndex;
    }

    static uint32_t allocateComponentBit();

    static std::vector<ComponentTypeOps>& componentOpsRegistry();

    ComponentSignature getEntitySignature(Entity entity) const;

    template <typename Component> bool hasSignatureBit(Entity entity) const
    {
        return getEntitySignature(entity).test(componentBitIndex<Component>());
    }

    template <typename... Components> static ComponentSignature requiredSignatureMask()
    {
        ComponentSignature mask{};
        ((mask.set(componentBitIndex<Components>())), ...);
        return mask;
    }

    const ComponentTypeOps& componentOpsForBit(uint32_t bitIndex) const;

    const std::vector<uint32_t>& candidateArchetypes(std::initializer_list<uint32_t> bits) const;

    void detachEntityFromArchetype(Entity entity, const EntityLocation& location);

    struct ComponentValue
    {
        uint32_t    bit;
        const void* value;
    };

    void moveEntityToArchetype(Entity                                entity,
                               ComponentSignature                    retained,
                               std::initializer_list<ComponentValue> additions = {});

    template <typename... Components>
    void insertComponents(Entity entity, ComponentSignature retained, const Components&... components)
    {
        moveEntityToArchetype(entity, retained, {{componentBitIndex<Components>(), std::addressof(components)}...});
        // A callback can relocate the row. Resolve each component again before dispatch.
        (invokeAddCallback(typeid(Components), entity, tryGetComponentPtr<Components>(entity)), ...);
    }

    public:
    ECSWorld();

    ECSWorld(const ECSWorld&)            = delete;
    ECSWorld& operator=(const ECSWorld&) = delete;
    ECSWorld(ECSWorld&&)                 = delete;
    ECSWorld& operator=(ECSWorld&&)      = delete;

    ~ECSWorld();

    void registerTeardownCallback(TeardownCallback callback);

    Entity createEntity();

    template <typename... Components> Entity createEntityWith(const Components&... components)
    {
        requireStructuralMutationAllowed();
        const Entity entity{nextEntityId++};
        insertComponents(entity, {}, components...);
        return entity;
    }

    void destroyEntity(Entity e);

    template <typename Component> void addComponent(Entity entity, const Component& component)
    {
        requireStructuralMutationAllowed();
        const auto signature = getEntitySignature(entity);
        if (!signature.test(componentBitIndex<Component>()))
        {
            insertComponents(entity, signature, component);
            return;
        }
        // Replacement keeps the same archetype and row, even when the source aliases this component.
        auto& existing = getComponent<Component>(entity);
        existing       = Component(component);
        invokeAddCallback(typeid(Component), entity, std::addressof(existing));
    }

    template <typename Component> bool hasComponent(Entity entity) const
    {
        return hasSignatureBit<Component>(entity);
    }

    template <typename Component> Component& getComponent(Entity entity)
    {
        assert(hasSignatureBit<Component>(entity) && "Component signature missing for entity");
        auto* component = tryGetComponentPtr<Component>(entity);
        assert(component != nullptr && "Archetype component missing for entity");
        return *component;
    }

    template <typename Component> const Component& getComponent(Entity entity) const
    {
        assert(hasSignatureBit<Component>(entity) && "Component signature missing for entity");
        const auto* component = tryGetComponentPtr<Component>(entity);
        assert(component != nullptr && "Archetype component missing for entity");
        return *component;
    }

    template <typename Component> void removeComponent(Entity entity)
    {
        requireStructuralMutationAllowed();
        if (!hasSignatureBit<Component>(entity))
            return;

        invokeRemoveCallback(std::type_index(typeid(Component)), entity, tryGetComponentPtr<Component>(entity));
        auto retained = getEntitySignature(entity);
        retained.clear(componentBitIndex<Component>());
        moveEntityToArchetype(entity, retained);
    }

    template <typename SystemType, typename... Args>
    SystemType& addSimulationSystem(EcsSystemGroup group, Args&&... args)
    {
        static_assert(std::is_base_of_v<ECSSimulationSystem, SystemType>,
                      "SystemType must derive from ECSSimulationSystem");

        auto system = std::make_unique<SystemType>(std::forward<Args>(args)...);
        system->setDebugName(gts::detail::shortTypeName<SystemType>());
        SystemType& ref = *system;
        simulationSystems.push_back(RegisteredSimulationSystem{std::move(system), group});
        return ref;
    }

    template <typename SystemType, typename... Args>
    SystemType& addControllerSystem(EcsSystemGroup group, Args&&... args)
    {
        static_assert(std::is_base_of_v<ECSControllerSystem, SystemType>,
                      "SystemType must derive from ECSControllerSystem");

        auto system = std::make_unique<SystemType>(std::forward<Args>(args)...);
        system->setDebugName(gts::detail::shortTypeName<SystemType>());
        SystemType& ref = *system;
        controllerSystems.push_back(RegisteredControllerSystem{std::move(system), group});
        return ref;
    }

    template <typename... Components, typename Func> void forEach(Func&& callback)
    {
        query<Components...>().each(std::forward<Func>(callback));
    }

    // Borrows rows until return. Immediate structural mutation of this world
    // is rejected; queued commands stay deferred. References must not escape.
    template <typename... Components, typename Func> void forEachNonstructural(Func&& callback)
    {
        static_assert(sizeof...(Components) > 0);
        static_assert(((!std::is_reference_v<Components> && !std::is_volatile_v<Components>) && ...));
        NonstructuralTraversalScope scope(*this);
        const auto                  requiredMask = requiredSignatureMask<std::remove_const_t<Components>...>();

        for (const auto index : candidateArchetypes({componentBitIndex<std::remove_const_t<Components>>()...}))
        {
            auto& archetype = archetypes[index];
            if (archetype.entities.empty() || !archetype.signature.containsAll(requiredMask))
                continue;

            auto          columns  = std::tuple<Components*...>{nonstructuralColumnData<Components>(archetype)...};
            const Entity* entities = archetype.entities.data();
            const size_t  count    = archetype.entities.size();
            std::apply(
                [&](auto*... componentData)
                {
                    for (size_t row = 0; row < count; ++row)
                        callback(entities[row], componentData[row]...);
                },
                columns);
        }
    }

    // Snapshot iteration explicitly supports structural mutation inside the
    // callback by collecting entity IDs up front. Use this when a system
    // must create/destroy entities or add/remove components while walking a
    // component set. Hot-path systems should migrate to plain query/forEach
    // and remain non-structural.
    template <typename... Components, typename Func> void forEachSnapshot(Func&& callback)
    {
        const auto entities = getAllEntitiesWith<Components...>();
        for (Entity entity : entities)
        {
            if (!(hasComponent<Components>(entity) && ...))
                continue;

            callback(entity, getComponent<Components>(entity)...);
        }
    }

    template <typename... Components> ECSQuery<Components...> query()
    {
        return ECSQuery<Components...>(*this);
    }

    EntityCommandBuffer& commands();

    void flushCommands();

    void updateSimulation(const EcsSimulationContext& ctx);

    void printSimulationProfiles() const;

    void beginControllerFrame(EcsControllerContext& ctx);

    void updateControllers(const EcsControllerContext& ctx);

    const std::vector<EcsSystemTimingSample>& getLastControllerTimingSamples() const;

    void recordExternalControllerTimingSample(std::string_view name,
                                              EcsSystemGroup   group,
                                              float            updateMs,
                                              float            commandFlushMs);

    void printControllerProfiles() const;

    void resetControllerProfiles();

    void resetSimulationProfiles();

    // Policy owners may establish a default without disturbing active entries.
    // The first explicit default wins and survives clear(); core knows no preset.
    bool hasConfiguredDefaultExecutionSelection() const;

    bool configureDefaultExecutionSelection(EcsExecutionSelection selection);

    const EcsExecutionSelection& getCurrentExecutionSelection() const;

    bool shouldExecuteGroup(EcsSystemGroup group) const;

    size_t pushExecutionSelection(EcsExecutionSelection profile);

    bool popExecutionSelection();

    bool popExecutionSelection(std::string_view expectedTopId);

    size_t getExecutionSelectionDepth() const;

    template <typename... Components> std::vector<Entity> getAllEntitiesWith()
    {
        std::vector<Entity> result;
        result.reserve(query<Components...>().estimatedIterationCount());
        query<Components...>().each(
            [&](Entity entity, Components&...)
            {
                result.push_back(entity);
            });
        return result;
    }

    // Destroy all entities, components, systems, and event subscriptions.
    // Call at the start of onLoad when a scene may be reloaded.
    void clear();

    // ------------------------------------------------------------
    // singleton helpers
    // a singleton is just a component type that is guaranteed
    // to exist on exactly one entity
    // this whole feature is a bit experimental, but the bottom line is that not all components
    // need to exist on multiple entities - singletons should be used to share data between different systems
    // as an ecs friendly approach

    template <typename Component> bool hasAny() const
    {
        for (const auto index : archetypesByComponent[componentBitIndex<Component>()])
        {
            if (!archetypes[index].entities.empty())
                return true;
        }
        return false;
    }

    template <typename Component> Entity getSingletonEntity() const
    {
        [[maybe_unused]] uint32_t count = 0;
        Entity                    result{};
        for (const auto index : archetypesByComponent[componentBitIndex<Component>()])
        {
            const auto& archetype = archetypes[index];
            count += static_cast<uint32_t>(archetype.entities.size());
            if (!archetype.entities.empty())
                result = archetype.entities[0];
        }
        assert(count > 0 && "Singleton component does not exist");
        assert(count == 1 && "More than one singleton component exists");
        return result;
    }

    template <typename Component> Component& getSingleton()
    {
        Entity e = getSingletonEntity<Component>();
        return getComponent<Component>(e);
    }

    template <typename Component> const Component& getSingleton() const
    {
        Entity e = getSingletonEntity<Component>();
        return getComponent<Component>(e);
    }

    // convenience helper for scene/world setup
    // creates the singleton component on a new entity
    // and enforces that only one exists
    template <typename Component, typename... Args> Component& createSingleton(Args&&... args)
    {
        // make sure we do not accidentally create more than one
        assert(!hasAny<Component>() && "Singleton component already exists");

        Entity e = createEntity();
        addComponent<Component>(e, Component{std::forward<Args>(args)...});
        return getComponent<Component>(e);
    }

    // ------------------------------------------------------------

    size_t getEntityCount() const;

    size_t getSimulationSystemCount() const;

    size_t getControllerSystemCount() const;

    template <typename Component, typename Callback> void registerAddCallback(Callback&& callback)
    {
        addCallbacks[std::type_index(typeid(Component))] =
            [callback = std::forward<Callback>(callback)](ECSWorld& world, Entity entity, void* componentData)
        {
            callback(world, entity, *static_cast<Component*>(componentData));
        };
    }

    template <typename Component, typename Callback> void registerRemoveCallback(Callback&& callback)
    {
        removeCallbacks[std::type_index(typeid(Component))] =
            [callback = std::forward<Callback>(callback)](ECSWorld& world, Entity entity, void* componentData)
        {
            callback(world, entity, *static_cast<Component*>(componentData));
        };
    }

    // ── Event bus ─────────────────────────────────────────────────────────

    // Publish an event immediately. All subscribed handlers are called
    // synchronously before publish() returns.
    //
    // Snapshot semantics: the handler list is copied before iteration.
    //   - Handlers added during dispatch are NOT called in the current pass.
    //   - Handlers removed during dispatch (token destroyed inside a handler)
    //     still run for the current event; the live list is updated after the
    //     snapshot was taken so iteration is unaffected.
    //   - Recursive publish() calls (a handler calling publish()) work
    //     correctly: each nested call takes its own independent snapshot.
    //   - Publishing to a type with no subscribers is a no-op (no allocation).
    template <typename E> void publish(const E& event)
    {
        const std::type_index key = std::type_index(typeid(E));
        const auto            it  = eventHandlers.find(key);
        if (it == eventHandlers.end())
            return;

        // Snapshot the handler list so subscribe/unsubscribe during dispatch
        // does not invalidate the iteration.
        const auto  snapshot = it->second;
        const void* payload  = &event;
        for (const HandlerEntry& entry : snapshot)
            entry.callback(payload);
    }

    // Subscribe to event type E. Returns an RAII token that unsubscribes
    // on destruction. Store the token as a member of the subscribing system.
    template <typename E> SubscriptionToken subscribe(std::function<void(const E&)> handler)
    {
        const std::type_index key = std::type_index(typeid(E));
        const SubscriptionId  id  = nextSubscriptionId++;

        eventHandlers[key].push_back(HandlerEntry{id,
                                                  [h = std::move(handler)](const void* payload)
                                                  {
                                                      h(*static_cast<const E*>(payload));
                                                  }});

        std::weak_ptr<bool> weakAlive = m_alive;
        return SubscriptionToken(
            [this, key, id, weakAlive = std::move(weakAlive)]()
            {
                // If the ECSWorld has been destroyed, m_alive's strong count
                // has dropped to zero and expired() returns true. Skip the
                // dereference to avoid a use-after-free.
                if (weakAlive.expired())
                    return;

                const auto it = eventHandlers.find(key);
                if (it == eventHandlers.end())
                    return;

                std::erase_if(it->second,
                              [id](const HandlerEntry& entry)
                              {
                                  return entry.id == id;
                              });
            });
    }
};

template <typename... Components> class ECSQuery
{
    public:
    explicit ECSQuery(ECSWorld& world) : world(world) {}

    template <typename Func> void each(Func&& callback)
    {
        static_assert(sizeof...(Components) > 0);

        const auto requiredMask = ECSWorld::template requiredSignatureMask<Components...>();
        world.forEachScratch.clear();

        for (const auto index : world.candidateArchetypes({ECSWorld::componentBitIndex<Components>()...}))
        {
            const auto& archetype = world.archetypes[index];
            if (!archetype.signature.containsAll(requiredMask))
                continue;

            for (Entity entity : archetype.entities)
                world.forEachScratch.push_back(entity.id);
        }

        // Preserve the snapshot forEach contract: structural changes inside the
        // callback must not invalidate iteration or crash the world. The
        // snapshot only stores entity IDs; component payloads are still fetched
        // from archetype columns on demand, so the hot path stays off sparse
        // storage while remaining mutation-safe.
        for (uint32_t entityId : world.forEachScratch)
        {
            Entity entity{entityId};
            if (!world.getEntitySignature(entity).containsAll(requiredMask))
                continue;

            callback(entity, world.template getComponent<Components>(entity)...);
        }
    }

    uint32_t estimatedIterationCount() const
    {
        if constexpr (sizeof...(Components) == 0)
            return static_cast<uint32_t>(world.getEntityCount());
        const auto requiredMask = ECSWorld::template requiredSignatureMask<Components...>();
        uint32_t   total        = 0;
        for (const auto index : world.candidateArchetypes({ECSWorld::componentBitIndex<Components>()...}))
        {
            const auto& archetype = world.archetypes[index];
            if (archetype.signature.containsAll(requiredMask))
                total += static_cast<uint32_t>(archetype.entities.size());
        }
        return total;
    }

    private:
    ECSWorld& world;
};
