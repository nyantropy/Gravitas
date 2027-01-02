#pragma once
#include "ViewportEditing.h"
#include "SceneComposition.h"
#include <map>

class ECSWorld;

namespace gts::tools
{
    struct ProceduralPreviewComponent
    {
    };

    class ProceduralPreview
    {
        public:
        void clear(ECSWorld& world);
        void refresh(ECSWorld&                 world,
                     Entity                    root,
                     Entity                    anchor,
                     const ViewportEditing&    host,
                     const scene::Composition& content,
                     const std::string&        gridKey);
        bool dirty = true;

        private:
        Entity                            owner = INVALID_ENTITY;
        std::map<std::string, Entity>     meshes;
        std::vector<Entity>               hidden;
        std::optional<scene::Composition> previous;
    };
} // namespace gts::tools
