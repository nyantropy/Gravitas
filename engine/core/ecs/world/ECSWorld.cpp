#include "ECSWorld.h"
#include "EcsControllerContext.h"

#include <algorithm>
#include <bit>
#include <chrono>
#include <exception>
#include <iomanip>
#include <iostream>

namespace
{
    struct ControllerFrame
    {
        bool started = false;
    };

    void forEachComponentBit(const ComponentSignature& signature, const auto& visit)
    {
        // Visit only populated bits, preserving the original ascending callback order.
        for (uint32_t word = 0; word < ComponentSignature::WordCount; ++word)
        {
            for (auto bits = signature.words[word]; bits != 0; bits &= bits - 1)
                visit(word * ComponentSignature::BitsPerWord + std::countr_zero(bits));
        }
    }
} // namespace

ECSWorld::EntityCommandBuffer::EntityCommandBuffer(ECSWorld& world) : world(world) {}

Entity ECSWorld::EntityCommandBuffer::createEntity()
{
    return world.reserveDeferredEntity();
}

void ECSWorld::EntityCommandBuffer::destroyEntity(Entity entity)
{
    world.enqueueStructuralCommand(
        [entity](ECSWorld& w)
        {
            w.destroyEntity(entity);
        });
}

bool ECSWorld::EntityCommandBuffer::empty() const
{
    return world.deferredStructuralCommands.empty();
}

void ECSWorld::EntityCommandBuffer::flush()
{
    world.flushDeferredStructuralCommands();
}

ECSWorld::TeardownCallbacks::~TeardownCallbacks()
{
    run();
}

void ECSWorld::TeardownCallbacks::run() noexcept
{
    auto pending = std::move(callbacks);
    callbacks.clear();
    for (auto& entry : pending)
    {
        if (entry.callback)
            entry.callback(world);
        else
            entry.state.reset();
    }
}

ECSWorld::NonstructuralTraversalScope::NonstructuralTraversalScope(ECSWorld& world) : world(world)
{
    ++world.nonstructuralTraversalDepth;
}

ECSWorld::NonstructuralTraversalScope::~NonstructuralTraversalScope()
{
    --world.nonstructuralTraversalDepth;
}

void ECSWorld::invokeRemoveCallback(const std::type_index& type, Entity entity, void* componentData)
{
    const auto it = removeCallbacks.find(type);
    if (it != removeCallbacks.end() && componentData != nullptr)
        it->second(*this, entity, componentData);
}

void ECSWorld::requireStructuralMutationAllowed() const
{
    if (nonstructuralTraversalDepth != 0)
        throw std::logic_error("Structural mutation during ECSWorld::forEachNonstructural");
}

Entity ECSWorld::reserveDeferredEntity()
{
    Entity entity{nextEntityId++};
    ensureEntityLocationCapacity(entity.id);
    entityLocations[entity.id] = EntityLocation{};
    enqueueStructuralCommand(
        [entity](ECSWorld& w)
        {
            w.moveEntityToArchetype(entity, {});
        });
    return entity;
}

void ECSWorld::enqueueStructuralCommand(std::function<void(ECSWorld&)> command)
{
    deferredStructuralCommands.push_back(std::move(command));
}

void ECSWorld::flushDeferredStructuralCommands()
{
    if (flushingDeferredStructuralCommands || deferredStructuralCommands.empty())
        return;

    requireStructuralMutationAllowed();
    flushingDeferredStructuralCommands = true;
    try
    {
        while (!deferredStructuralCommands.empty())
        {
            auto commands = std::move(deferredStructuralCommands);
            deferredStructuralCommands.clear();
            for (auto& command : commands)
                command(*this);
        }
    }
    catch (...)
    {
        flushingDeferredStructuralCommands = false;
        throw;
    }
    flushingDeferredStructuralCommands = false;
}

void ECSWorld::invokeAddCallback(const std::type_index& type, Entity entity, void* componentData)
{
    const auto it = addCallbacks.find(type);
    if (it != addCallbacks.end() && componentData != nullptr)
        it->second(*this, entity, componentData);
}

void ECSWorld::ensureEntityLocationCapacity(EntityId id)
{
    if (entityLocations.size() <= id)
        entityLocations.resize(id + 1);
}

uint32_t ECSWorld::allocateComponentBit()
{
    static uint32_t nextBit = 0;
    assert(nextBit < MAX_SIGNATURE_BITS && "Component signature bit budget exceeded");
    return nextBit++;
}

std::vector<ECSWorld::ComponentTypeOps>& ECSWorld::componentOpsRegistry()
{
    static std::vector<ComponentTypeOps> ops;
    return ops;
}

ComponentSignature ECSWorld::getEntitySignature(Entity entity) const
{
    if (entity.id >= entityLocations.size())
        return {};

    return entityLocations[entity.id].signature;
}

const ECSWorld::ComponentTypeOps& ECSWorld::componentOpsForBit(uint32_t bitIndex) const
{
    const auto& registry = componentOpsRegistry();
    assert(bitIndex < registry.size() && "Component ops not registered");
    return registry[bitIndex];
}

const std::vector<uint32_t>& ECSWorld::candidateArchetypes(std::initializer_list<uint32_t> bits) const
{
    // Every index follows archetype creation order, so the shortest list preserves query order.
    const auto bit = std::min_element(bits.begin(),
                                      bits.end(),
                                      [&](uint32_t a, uint32_t b)
                                      {
                                          return archetypesByComponent[a].size() < archetypesByComponent[b].size();
                                      });
    return archetypesByComponent[*bit];
}

void ECSWorld::detachEntityFromArchetype(Entity entity, const EntityLocation& location)
{
    if (!location.isAssigned())
        return;

    Archetype&     archetype  = archetypes[location.archetypeIndex];
    const uint32_t removedRow = location.rowIndex;
    const uint32_t lastRow    = static_cast<uint32_t>(archetype.entities.size() - 1);
    assert(removedRow < archetype.entities.size() && "Archetype row out of bounds");
    assert(archetype.entities[removedRow] == entity && "Entity location/archetype row mismatch");

    if (removedRow != lastRow)
    {
        const Entity movedEntity                 = archetype.entities[lastRow];
        archetype.entities[removedRow]           = movedEntity;
        entityLocations[movedEntity.id].rowIndex = removedRow;
    }

    forEachComponentBit(archetype.signature,
                        [&](uint32_t bit)
                        {
                            archetype.columns[bit]->swapRemove(removedRow);
                        });
    archetype.entities.pop_back();
}

void ECSWorld::moveEntityToArchetype(Entity                                entity,
                                     ComponentSignature                    retained,
                                     std::initializer_list<ComponentValue> additions)
{
    ComponentSignature signature = retained;
    for (const auto& addition : additions)
    {
        if (signature.test(addition.bit))
            throw std::invalid_argument("Cannot insert a duplicate component type");
        signature.set(addition.bit);
    }

    ensureEntityLocationCapacity(entity.id);
    const EntityLocation previousLocation = entityLocations[entity.id];
    if (previousLocation.isAssigned() && previousLocation.signature == signature)
        return;

    uint32_t   archetypeIndex;
    const auto existing = archetypeIndexBySignature.find(signature);
    if (existing != archetypeIndexBySignature.end())
        archetypeIndex = existing->second;
    else
    {
        archetypeIndex = static_cast<uint32_t>(archetypes.size());
        Archetype createdArchetype;
        createdArchetype.signature = signature;
        createdArchetype.columns.resize(componentOpsRegistry().size());
        forEachComponentBit(signature,
                            [&](uint32_t bit)
                            {
                                const auto& operations        = componentOpsForBit(bit);
                                createdArchetype.columns[bit] = operations.createColumn();
                            });
        archetypes.push_back(std::move(createdArchetype));
        archetypeIndexBySignature.emplace(signature, archetypeIndex);
        forEachComponentBit(signature,
                            [&](uint32_t bit)
                            {
                                archetypesByComponent[bit].push_back(archetypeIndex);
                            });
    }
    Archetype&     archetype = archetypes[archetypeIndex];
    const uint32_t rowIndex  = static_cast<uint32_t>(archetype.entities.size());
    archetype.entities.push_back(entity);

    ComponentSignature appended{};
    try
    {
        for (const auto& addition : additions)
        {
            componentOpsForBit(addition.bit).appendValue(*archetype.columns[addition.bit], addition.value);
            appended.set(addition.bit);
        }
        if (previousLocation.isAssigned())
        {
            const auto& source = archetypes[previousLocation.archetypeIndex];
            assert(source.signature.containsAll(retained) && "Source archetype missing migrated component");
            forEachComponentBit(retained,
                                [&](uint32_t bit)
                                {
                                    const auto* value = source.columns[bit]->rawPtr(previousLocation.rowIndex);
                                    componentOpsForBit(bit).appendValue(*archetype.columns[bit], value);
                                    appended.set(bit);
                                });
        }
    }
    catch (...)
    {
        forEachComponentBit(appended,
                            [&](uint32_t bit)
                            {
                                archetype.columns[bit]->swapRemove(rowIndex);
                            });
        archetype.entities.pop_back();
        throw;
    }

    if (previousLocation.isAssigned())
        detachEntityFromArchetype(entity, previousLocation);

    auto& location          = entityLocations[entity.id];
    location.signature      = signature;
    location.archetypeIndex = archetypeIndex;
    location.rowIndex       = rowIndex;
}

ECSWorld::ECSWorld() : commandBuffer(*this) {}

ECSWorld::~ECSWorld()
{
    // Destroying the owner cannot unwind safely through borrowed rows.
    if (nonstructuralTraversalDepth != 0)
        std::terminate();
}

void ECSWorld::registerTeardownCallback(TeardownCallback callback)
{
    auto& callbacks = teardownCallbacks.callbacks;
    if (callback && std::ranges::find(callbacks, callback, &TeardownEntry::callback) == callbacks.end())
        callbacks.push_back({callback, nullptr, {nullptr, nullptr}});
}

Entity ECSWorld::createEntity()
{
    return createEntityWith();
}

void ECSWorld::destroyEntity(Entity e)
{
    requireStructuralMutationAllowed();
    if (e.id >= entityLocations.size())
        return;

    const EntityLocation location = entityLocations[e.id];
    if (!location.isAssigned())
        return;

    const ComponentSignature signature = location.signature;

    forEachComponentBit(signature,
                        [&](uint32_t bit)
                        {
                            // An earlier callback may have destroyed a sibling and moved this row.
                            const auto& current = entityLocations[e.id];
                            const auto& ops     = componentOpsForBit(bit);
                            auto&       column  = archetypes[current.archetypeIndex].columns[bit];
                            invokeRemoveCallback(ops.type, e, column->rawPtr(current.rowIndex));
                        });

    if (e.id < entityLocations.size())
    {
        const EntityLocation previousLocation = entityLocations[e.id];
        if (previousLocation.isAssigned())
            detachEntityFromArchetype(e, previousLocation);
    }
    if (e.id < entityLocations.size())
        entityLocations[e.id] = EntityLocation{};
}

ECSWorld::EntityCommandBuffer& ECSWorld::commands()
{
    return commandBuffer;
}

void ECSWorld::flushCommands()
{
    flushDeferredStructuralCommands();
}

void ECSWorld::updateSimulation(const EcsSimulationContext& ctx)
{
    for (const auto& entry : simulationSystems)
    {
        if (!shouldExecuteGroup(entry.group))
            continue;

        const auto start = std::chrono::steady_clock::now();
        entry.system->update(ctx);
        const auto  end = std::chrono::steady_clock::now();
        const float ms  = std::chrono::duration<float, std::milli>(end - start).count();

        simulationProfiles[entry.system->getName()].record(ms);

        flushDeferredStructuralCommands();
    }
}

void ECSWorld::printSystemProfiles(const std::unordered_map<std::string_view, SystemProfile>& profiles,
                                   std::vector<std::pair<std::string_view, SystemProfile>>&   rows,
                                   std::string_view                                           heading)
{
    rows.clear();
    rows.reserve(profiles.size());

    for (const auto& [name, profile] : profiles)
    {
        if (profile.calls <= 0)
            continue;

        rows.emplace_back(name, profile);
    }

    std::sort(rows.begin(),
              rows.end(),
              [](const auto& a, const auto& b)
              {
                  const float avgA = a.second.totalMs / static_cast<float>(a.second.calls);
                  const float avgB = b.second.totalMs / static_cast<float>(b.second.calls);
                  if (avgA != avgB)
                      return avgA > avgB;
                  return a.second.maxMs > b.second.maxMs;
              });

    if (rows.empty())
        return;

    size_t nameColumnWidth = 24;
    for (const auto& [name, _] : rows)
        nameColumnWidth = std::max(nameColumnWidth, name.size() + 2);

    std::cout << "\n=== " << heading << " PROFILE (5s avg) ===\n\n";
    for (const auto& [name, profile] : rows)
    {
        const float avgMs = profile.totalMs / static_cast<float>(profile.calls);
        std::cout << std::left << std::setw(static_cast<int>(nameColumnWidth)) << name << std::right << std::setw(6)
                  << std::fixed << std::setprecision(2) << avgMs << " / " << std::setw(6) << profile.maxMs << '\n';
    }
    std::cout.flush();
}

void ECSWorld::printSimulationProfiles() const
{
    printSystemProfiles(simulationProfiles, simulationProfilePrintScratch, "SIMULATION");
}

void ECSWorld::beginControllerFrame(EcsControllerContext& ctx)
{
    resetControllerTimings();
    ctx.frameData.edit<ControllerFrame>().started = true;
}

void ECSWorld::resetControllerTimings()
{
    lastControllerTimingSamples.clear();
    lastControllerTimingSamples.reserve(controllerSystems.size());
    controllerInstanceScratch.clear();
}

void ECSWorld::updateControllers(const EcsControllerContext& ctx)
{
    if (!ctx.frameData.get<ControllerFrame>().started)
        resetControllerTimings();

    for (const auto& entry : controllerSystems)
    {
        if (!shouldExecuteGroup(entry.group))
            continue;

        const std::string_view name          = entry.system->getName();
        const uint32_t         instanceIndex = controllerInstanceScratch[name]++;

        const auto start = std::chrono::steady_clock::now();
        entry.system->update(ctx);
        const auto  end = std::chrono::steady_clock::now();
        const float ms  = std::chrono::duration<float, std::milli>(end - start).count();

        const auto flushStart = std::chrono::steady_clock::now();
        flushDeferredStructuralCommands();
        const auto  flushEnd = std::chrono::steady_clock::now();
        const float flushMs  = std::chrono::duration<float, std::milli>(flushEnd - flushStart).count();

        recordControllerTimingSample(name, entry.group, instanceIndex, ms, flushMs);
    }
}

const std::vector<EcsSystemTimingSample>& ECSWorld::getLastControllerTimingSamples() const
{
    return lastControllerTimingSamples;
}

void ECSWorld::SystemProfile::record(float elapsedMs)
{
    totalMs += elapsedMs;
    maxMs = std::max(maxMs, elapsedMs);
    ++calls;
}

void ECSWorld::recordControllerTimingSample(
    std::string_view name, EcsSystemGroup group, uint32_t instanceIndex, float updateMs, float commandFlushMs)
{
    controllerProfiles[name].record(updateMs);
    lastControllerTimingSamples.push_back(EcsSystemTimingSample{name, group, instanceIndex, updateMs, commandFlushMs});
}

void ECSWorld::recordExternalControllerTimingSample(std::string_view name,
                                                    EcsSystemGroup   group,
                                                    float            updateMs,
                                                    float            commandFlushMs)
{
    const uint32_t instanceIndex = controllerInstanceScratch[name]++;
    recordControllerTimingSample(name, group, instanceIndex, updateMs, commandFlushMs);
}

void ECSWorld::printControllerProfiles() const
{
    printSystemProfiles(controllerProfiles, controllerProfilePrintScratch, "CONTROLLER");
}

void ECSWorld::resetControllerProfiles()
{
    for (auto& [_, profile] : controllerProfiles)
        profile = {};
}

void ECSWorld::resetSimulationProfiles()
{
    for (auto& [_, profile] : simulationProfiles)
        profile = {};
}

bool ECSWorld::hasConfiguredDefaultExecutionSelection() const
{
    return defaultExecutionSelectionConfigured;
}

bool ECSWorld::configureDefaultExecutionSelection(EcsExecutionSelection selection)
{
    if (defaultExecutionSelectionConfigured)
        return false;
    defaultExecutionSelection           = std::move(selection);
    executionSelectionStack.front()     = defaultExecutionSelection;
    defaultExecutionSelectionConfigured = true;
    return true;
}

const EcsExecutionSelection& ECSWorld::getCurrentExecutionSelection() const
{
    return executionSelectionStack.empty() ? defaultExecutionSelection : executionSelectionStack.back();
}

bool ECSWorld::shouldExecuteGroup(EcsSystemGroup group) const
{
    return getCurrentExecutionSelection().contains(group);
}

size_t ECSWorld::pushExecutionSelection(EcsExecutionSelection profile)
{
    executionSelectionStack.push_back(std::move(profile));
    return executionSelectionStack.size();
}

bool ECSWorld::popExecutionSelection()
{
    if (executionSelectionStack.size() <= 1)
        return false;

    executionSelectionStack.pop_back();
    return true;
}

bool ECSWorld::popExecutionSelection(std::string_view expectedTopId)
{
    if (executionSelectionStack.size() <= 1)
        return false;

    if (executionSelectionStack.back().id != expectedTopId)
        return false;

    executionSelectionStack.pop_back();
    return true;
}

size_t ECSWorld::getExecutionSelectionDepth() const
{
    return executionSelectionStack.size();
}

void ECSWorld::clear()
{
    requireStructuralMutationAllowed();
    std::vector<Entity> entities;
    for (const Archetype& archetype : archetypes)
    {
        entities.insert(entities.end(), archetype.entities.begin(), archetype.entities.end());
    }

    for (Entity entity : entities)
        destroyEntity(entity);

    // Systems are destroyed here; their SubscriptionToken members call
    // unsubscribe. The eventHandlers map is still valid at this point.
    simulationSystems.clear();
    controllerSystems.clear();
    addCallbacks.clear();
    simulationProfiles.clear();
    simulationProfilePrintScratch.clear();
    controllerProfiles.clear();
    controllerProfilePrintScratch.clear();
    resetControllerTimings();
    executionSelectionStack.clear();
    executionSelectionStack.push_back(defaultExecutionSelection);
    forEachScratch.clear();
    forEachScratch.shrink_to_fit();
    deferredStructuralCommands.clear();
    entityLocations.clear();
    archetypes.clear();
    archetypeIndexBySignature.clear();
    for (auto& indices : archetypesByComponent)
        indices.clear();
    nextEntityId = 0;
    // Clear any remaining subscriptions after systems are gone.
    // Do NOT reset nextSubscriptionId — it must be monotonically increasing
    // across the world's lifetime so that IDs from tokens held before clear()
    // never collide with IDs assigned after clear().
    eventHandlers.clear();
    teardownCallbacks.run();
}

size_t ECSWorld::getEntityCount() const
{
    size_t count = 0;
    for (const Archetype& archetype : archetypes)
        count += archetype.entities.size();
    return count;
}

size_t ECSWorld::getSimulationSystemCount() const
{
    return simulationSystems.size();
}

size_t ECSWorld::getControllerSystemCount() const
{
    return controllerSystems.size();
}
