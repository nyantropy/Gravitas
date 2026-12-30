#include "DebugDrawQueueComponent.h"

#include <algorithm>
#include <bit>
#include <cstdint>

namespace gts::debugdraw
{
    namespace
    {
        size_t batchIndex(DebugDrawColor color, bool cached)
        {
            return 2 * std::min(static_cast<size_t>(color), DebugDrawColorCount - 1) + cached;
        }

        void combineSignature(size_t& seed, size_t value)
        {
            seed ^= value + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2);
        }

        void appendLineSignature(size_t& seed, const DebugDrawLine& line)
        {
            combineSignature(seed, std::bit_cast<uint32_t>(line.start.x));
            combineSignature(seed, std::bit_cast<uint32_t>(line.start.y));
            combineSignature(seed, std::bit_cast<uint32_t>(line.start.z));
            combineSignature(seed, std::bit_cast<uint32_t>(line.end.x));
            combineSignature(seed, std::bit_cast<uint32_t>(line.end.y));
            combineSignature(seed, std::bit_cast<uint32_t>(line.end.z));
            combineSignature(seed, std::bit_cast<uint32_t>(line.thickness));
        }
    } // namespace

    size_t debugDrawHashLines(std::span<const DebugDrawLine> lines)
    {
        size_t seed = 0;
        for (const auto& line : lines)
            appendLineSignature(seed, line);
        return seed;
    }

    bool DebugDrawQueueComponent::empty() const
    {
        return std::all_of(lineBatches.begin(),
                           lineBatches.end(),
                           [](const auto& batch)
                           {
                               return batch.empty();
                           });
    }

    void DebugDrawQueueComponent::clear()
    {
        for (auto& batch : lineBatches)
            batch.clear();
        batchSignatures.fill(0);
    }

    void DebugDrawQueueComponent::pushLine(const DebugDrawLine& line)
    {
        const size_t index = batchIndex(line.color, false);
        lineBatches[index].push_back(line);
        appendLineSignature(batchSignatures[index], line);
    }

    void DebugDrawQueueComponent::appendCachedLines(DebugDrawColor                 color,
                                                    std::span<const DebugDrawLine> lines,
                                                    size_t                         signature)
    {
        if (lines.empty())
            return;

        const size_t index = batchIndex(color, true);
        auto&        batch = lineBatches[index];
        batch.insert(batch.end(), lines.begin(), lines.end());
        combineSignature(batchSignatures[index], signature);
        combineSignature(batchSignatures[index], lines.size());
    }

    void DebugDrawQueueComponent::appendLines(DebugDrawColor color, std::span<const DebugDrawLine> lines)
    {
        const auto index = batchIndex(color, false);
        auto&      batch = lineBatches[index];
        batch.insert(batch.end(), lines.begin(), lines.end());
        for (const auto& line : lines)
            appendLineSignature(batchSignatures[index], line);
    }
} // namespace gts::debugdraw
