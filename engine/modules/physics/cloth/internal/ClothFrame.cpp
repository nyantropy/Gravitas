#include "ClothFrame.h"

#include <array>
#include <exception>
#include <optional>
#include <stdexcept>

#include "ECSWorld.h"
#include "ModelInstanceComponent.h"
#include "JobSystem.h"
#include "WorldTransformComponent.h"

namespace gts::physics
{
    void advanceCloth(ECSWorld& world, double seconds, JobSystem* jobs)
    {
        struct Subject
        {
            ClothComponent&   cloth;
            GtsModelInstance& instance;
            const glm::mat4&  placement;
        };
        std::optional<Subject> first;
        world.forEach<ClothComponent, ModelInstanceComponent, WorldTransformComponent>(
            [&](Entity,
                ClothComponent&                cloth,
                const ModelInstanceComponent&  model,
                const WorldTransformComponent& transform)
            {
                if (!model.instance)
                    throw std::invalid_argument("Cloth needs a model instance");
                // Multiple placements of the same model instance publish to one surface.
                if (first && &first->instance == model.instance.get())
                {
                    first->cloth.advance(first->instance, first->placement, seconds, jobs);
                    first.reset();
                }
                if (!first)
                {
                    first.emplace(cloth, *model.instance, transform.matrix);
                    return;
                }

                // Sample and publish in world order. Only independent garment state
                // and immutable surface data are used by the worker.
                // Reuse one worker per calling thread. Dispatch joins before either placement is published.
                // The helper now comes from the shared job system.
                const std::array subjects{*first, Subject{cloth, *model.instance, transform.matrix}};
                std::array       frames{first->cloth.sample(first->instance, first->placement, seconds),
                                        cloth.sample(*model.instance, transform.matrix, seconds)};
                // Use a separate search batch only when it can run wider than the paired solves.
                if (jobs && jobs->workerCount() >= ClothLayer::RegionCount)
                {
                    for (size_t i = 0; i < frames.size(); ++i)
                    {
                        if (!frames[i].needsFoldPreparation)
                            continue;
                        try
                        {
                            frames[i].prepareFolds(subjects[i].cloth);
                        }
                        catch (...)
                        {
                            frames[i].error = std::current_exception();
                        }
                    }
                    ClothLayer::searchFolds(frames[0].searches, frames[1].searches, jobs);
                }
                const auto solve = [&](uint32_t i)
                {
                    try
                    {
                        if (frames[i].error)
                            return;
                        subjects[i].cloth.solve(frames[i], jobs);
                    }
                    catch (...)
                    {
                        frames[i].error = std::current_exception();
                    }
                };
                if (jobs)
                    jobs->parallelFor(subjects.size(), solve, 1);
                else
                    for (uint32_t i = 0; i < subjects.size(); ++i)
                        solve(i);

                for (size_t i = 0; i < subjects.size(); ++i)
                {
                    if (frames[i].error)
                        std::rethrow_exception(frames[i].error);
                    const auto& subject = subjects[i];
                    subject.cloth.publish(subject.instance, subject.placement);
                }
                first.reset();
            });
        if (first)
            first->cloth.advance(first->instance, first->placement, seconds, jobs);
    }
} // namespace gts::physics
