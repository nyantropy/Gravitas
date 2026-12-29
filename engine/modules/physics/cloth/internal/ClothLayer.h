#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <span>
#include <vector>

#include "GlmConfig.h"
#include "TriangleMeshData.h"

struct GtsModelCloth;

namespace gts
{
    class JobSystem;
}

namespace gts::physics
{
    struct GarmentPattern;
    glm::vec3 limitedSlip(const glm::vec3& slip, float limit);

    struct LayerContact
    {
        glm::vec3 normal{0};
        glm::vec3 travel{0};
        float     depth = 0;
    };

    // The pattern owns the partition. Each instance refits its bounds to the current cloth tick.
    class ClothLayer
    {
        public:
        static constexpr uint32_t           RegionCount = 3;
        std::chrono::steady_clock::duration foldTime{};

        struct Search
        {
            ClothLayer&                layer;
            const GarmentPattern&      garment;
            const GtsModelCloth&       surface;
            std::span<const glm::vec3> points;
            float                      thickness;
            struct Result
            {
                std::exception_ptr                    error;
                std::chrono::steady_clock::time_point start;
                std::chrono::steady_clock::time_point finish;
            };
            std::array<Result, RegionCount> results{};

            bool split() const;
            void commit() const;
        };
        void         refit(const TriangleMeshData&    mesh,
                           std::span<const glm::vec3> points,
                           std::span<const glm::vec3> previous,
                           float                      thickness);
        LayerContact contact(const glm::vec3& point, float thickness) const;

        void        prepareFolds(const GarmentPattern&      garment,
                                 const GtsModelCloth&       surface,
                                 std::span<const glm::vec3> points,
                                 float                      thickness,
                                 std::vector<Search>&       searches);
        static void searchFolds(std::span<Search> first, std::span<Search> second, JobSystem* jobs);
        void        refreshFolds(const GarmentPattern&      garment,
                                 const GtsModelCloth&       surface,
                                 std::span<const glm::vec3> points,
                                 float                      thickness);

        // The moved particle indices are borrowed until the next projection.
        std::span<const uint32_t> separateFolds(std::span<glm::vec3> points, float friction);

        private:
        bool reusePairs = false;
        void evaluatePairs(const Search& search, uint32_t branch, bool rebuild);
        struct FoldPair
        {
            glm::uvec4 indices;
            bool       edges = false;
            glm::vec3  axis{0};
        };
        struct Fold
        {
            glm::uvec4 indices;
            glm::vec4  weights;
            glm::vec4  mobility;
            glm::vec3  normal;
            float      gap;
        };
        struct FoldRegion
        {
            std::vector<FoldPair> pairs;
            std::vector<Fold>     folds;
        };
        std::vector<glm::vec3>              searchPose;
        float                               searchedThickness = 0;
        std::array<FoldRegion, RegionCount> regions;
        std::vector<uint32_t>               moved;
        std::vector<uint8_t>                marked;

        void refitBounds(const TriangleMeshData& mesh, std::span<const glm::vec3> points);
        struct Bounds
        {
            glm::vec3 minimum;
            glm::vec3 maximum;
            float     distanceSquared(const glm::vec3& point) const;
        };
        const TriangleMeshData* tree = nullptr;
        std::vector<Bounds>     bounds;
        std::vector<Bounds>     faceBounds;
        struct Diagonals
        {
            float values[4];
        };
        struct EdgeBounds
        {
            Bounds    axes;
            Diagonals low;
            Diagonals high;
        };
        std::vector<Diagonals>  diagonals;
        std::vector<EdgeBounds> edgeBounds;
        std::vector<glm::vec3>  positions;
        std::vector<glm::vec3>  travel;
        std::vector<glm::vec3>  normals;
        float                   margin = 0;
    };
} // namespace gts::physics
