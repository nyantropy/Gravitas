#include "Uuid.h"

#include <random>

namespace gts
{
    std::string Uuid::generate()
    {
        static thread_local std::random_device  source;
        std::uniform_int_distribution<unsigned> nibble(0, 15);
        constexpr std::string_view              hex   = "0123456789abcdef";
        std::string                             value = "00000000-0000-4000-8000-000000000000";
        for (size_t i = 0; i < value.size(); ++i)
        {
            if (value[i] == '-' || i == 14)
                continue;
            const auto bits = nibble(source);
            value[i]        = hex[i == 19 ? 8u | (bits & 3u) : bits];
        }
        return value;
    }

    bool Uuid::valid(std::string_view value)
    {
        if (value.size() != 36 || value[14] != '4' ||
            std::string_view("89ab").find(value[19]) == std::string_view::npos)
            return false;
        for (size_t i = 0; i < value.size(); ++i)
        {
            if (i == 8 || i == 13 || i == 18 || i == 23)
            {
                if (value[i] != '-')
                    return false;
            }
            else if (std::string_view("0123456789abcdef").find(value[i]) == std::string_view::npos)
                return false;
        }
        return true;
    }
} // namespace gts
