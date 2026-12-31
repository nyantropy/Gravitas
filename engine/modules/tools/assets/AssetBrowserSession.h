#pragma once
#include "TextureColorSpace.h"
#include "EngineToolViewportCameraControl.h"
#include "AssetManifest.h"
#include "SceneComposition.h"
#include "DirectoryListing.h"
#include "ColliderShape.h"
#include "EditHistory.h"
#include "CompositionDocument.h"
#include "SourceFile.h"
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>
namespace gts::tools
{
    struct ToolCommand;

    struct TextureSettings
    {
        std::string id;
        std::string role;
        bool        mipmaps                                  = true;
        bool        operator==(const TextureSettings&) const = default;
    };

    struct ProjectAsset
    {
        std::optional<TextureSettings>              texture;
        std::optional<assets::MaterialResource>     surface;
        std::optional<SourceRevision>               revision;
        bool                                        editable = false;
        std::shared_ptr<const scene::Composition>   prefab;
        std::shared_ptr<const assets::AssetCatalog> catalog;
        assets::AssetManifestBounds                 prefabBounds;
        std::vector<std::string>                    users;
        std::string                                 key() const;
        std::string                                 manifestPath;
        std::string                                 resourcePath;
        std::string                                 thumbnail;
        TextureColorSpace                           thumbnailSpace = TextureColorSpace::SRgb;
        std::string                                 displayName;
        bool                                        matches = true;
        assets::AssetManifest                       manifest;
        std::string                                 error;
        bool                                        valid = false;
    };

    struct ProjectIndex
    {
        std::shared_ptr<const assets::AssetCatalog> catalog;
        std::vector<ProjectAsset>                   entries;
        std::vector<std::string>                    effects;
    };
    enum class ClothView : uint32_t
    {
        Isolate,
        Overlay,
        Garment
    };

    struct PreviewPose
    {
        std::string           clip;
        double                seconds = 0;
        bool                  playing = false;
        bool                  reverse = false;
        uint32_t              garment = 0;
        ClothView             view    = ClothView::Isolate;
        float                 shift   = 0;
        assets::ClothSettings settings{};
    };

    struct AssetDocument : ProjectAsset
    {
        std::shared_ptr<CompositionDocument> composition;
        bool                                 dirty() const;
        void                                 refreshTextures();
        const TextureSettings&               currentTexture() const;
        explicit AssetDocument(const ProjectAsset& saved);
        PreviewPose                pose;
        EngineToolOrbitCameraState camera;
        uint32_t                   collider = 0;
        struct Draft
        {
            std::vector<physics::ColliderShape>     colliders;
            assets::AssetAppearances                appearances;
            std::optional<assets::MaterialResource> surface{};

            std::optional<TextureSettings> texture{};
            bool                           operator==(const Draft&) const = default;
        };
        struct Edit
        {
            Draft    before;
            Draft    after;
            uint32_t previousVariant   = 0;
            uint32_t variant           = 0;
            uint32_t previousSelection = 0;
            uint32_t selection         = 0;
        };
        EditHistory<Edit>                          history;
        uint32_t                                   variant  = 0;
        uint32_t                                   material = 0;
        std::optional<assets::MaterialColorSource> preview;
        bool                                       canPlace() const;
        const Draft*                               draft() const;
        const assets::AssetAppearances&            appearances() const;
        const assets::Appearance&                  selectedAppearance() const;

        const assets::MaterialResource& currentSurface() const;
        struct AssignmentTarget
        {
            std::string                         variant;
            uint32_t                            slot;
            std::vector<assets::AppearancePart> parts;
        };
        std::map<std::string, AssignmentTarget>         pendingAssignments;
        std::vector<std::string>                        previewModels;
        uint32_t                                        previewShape = 0;
        std::map<std::string, std::vector<std::string>> textures;
        bool                                            sourceMissing = false;
        std::string                                     editStatus;

        const std::vector<physics::ColliderShape>& colliders() const;
        uint32_t
        applyCommand(const ToolCommand& command, uint32_t selection, std::span<const assets::AppearancePart> parts);
    };
    class AssetBrowserSession
    {
        public:
        void                                refresh(const std::vector<std::filesystem::path>& roots,
                                                    bool                                      chooseDefault = true,
                                                    const MarkerToolCatalog*                  markers       = nullptr);
        const std::vector<ProjectAsset>&    assets() const;
        std::shared_ptr<const ProjectIndex> projectIndex() const;
        const AssetDocument*                selected() const;
        AssetDocument*                      selected();
        const std::string&                  filter() const;
        void                                setFilter(std::string query);

        const std::map<std::string, AssetDocument>& openDocuments() const;
        void                                        finishSurface(const std::string& id, bool saved);
        void createSurface(const std::filesystem::path& path, assets::MaterialResource surface, bool copy);
        void openComposition(std::shared_ptr<CompositionDocument> document);
        void close();
        void select(const std::string& key);

        const std::map<std::string, std::filesystem::path>& files() const;
        AssetDocument*                                      document(const std::string& key);

        private:
        bool                                                                                        initialized = false;
        void                                                                                        applyFilter();
        std::map<std::filesystem::path, std::pair<std::filesystem::file_time_type, std::uintmax_t>> revisions;
        DirectoryListing                                                                            metadata{".meta"};
        DirectoryListing                                                                            listing{".json"};
        std::shared_ptr<ProjectIndex>                index = std::make_shared<ProjectIndex>();
        std::map<std::string, AssetDocument>         documents;
        std::map<std::string, std::filesystem::path> paths;
        std::string                                  selectedKey;
        std::string                                  search;
    };
} // namespace gts::tools
