#pragma once

#include <array>
#include <cstdint>
#include <cstddef>

struct ComponentSignature
{
    using Storage = uint64_t;

    static constexpr uint32_t BitsPerWord = 64;
    static constexpr uint32_t WordCount   = 4;
    static constexpr uint32_t BitCapacity = BitsPerWord * WordCount;

    std::array<Storage, WordCount> words{};

    bool containsAll(ComponentSignature other) const;

    void set(uint32_t bitIndex);

    void clear(uint32_t bitIndex);

    bool test(uint32_t bitIndex) const;

    bool operator==(const ComponentSignature& other) const = default;
};

struct ComponentSignatureHash
{
    size_t operator()(const ComponentSignature& signature) const;
};
