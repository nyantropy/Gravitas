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
    void advanceCloth(ECSWorld& world, double seconds)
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
                    first->cloth.advance(first->instance, first->placement, seconds);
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
                static thread_local gts::JobSystem worker(1);
                const std::array               subjects{*first, Subject{cloth, *model.instance, transform.matrix}};
                const std::array               frames{first->cloth.sample(first->instance, first->placement, seconds),
                                                      cloth.sample(*model.instance, transform.matrix, seconds)};
                std::array<std::exception_ptr, 2> errors{};
                worker.parallelFor(2,
                                   [&](uint32_t i)
                                   {
                                       try
                                       {
                                           subjects[i].cloth.solve(frames[i]);
                                       }
                                       catch (...)
                                       {
                                           errors[i] = std::current_exception();
                                       }
                                   });
                for (size_t i = 0; i < subjects.size(); ++i)
                {
                    if (errors[i])
                        std::rethrow_exception(errors[i]);
                    const auto& subject = subjects[i];
                    subject.cloth.publish(subject.instance, subject.placement);
                }
                first.reset();
            });
        if (first)
            first->cloth.advance(first->instance, first->placement, seconds);
    }
} // namespace gts::physics
