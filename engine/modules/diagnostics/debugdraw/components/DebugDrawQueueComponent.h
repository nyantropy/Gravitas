#pragma once

#include "DebugDrawPrimitives.h"
#include <array>
#include <cstddef>
#include <span>
#include <vector>

namespace gts::debugdraw
{
    inline constexpr size_t DebugDrawColorCount = 9;
    struct DebugDrawLine
    {
        glm::vec3      start{0.0f};
        glm::vec3      end{0.0f};
        DebugDrawColor color     = DebugDrawColor::White;
        float          thickness = 0.025f;
    };

    size_t debugDrawHashLines(std::span<const DebugDrawLine> lines);

    class DebugDrawQueueComponent
    {
        public:
        bool empty() const;
        void clear();
        void pushLine(const DebugDrawLine& line);
        void appendLines(DebugDrawColor color, std::span<const DebugDrawLine> lines, size_t signature);
        void appendLines(DebugDrawColor color, std::span<const DebugDrawLine> lines);

        private:
        friend class DebugDrawSystem;
        std::array<std::vector<DebugDrawLine>, DebugDrawColorCount> lineBatches;
        std::array<size_t, DebugDrawColorCount>                     batchSignatures{};
    };
} // namespace gts::debugdraw
