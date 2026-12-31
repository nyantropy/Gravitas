#include "CompositionDocument.h"
#include "GtsPaths.h"
#include <stdexcept>

namespace gts::tools
{
    bool CompositionDocument::dirty() const
    {
        return creating || history.dirty();
    }

    void CompositionDocument::save()
    {
        if (!scene::validCompositionName(fileName) || path.empty())
            throw std::runtime_error("Choose a project name before saving");
        if (!sceneFile && content.references(fileName))
            throw std::runtime_error("Circular prefab link: " + fileName);
        if (!sceneFile && !revision)
        {
            const assets::AssetCatalog catalog(GtsPaths::getProjectRoot() / "resources");
            if (catalog.entries().contains({assets::AssetKind::Prefab, fileName}))
                throw std::runtime_error("Prefab ID already exists: " + fileName);
        }
        PendingSave save(path, revision);
        auto        saved = content;
        saved.id          = fileName;
        saved.save(save.stagingPath());
        revision   = save.publish();
        content.id = fileName;
        openedName = fileName;
        creating   = false;
        history.markSaved();
    }
} // namespace gts::tools
