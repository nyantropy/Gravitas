#include "ComponentSignature.h"

bool ComponentSignature::containsAll(ComponentSignature other) const
{
    for (uint32_t i = 0; i < WordCount; ++i)
    {
        if ((words[i] & other.words[i]) != other.words[i])
            return false;
    }
    return true;
}

void ComponentSignature::set(uint32_t bitIndex)
{
    const uint32_t wordIndex = bitIndex / BitsPerWord;
    const uint32_t bitOffset = bitIndex % BitsPerWord;
    words[wordIndex] |= (Storage{1} << bitOffset);
}

void ComponentSignature::clear(uint32_t bitIndex)
{
    const uint32_t wordIndex = bitIndex / BitsPerWord;
    const uint32_t bitOffset = bitIndex % BitsPerWord;
    words[wordIndex] &= ~(Storage{1} << bitOffset);
}

bool ComponentSignature::test(uint32_t bitIndex) const
{
    const uint32_t wordIndex = bitIndex / BitsPerWord;
    const uint32_t bitOffset = bitIndex % BitsPerWord;
    return (words[wordIndex] & (Storage{1} << bitOffset)) != 0;
}

size_t ComponentSignatureHash::operator()(const ComponentSignature& signature) const
{
    size_t hash = 1469598103934665603ull;
    for (ComponentSignature::Storage word : signature.words)
    {
        hash ^= static_cast<size_t>(word);
        hash *= 1099511628211ull;
    }
    return hash;
}
